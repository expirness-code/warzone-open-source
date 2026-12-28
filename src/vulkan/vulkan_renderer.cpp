#include "wz/renderer.hpp"

#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace {

void check_vk(VkResult result, const char* message) {
    if (result != VK_SUCCESS) {
        throw std::runtime_error(std::string(message) + " (VkResult=" + std::to_string(static_cast<int>(result)) + ")");
    }
}

std::vector<std::uint32_t> read_binary(const std::string& path) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file) {
        throw std::runtime_error("Cannot open shader file: " + path);
    }
    const std::streamsize size = file.tellg();
    if (size <= 0) {
        throw std::runtime_error("Shader file is empty: " + path);
    }
    file.seekg(0, std::ios::beg);
    std::vector<std::uint32_t> data(static_cast<std::size_t>((size + 3) / 4));
    if (!file.read(reinterpret_cast<char*>(data.data()), size)) {
        throw std::runtime_error("Cannot read shader file: " + path);
    }
    return data;
}

struct PushConstants {
    wz::Mat4 model;
    wz::Mat4 view_projection;
};

struct GpuMesh {
    VkBuffer vertex_buffer = VK_NULL_HANDLE;
    VkBuffer index_buffer = VK_NULL_HANDLE;
    VkDeviceMemory vertex_memory = VK_NULL_HANDLE;
    VkDeviceMemory index_memory = VK_NULL_HANDLE;
    std::uint32_t index_count = 0;
};

}

namespace wz {

class VulkanRenderer final : public Renderer {
public:
    VulkanRenderer(void* native_window, const std::string& shader_directory);
    ~VulkanRenderer() override;

    RenderBackend backend() const override;
    void render(const Scene& scene, const Camera& camera, int width, int height) override;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

struct VulkanRenderer::Impl {
    static constexpr std::size_t max_frames = 2;

    explicit Impl(GLFWwindow* window_value) : window(window_value) {
    }

    ~Impl() {
        cleanup();
    }

    void init(const std::string& shader_directory) {
        create_instance();
        create_surface();
        pick_physical_device();
        create_device();
        create_render_pass();
        create_swapchain();
        create_command_pool();
        create_pipeline(shader_directory);
        create_sync_objects();
    }

    void create_instance() {
        std::uint32_t extension_count = 0;
        const char** extensions = glfwGetRequiredInstanceExtensions(&extension_count);
        std::vector<const char*> fallback_extensions;
        if (extensions == nullptr || extension_count == 0) {
#if defined(_WIN32)
            fallback_extensions = {"VK_KHR_surface", "VK_KHR_win32_surface"};
#elif defined(__APPLE__)
            fallback_extensions = {"VK_KHR_surface", "VK_EXT_metal_surface"};
#elif defined(__linux__)
            fallback_extensions = {"VK_KHR_surface", "VK_KHR_xlib_surface"};
#endif
            if (fallback_extensions.empty()) {
                throw std::runtime_error("GLFW cannot provide Vulkan instance extensions");
            }
            extensions = fallback_extensions.data();
            extension_count = static_cast<std::uint32_t>(fallback_extensions.size());
        }

        VkApplicationInfo app{};
        app.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
        app.pApplicationName = "warzone";
        app.applicationVersion = VK_MAKE_VERSION(0, 1, 0);
        app.pEngineName = "warzone";
        app.engineVersion = VK_MAKE_VERSION(0, 1, 0);
        app.apiVersion = VK_API_VERSION_1_0;

        VkInstanceCreateInfo info{};
        info.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
        info.pApplicationInfo = &app;
        info.enabledExtensionCount = extension_count;
        info.ppEnabledExtensionNames = extensions;
        check_vk(vkCreateInstance(&info, nullptr, &instance), "vkCreateInstance failed");
    }

    void create_surface() {
        check_vk(glfwCreateWindowSurface(instance, window, nullptr, &surface), "glfwCreateWindowSurface failed");
    }

    bool find_graphics_present_family(VkPhysicalDevice device, std::uint32_t& family) const {
        std::uint32_t count = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(device, &count, nullptr);
        std::vector<VkQueueFamilyProperties> properties(count);
        vkGetPhysicalDeviceQueueFamilyProperties(device, &count, properties.data());
        for (std::uint32_t i = 0; i < count; ++i) {
            if ((properties[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) == 0) {
                continue;
            }
            VkBool32 supported = VK_FALSE;
            vkGetPhysicalDeviceSurfaceSupportKHR(device, i, surface, &supported);
            if (supported == VK_TRUE) {
                family = i;
                return true;
            }
        }
        return false;
    }

    bool supports_swapchain(VkPhysicalDevice device) const {
        std::uint32_t count = 0;
        vkEnumerateDeviceExtensionProperties(device, nullptr, &count, nullptr);
        std::vector<VkExtensionProperties> properties(count);
        vkEnumerateDeviceExtensionProperties(device, nullptr, &count, properties.data());
        return std::any_of(properties.begin(), properties.end(), [](const VkExtensionProperties& property) {
            return std::strcmp(property.extensionName, VK_KHR_SWAPCHAIN_EXTENSION_NAME) == 0;
        });
    }

    void pick_physical_device() {
        std::uint32_t count = 0;
        check_vk(vkEnumeratePhysicalDevices(instance, &count, nullptr), "vkEnumeratePhysicalDevices failed");
        std::vector<VkPhysicalDevice> devices(count);
        check_vk(vkEnumeratePhysicalDevices(instance, &count, devices.data()), "vkEnumeratePhysicalDevices failed");
        for (VkPhysicalDevice device : devices) {
            std::uint32_t family = 0;
            if (find_graphics_present_family(device, family) && supports_swapchain(device)) {
                physical_device = device;
                graphics_family = family;
                return;
            }
        }
        throw std::runtime_error("No Vulkan device with graphics and presentation support");
    }

    void create_device() {
        const float priority = 1.0F;
        VkDeviceQueueCreateInfo queue_info{};
        queue_info.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
        queue_info.queueFamilyIndex = graphics_family;
        queue_info.queueCount = 1;
        queue_info.pQueuePriorities = &priority;

        const char* extension = VK_KHR_SWAPCHAIN_EXTENSION_NAME;
        VkDeviceCreateInfo info{};
        info.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
        info.queueCreateInfoCount = 1;
        info.pQueueCreateInfos = &queue_info;
        info.enabledExtensionCount = 1;
        info.ppEnabledExtensionNames = &extension;
        check_vk(vkCreateDevice(physical_device, &info, nullptr, &device), "vkCreateDevice failed");
        vkGetDeviceQueue(device, graphics_family, 0, &graphics_queue);
        present_queue = graphics_queue;
    }

    void create_render_pass() {
        if (swapchain_format == VK_FORMAT_UNDEFINED) {
            std::uint32_t format_count = 0;
            vkGetPhysicalDeviceSurfaceFormatsKHR(physical_device, surface, &format_count, nullptr);
            std::vector<VkSurfaceFormatKHR> formats(format_count);
            vkGetPhysicalDeviceSurfaceFormatsKHR(physical_device, surface, &format_count, formats.data());
            if (formats.empty()) {
                throw std::runtime_error("No Vulkan surface formats");
            }
            swapchain_format = formats.front().format;
            if (format_count == 1 && swapchain_format == VK_FORMAT_UNDEFINED) {
                swapchain_format = VK_FORMAT_B8G8R8A8_UNORM;
            }
        }

        VkAttachmentDescription color{};
        color.format = swapchain_format;
        color.samples = VK_SAMPLE_COUNT_1_BIT;
        color.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        color.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        color.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        color.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        color.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        color.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

        VkAttachmentDescription depth{};
        depth.format = VK_FORMAT_D32_SFLOAT;
        depth.samples = VK_SAMPLE_COUNT_1_BIT;
        depth.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        depth.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        depth.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        depth.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        depth.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        depth.finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

        const VkAttachmentDescription attachments[] = {color, depth};
        VkAttachmentReference color_reference{};
        color_reference.attachment = 0;
        color_reference.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        VkAttachmentReference depth_reference{};
        depth_reference.attachment = 1;
        depth_reference.layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

        VkSubpassDescription subpass{};
        subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
        subpass.colorAttachmentCount = 1;
        subpass.pColorAttachments = &color_reference;
        subpass.pDepthStencilAttachment = &depth_reference;

        VkSubpassDependency dependency{};
        dependency.srcSubpass = VK_SUBPASS_EXTERNAL;
        dependency.dstSubpass = 0;
        dependency.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
        dependency.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
        dependency.srcAccessMask = 0;
        dependency.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;

        VkRenderPassCreateInfo info{};
        info.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
        info.attachmentCount = 2;
        info.pAttachments = attachments;
        info.subpassCount = 1;
        info.pSubpasses = &subpass;
        info.dependencyCount = 1;
        info.pDependencies = &dependency;
        check_vk(vkCreateRenderPass(device, &info, nullptr, &render_pass), "vkCreateRenderPass failed");
    }

    std::uint32_t find_memory_type(std::uint32_t type_bits, VkMemoryPropertyFlags properties) const {
        VkPhysicalDeviceMemoryProperties memory_properties{};
        vkGetPhysicalDeviceMemoryProperties(physical_device, &memory_properties);
        for (std::uint32_t i = 0; i < memory_properties.memoryTypeCount; ++i) {
            if ((type_bits & (1U << i)) != 0 && (memory_properties.memoryTypes[i].propertyFlags & properties) == properties) {
                return i;
            }
        }
        throw std::runtime_error("No suitable Vulkan memory type");
    }

    void create_depth_resources() {
        VkImageCreateInfo image_info{};
        image_info.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
        image_info.imageType = VK_IMAGE_TYPE_2D;
        image_info.format = VK_FORMAT_D32_SFLOAT;
        image_info.extent = {swapchain_extent.width, swapchain_extent.height, 1};
        image_info.mipLevels = 1;
        image_info.arrayLayers = 1;
        image_info.samples = VK_SAMPLE_COUNT_1_BIT;
        image_info.tiling = VK_IMAGE_TILING_OPTIMAL;
        image_info.usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
        image_info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
        image_info.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        check_vk(vkCreateImage(device, &image_info, nullptr, &depth_image), "vkCreateImage depth failed");

        VkMemoryRequirements requirements{};
        vkGetImageMemoryRequirements(device, depth_image, &requirements);
        VkMemoryAllocateInfo allocate_info{};
        allocate_info.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
        allocate_info.allocationSize = requirements.size;
        allocate_info.memoryTypeIndex = find_memory_type(requirements.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        check_vk(vkAllocateMemory(device, &allocate_info, nullptr, &depth_memory), "vkAllocateMemory depth failed");
        check_vk(vkBindImageMemory(device, depth_image, depth_memory, 0), "vkBindImageMemory depth failed");

        VkImageViewCreateInfo view_info{};
        view_info.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        view_info.image = depth_image;
        view_info.viewType = VK_IMAGE_VIEW_TYPE_2D;
        view_info.format = VK_FORMAT_D32_SFLOAT;
        view_info.subresourceRange.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
        view_info.subresourceRange.baseMipLevel = 0;
        view_info.subresourceRange.levelCount = 1;
        view_info.subresourceRange.baseArrayLayer = 0;
        view_info.subresourceRange.layerCount = 1;
        check_vk(vkCreateImageView(device, &view_info, nullptr, &depth_view), "vkCreateImageView depth failed");
    }

    void create_swapchain() {
        VkSurfaceCapabilitiesKHR capabilities{};
        check_vk(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physical_device, surface, &capabilities), "vkGetPhysicalDeviceSurfaceCapabilitiesKHR failed");

        std::uint32_t format_count = 0;
        vkGetPhysicalDeviceSurfaceFormatsKHR(physical_device, surface, &format_count, nullptr);
        std::vector<VkSurfaceFormatKHR> formats(format_count);
        vkGetPhysicalDeviceSurfaceFormatsKHR(physical_device, surface, &format_count, formats.data());
        if (formats.empty()) {
            throw std::runtime_error("No Vulkan surface formats");
        }
        VkSurfaceFormatKHR surface_format = formats.front();
        if (formats.size() == 1 && formats.front().format == VK_FORMAT_UNDEFINED) {
            surface_format.format = VK_FORMAT_B8G8R8A8_UNORM;
        }
        swapchain_format = surface_format.format;

        VkPresentModeKHR present_mode = VK_PRESENT_MODE_FIFO_KHR;
        std::uint32_t present_count = 0;
        vkGetPhysicalDeviceSurfacePresentModesKHR(physical_device, surface, &present_count, nullptr);
        std::vector<VkPresentModeKHR> present_modes(present_count);
        vkGetPhysicalDeviceSurfacePresentModesKHR(physical_device, surface, &present_count, present_modes.data());
        if (std::find(present_modes.begin(), present_modes.end(), VK_PRESENT_MODE_FIFO_KHR) == present_modes.end() && !present_modes.empty()) {
            present_mode = present_modes.front();
        }

        if (capabilities.currentExtent.width != std::numeric_limits<std::uint32_t>::max()) {
            swapchain_extent = capabilities.currentExtent;
        } else {
            int width = 0;
            int height = 0;
            glfwGetFramebufferSize(window, &width, &height);
            swapchain_extent.width = std::clamp(static_cast<std::uint32_t>(width), capabilities.minImageExtent.width, capabilities.maxImageExtent.width);
            swapchain_extent.height = std::clamp(static_cast<std::uint32_t>(height), capabilities.minImageExtent.height, capabilities.maxImageExtent.height);
        }

        std::uint32_t image_count = capabilities.minImageCount + 1;
        if (capabilities.maxImageCount > 0 && image_count > capabilities.maxImageCount) {
            image_count = capabilities.maxImageCount;
        }

        VkSwapchainCreateInfoKHR info{};
        info.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
        info.surface = surface;
        info.minImageCount = image_count;
        info.imageFormat = surface_format.format;
        info.imageColorSpace = surface_format.colorSpace;
        info.imageExtent = swapchain_extent;
        info.imageArrayLayers = 1;
        info.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
        info.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
        info.preTransform = capabilities.currentTransform;
        info.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
        info.presentMode = present_mode;
        info.clipped = VK_TRUE;
        check_vk(vkCreateSwapchainKHR(device, &info, nullptr, &swapchain), "vkCreateSwapchainKHR failed");

        std::uint32_t actual_image_count = 0;
        vkGetSwapchainImagesKHR(device, swapchain, &actual_image_count, nullptr);
        swapchain_images.resize(actual_image_count);
        vkGetSwapchainImagesKHR(device, swapchain, &actual_image_count, swapchain_images.data());

        image_views.resize(swapchain_images.size());
        for (std::size_t i = 0; i < swapchain_images.size(); ++i) {
            VkImageViewCreateInfo view_info{};
            view_info.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
            view_info.image = swapchain_images[i];
            view_info.viewType = VK_IMAGE_VIEW_TYPE_2D;
            view_info.format = swapchain_format;
            view_info.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
            view_info.subresourceRange.baseMipLevel = 0;
            view_info.subresourceRange.levelCount = 1;
            view_info.subresourceRange.baseArrayLayer = 0;
            view_info.subresourceRange.layerCount = 1;
            check_vk(vkCreateImageView(device, &view_info, nullptr, &image_views[i]), "vkCreateImageView color failed");
        }

        create_depth_resources();
        framebuffers.resize(image_views.size());
        for (std::size_t i = 0; i < image_views.size(); ++i) {
            const VkImageView attachments[] = {image_views[i], depth_view};
            VkFramebufferCreateInfo framebuffer_info{};
            framebuffer_info.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
            framebuffer_info.renderPass = render_pass;
            framebuffer_info.attachmentCount = 2;
            framebuffer_info.pAttachments = attachments;
            framebuffer_info.width = swapchain_extent.width;
            framebuffer_info.height = swapchain_extent.height;
            framebuffer_info.layers = 1;
            check_vk(vkCreateFramebuffer(device, &framebuffer_info, nullptr, &framebuffers[i]), "vkCreateFramebuffer failed");
        }
    }

    void create_command_pool() {
        VkCommandPoolCreateInfo info{};
        info.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
        info.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
        info.queueFamilyIndex = graphics_family;
        check_vk(vkCreateCommandPool(device, &info, nullptr, &command_pool), "vkCreateCommandPool failed");

        command_buffers.resize(swapchain_images.size());
        VkCommandBufferAllocateInfo allocate_info{};
        allocate_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
        allocate_info.commandPool = command_pool;
        allocate_info.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        allocate_info.commandBufferCount = static_cast<std::uint32_t>(command_buffers.size());
        check_vk(vkAllocateCommandBuffers(device, &allocate_info, command_buffers.data()), "vkAllocateCommandBuffers failed");
    }

    VkShaderModule create_shader_module(const std::vector<std::uint32_t>& code) const {
        VkShaderModuleCreateInfo info{};
        info.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
        info.codeSize = code.size() * sizeof(std::uint32_t);
        info.pCode = code.data();
        VkShaderModule module = VK_NULL_HANDLE;
        check_vk(vkCreateShaderModule(device, &info, nullptr, &module), "vkCreateShaderModule failed");
        return module;
    }

    void create_pipeline(const std::string& shader_directory) {
        const std::vector<std::uint32_t> vertex_code = read_binary(shader_directory + "/cube_vert.spv");
        const std::vector<std::uint32_t> fragment_code = read_binary(shader_directory + "/cube_frag.spv");
        const VkShaderModule vertex_module = create_shader_module(vertex_code);
        const VkShaderModule fragment_module = create_shader_module(fragment_code);

        VkPipelineShaderStageCreateInfo vertex_stage{};
        vertex_stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        vertex_stage.stage = VK_SHADER_STAGE_VERTEX_BIT;
        vertex_stage.module = vertex_module;
        vertex_stage.pName = "main";
        VkPipelineShaderStageCreateInfo fragment_stage{};
        fragment_stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        fragment_stage.stage = VK_SHADER_STAGE_FRAGMENT_BIT;
        fragment_stage.module = fragment_module;
        fragment_stage.pName = "main";
        const VkPipelineShaderStageCreateInfo stages[] = {vertex_stage, fragment_stage};

        VkVertexInputBindingDescription binding{};
        binding.binding = 0;
        binding.stride = sizeof(Vertex);
        binding.inputRate = VK_VERTEX_INPUT_RATE_VERTEX;
        VkVertexInputAttributeDescription attributes[2]{};
        attributes[0].location = 0;
        attributes[0].binding = 0;
        attributes[0].format = VK_FORMAT_R32G32B32_SFLOAT;
        attributes[0].offset = offsetof(Vertex, position);
        attributes[1].location = 1;
        attributes[1].binding = 0;
        attributes[1].format = VK_FORMAT_R32G32B32_SFLOAT;
        attributes[1].offset = offsetof(Vertex, color);

        VkPipelineVertexInputStateCreateInfo vertex_input{};
        vertex_input.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
        vertex_input.vertexBindingDescriptionCount = 1;
        vertex_input.pVertexBindingDescriptions = &binding;
        vertex_input.vertexAttributeDescriptionCount = 2;
        vertex_input.pVertexAttributeDescriptions = attributes;

        VkPipelineInputAssemblyStateCreateInfo input_assembly{};
        input_assembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
        input_assembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

        VkViewport viewport{};
        viewport.width = static_cast<float>(swapchain_extent.width);
        viewport.height = static_cast<float>(swapchain_extent.height);
        viewport.minDepth = 0.0F;
        viewport.maxDepth = 1.0F;
        VkRect2D scissor{};
        scissor.extent = swapchain_extent;
        VkPipelineViewportStateCreateInfo viewport_state{};
        viewport_state.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
        viewport_state.viewportCount = 1;
        viewport_state.pViewports = &viewport;
        viewport_state.scissorCount = 1;
        viewport_state.pScissors = &scissor;

        VkPipelineRasterizationStateCreateInfo rasterization{};
        rasterization.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
        rasterization.polygonMode = VK_POLYGON_MODE_FILL;
        rasterization.cullMode = VK_CULL_MODE_NONE;
        rasterization.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
        rasterization.lineWidth = 1.0F;

        VkPipelineMultisampleStateCreateInfo multisampling{};
        multisampling.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
        multisampling.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

        VkPipelineDepthStencilStateCreateInfo depth_stencil{};
        depth_stencil.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
        depth_stencil.depthTestEnable = VK_TRUE;
        depth_stencil.depthWriteEnable = VK_TRUE;
        depth_stencil.depthCompareOp = VK_COMPARE_OP_LESS;

        VkPipelineColorBlendAttachmentState blend_attachment{};
        blend_attachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
        VkPipelineColorBlendStateCreateInfo color_blending{};
        color_blending.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
        color_blending.attachmentCount = 1;
        color_blending.pAttachments = &blend_attachment;

        VkPushConstantRange push_constant{};
        push_constant.stageFlags = VK_SHADER_STAGE_VERTEX_BIT;
        push_constant.offset = 0;
        push_constant.size = sizeof(PushConstants);
        VkPipelineLayoutCreateInfo layout_info{};
        layout_info.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        layout_info.pushConstantRangeCount = 1;
        layout_info.pPushConstantRanges = &push_constant;
        check_vk(vkCreatePipelineLayout(device, &layout_info, nullptr, &pipeline_layout), "vkCreatePipelineLayout failed");

        VkGraphicsPipelineCreateInfo pipeline_info{};
        pipeline_info.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
        pipeline_info.stageCount = 2;
        pipeline_info.pStages = stages;
        pipeline_info.pVertexInputState = &vertex_input;
        pipeline_info.pInputAssemblyState = &input_assembly;
        pipeline_info.pViewportState = &viewport_state;
        pipeline_info.pRasterizationState = &rasterization;
        pipeline_info.pMultisampleState = &multisampling;
        pipeline_info.pDepthStencilState = &depth_stencil;
        pipeline_info.pColorBlendState = &color_blending;
        pipeline_info.layout = pipeline_layout;
        pipeline_info.renderPass = render_pass;
        pipeline_info.subpass = 0;
        const VkResult pipeline_result = vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &pipeline_info, nullptr, &pipeline);
        vkDestroyShaderModule(device, vertex_module, nullptr);
        vkDestroyShaderModule(device, fragment_module, nullptr);
        check_vk(pipeline_result, "vkCreateGraphicsPipelines failed");
    }

    void create_sync_objects() {
        image_available.resize(max_frames);
        render_finished.resize(max_frames);
        in_flight.resize(max_frames);
        for (std::size_t i = 0; i < max_frames; ++i) {
            VkSemaphoreCreateInfo semaphore_info{};
            semaphore_info.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
            check_vk(vkCreateSemaphore(device, &semaphore_info, nullptr, &image_available[i]), "vkCreateSemaphore failed");
            check_vk(vkCreateSemaphore(device, &semaphore_info, nullptr, &render_finished[i]), "vkCreateSemaphore failed");
            VkFenceCreateInfo fence_info{};
            fence_info.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
            fence_info.flags = VK_FENCE_CREATE_SIGNALED_BIT;
            check_vk(vkCreateFence(device, &fence_info, nullptr, &in_flight[i]), "vkCreateFence failed");
        }
    }

    void create_buffer(VkDeviceSize size, VkBufferUsageFlags usage, const void* data, VkBuffer& buffer, VkDeviceMemory& memory) const {
        VkBufferCreateInfo buffer_info{};
        buffer_info.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
        buffer_info.size = size;
        buffer_info.usage = usage;
        buffer_info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
        check_vk(vkCreateBuffer(device, &buffer_info, nullptr, &buffer), "vkCreateBuffer failed");

        VkMemoryRequirements requirements{};
        vkGetBufferMemoryRequirements(device, buffer, &requirements);
        VkMemoryAllocateInfo allocate_info{};
        allocate_info.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
        allocate_info.allocationSize = requirements.size;
        allocate_info.memoryTypeIndex = find_memory_type(requirements.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
        check_vk(vkAllocateMemory(device, &allocate_info, nullptr, &memory), "vkAllocateMemory buffer failed");
        check_vk(vkBindBufferMemory(device, buffer, memory, 0), "vkBindBufferMemory failed");

        void* mapped = nullptr;
        check_vk(vkMapMemory(device, memory, 0, size, 0, &mapped), "vkMapMemory failed");
        std::memcpy(mapped, data, static_cast<std::size_t>(size));
        vkUnmapMemory(device, memory);
    }

    const GpuMesh& get_gpu_mesh(const Mesh& mesh) {
        auto it = meshes.find(&mesh);
        if (it != meshes.end()) {
            return it->second;
        }
        GpuMesh gpu;
        gpu.index_count = static_cast<std::uint32_t>(mesh.indices.size());
        create_buffer(mesh.vertices.size() * sizeof(Vertex), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, mesh.vertices.data(), gpu.vertex_buffer, gpu.vertex_memory);
        create_buffer(mesh.indices.size() * sizeof(std::uint32_t), VK_BUFFER_USAGE_INDEX_BUFFER_BIT, mesh.indices.data(), gpu.index_buffer, gpu.index_memory);
        return meshes.emplace(&mesh, gpu).first->second;
    }

    void record_command_buffer(VkCommandBuffer command_buffer, std::uint32_t image_index, const Scene& scene, const Camera& camera) {
        VkCommandBufferBeginInfo begin_info{};
        begin_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
        check_vk(vkBeginCommandBuffer(command_buffer, &begin_info), "vkBeginCommandBuffer failed");

        VkClearValue clear_values[2]{};
        clear_values[0].color.float32[0] = 0.04F;
        clear_values[0].color.float32[1] = 0.05F;
        clear_values[0].color.float32[2] = 0.08F;
        clear_values[0].color.float32[3] = 1.0F;
        clear_values[1].depthStencil.depth = 1.0F;
        clear_values[1].depthStencil.stencil = 0;

        VkRenderPassBeginInfo render_pass_info{};
        render_pass_info.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
        render_pass_info.renderPass = render_pass;
        render_pass_info.framebuffer = framebuffers[image_index];
        render_pass_info.renderArea.extent = swapchain_extent;
        render_pass_info.clearValueCount = 2;
        render_pass_info.pClearValues = clear_values;
        vkCmdBeginRenderPass(command_buffer, &render_pass_info, VK_SUBPASS_CONTENTS_INLINE);
        vkCmdBindPipeline(command_buffer, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);

        const Mat4 view_projection = camera.projection(true, true) * camera.view();
        const Frustum frustum = Frustum::from_view_projection(view_projection, true);
        for (const Entity* entity : scene.visible_entities(frustum)) {
            const GpuMesh& gpu = get_gpu_mesh(*entity->mesh);
            const VkBuffer buffers[] = {gpu.vertex_buffer};
            const VkDeviceSize offsets[] = {0};
            vkCmdBindVertexBuffers(command_buffer, 0, 1, buffers, offsets);
            vkCmdBindIndexBuffer(command_buffer, gpu.index_buffer, 0, VK_INDEX_TYPE_UINT32);
            const PushConstants constants{entity->model(), view_projection};
            vkCmdPushConstants(command_buffer, pipeline_layout, VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(constants), &constants);
            vkCmdDrawIndexed(command_buffer, gpu.index_count, 1, 0, 0, 0);
        }

        vkCmdEndRenderPass(command_buffer);
        check_vk(vkEndCommandBuffer(command_buffer), "vkEndCommandBuffer failed");
    }

    void render(const Scene& scene, const Camera& camera, int width, int height) {
        if (width <= 0 || height <= 0) {
            return;
        }

        check_vk(vkWaitForFences(device, 1, &in_flight[current_frame], VK_TRUE, std::numeric_limits<std::uint64_t>::max()), "vkWaitForFences failed");
        std::uint32_t image_index = 0;
        const VkResult acquire_result = vkAcquireNextImageKHR(device, swapchain, std::numeric_limits<std::uint64_t>::max(), image_available[current_frame], VK_NULL_HANDLE, &image_index);
        if (acquire_result != VK_SUCCESS && acquire_result != VK_SUBOPTIMAL_KHR) {
            check_vk(acquire_result, "vkAcquireNextImageKHR failed");
        }
        check_vk(vkResetFences(device, 1, &in_flight[current_frame]), "vkResetFences failed");

        VkCommandBuffer command_buffer = command_buffers[image_index];
        check_vk(vkResetCommandBuffer(command_buffer, 0), "vkResetCommandBuffer failed");
        record_command_buffer(command_buffer, image_index, scene, camera);

        const VkPipelineStageFlags wait_stage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
        VkSubmitInfo submit_info{};
        submit_info.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
        submit_info.waitSemaphoreCount = 1;
        submit_info.pWaitSemaphores = &image_available[current_frame];
        submit_info.pWaitDstStageMask = &wait_stage;
        submit_info.commandBufferCount = 1;
        submit_info.pCommandBuffers = &command_buffer;
        submit_info.signalSemaphoreCount = 1;
        submit_info.pSignalSemaphores = &render_finished[current_frame];
        check_vk(vkQueueSubmit(graphics_queue, 1, &submit_info, in_flight[current_frame]), "vkQueueSubmit failed");

        VkPresentInfoKHR present_info{};
        present_info.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
        present_info.waitSemaphoreCount = 1;
        present_info.pWaitSemaphores = &render_finished[current_frame];
        present_info.swapchainCount = 1;
        present_info.pSwapchains = &swapchain;
        present_info.pImageIndices = &image_index;
        const VkResult present_result = vkQueuePresentKHR(present_queue, &present_info);
        if (present_result != VK_SUCCESS && present_result != VK_SUBOPTIMAL_KHR) {
            check_vk(present_result, "vkQueuePresentKHR failed");
        }
        current_frame = (current_frame + 1) % max_frames;
    }

    void cleanup() {
        if (device != VK_NULL_HANDLE) {
            vkDeviceWaitIdle(device);
            for (VkSemaphore semaphore : image_available) {
                if (semaphore != VK_NULL_HANDLE) {
                    vkDestroySemaphore(device, semaphore, nullptr);
                }
            }
            for (VkSemaphore semaphore : render_finished) {
                if (semaphore != VK_NULL_HANDLE) {
                    vkDestroySemaphore(device, semaphore, nullptr);
                }
            }
            for (VkFence fence : in_flight) {
                if (fence != VK_NULL_HANDLE) {
                    vkDestroyFence(device, fence, nullptr);
                }
            }
            if (pipeline != VK_NULL_HANDLE) {
                vkDestroyPipeline(device, pipeline, nullptr);
            }
            if (pipeline_layout != VK_NULL_HANDLE) {
                vkDestroyPipelineLayout(device, pipeline_layout, nullptr);
            }
            if (command_pool != VK_NULL_HANDLE) {
                vkDestroyCommandPool(device, command_pool, nullptr);
            }
            for (VkFramebuffer framebuffer : framebuffers) {
                vkDestroyFramebuffer(device, framebuffer, nullptr);
            }
            for (VkImageView view : image_views) {
                vkDestroyImageView(device, view, nullptr);
            }
            if (depth_view != VK_NULL_HANDLE) {
                vkDestroyImageView(device, depth_view, nullptr);
            }
            if (swapchain != VK_NULL_HANDLE) {
                vkDestroySwapchainKHR(device, swapchain, nullptr);
            }
            if (render_pass != VK_NULL_HANDLE) {
                vkDestroyRenderPass(device, render_pass, nullptr);
            }
            if (depth_image != VK_NULL_HANDLE) {
                vkDestroyImage(device, depth_image, nullptr);
            }
            if (depth_memory != VK_NULL_HANDLE) {
                vkFreeMemory(device, depth_memory, nullptr);
            }
            for (auto& entry : meshes) {
                GpuMesh& gpu = entry.second;
                vkDestroyBuffer(device, gpu.vertex_buffer, nullptr);
                vkDestroyBuffer(device, gpu.index_buffer, nullptr);
                vkFreeMemory(device, gpu.vertex_memory, nullptr);
                vkFreeMemory(device, gpu.index_memory, nullptr);
            }
            meshes.clear();
            vkDestroyDevice(device, nullptr);
            device = VK_NULL_HANDLE;
        }
        if (instance != VK_NULL_HANDLE) {
            if (surface != VK_NULL_HANDLE) {
                vkDestroySurfaceKHR(instance, surface, nullptr);
                surface = VK_NULL_HANDLE;
            }
            vkDestroyInstance(instance, nullptr);
            instance = VK_NULL_HANDLE;
        }
    }

    GLFWwindow* window = nullptr;
    VkInstance instance = VK_NULL_HANDLE;
    VkSurfaceKHR surface = VK_NULL_HANDLE;
    VkPhysicalDevice physical_device = VK_NULL_HANDLE;
    VkDevice device = VK_NULL_HANDLE;
    VkQueue graphics_queue = VK_NULL_HANDLE;
    VkQueue present_queue = VK_NULL_HANDLE;
    std::uint32_t graphics_family = 0;
    VkRenderPass render_pass = VK_NULL_HANDLE;
    VkSwapchainKHR swapchain = VK_NULL_HANDLE;
    VkFormat swapchain_format = VK_FORMAT_UNDEFINED;
    VkExtent2D swapchain_extent{};
    std::vector<VkImage> swapchain_images;
    std::vector<VkImageView> image_views;
    std::vector<VkFramebuffer> framebuffers;
    VkImage depth_image = VK_NULL_HANDLE;
    VkDeviceMemory depth_memory = VK_NULL_HANDLE;
    VkImageView depth_view = VK_NULL_HANDLE;
    VkCommandPool command_pool = VK_NULL_HANDLE;
    std::vector<VkCommandBuffer> command_buffers;
    VkPipelineLayout pipeline_layout = VK_NULL_HANDLE;
    VkPipeline pipeline = VK_NULL_HANDLE;
    std::vector<VkSemaphore> image_available;
    std::vector<VkSemaphore> render_finished;
    std::vector<VkFence> in_flight;
    std::size_t current_frame = 0;
    std::unordered_map<const Mesh*, GpuMesh> meshes;
};

VulkanRenderer::VulkanRenderer(void* native_window, const std::string& shader_directory)
    : impl_(std::make_unique<Impl>(static_cast<GLFWwindow*>(native_window))) {
    impl_->init(shader_directory);
}

VulkanRenderer::~VulkanRenderer() = default;

RenderBackend VulkanRenderer::backend() const {
    return RenderBackend::Vulkan;
}

void VulkanRenderer::render(const Scene& scene, const Camera& camera, int width, int height) {
    impl_->render(scene, camera, width, height);
}

std::unique_ptr<Renderer> make_vulkan_renderer(void* native_window, const std::string& shader_directory) {
    return std::make_unique<VulkanRenderer>(native_window, shader_directory);
}

}
