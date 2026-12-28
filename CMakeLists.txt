cmake_minimum_required(VERSION 3.20)

project(warzone_engine VERSION 0.1.0 LANGUAGES CXX)

option(WZ_BUILD_TESTS "Build unit tests" ON)
option(WZ_WITH_OPENGL "Build OpenGL renderer backend" ON)
option(WZ_WITH_VULKAN "Build Vulkan renderer backend" ON)

function(wz_enable_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endfunction()

add_library(wz_core
    src/engine.cpp
    src/game.cpp
    src/math.cpp
    src/mesh.cpp
    src/scene.cpp
)
target_include_directories(wz_core PUBLIC include)
target_compile_features(wz_core PUBLIC cxx_std_20)
wz_enable_warnings(wz_core)

if(TARGET glfw)
    set(WZ_GLFW_TARGET glfw)
elseif(TARGET glfw3::glfw)
    set(WZ_GLFW_TARGET glfw3::glfw)
else()
    find_package(glfw3 QUIET)
    if(TARGET glfw)
        set(WZ_GLFW_TARGET glfw)
    elseif(TARGET glfw3::glfw)
        set(WZ_GLFW_TARGET glfw3::glfw)
    endif()
endif()

set(WZ_HAVE_OPENGL FALSE)
set(WZ_HAVE_VULKAN FALSE)

if(WZ_WITH_OPENGL)
    find_package(OpenGL QUIET)
    if(WZ_GLFW_TARGET AND OpenGL_FOUND)
        add_library(wz_opengl src/opengl/opengl_renderer.cpp)
        target_link_libraries(wz_opengl PUBLIC wz_core ${WZ_GLFW_TARGET} OpenGL::GL)
        target_compile_features(wz_opengl PUBLIC cxx_std_20)
        wz_enable_warnings(wz_opengl)
        set(WZ_HAVE_OPENGL TRUE)
    else()
        message(WARNING "OpenGL backend disabled: GLFW3 or OpenGL development files not found")
    endif()
endif()

if(WZ_WITH_VULKAN)
    find_package(Vulkan QUIET)
    if(WZ_GLFW_TARGET AND Vulkan_FOUND)
        add_library(wz_vulkan src/vulkan/vulkan_renderer.cpp)
        target_link_libraries(wz_vulkan PUBLIC wz_core ${WZ_GLFW_TARGET} Vulkan::Vulkan)
        target_compile_features(wz_vulkan PUBLIC cxx_std_20)
        wz_enable_warnings(wz_vulkan)
        set(WZ_HAVE_VULKAN TRUE)
    else()
        message(WARNING "Vulkan backend disabled: GLFW3 or Vulkan development files not found")
    endif()
endif()

if(WZ_HAVE_OPENGL OR WZ_HAVE_VULKAN)
    add_executable(wz_demo src/main.cpp)
    target_link_libraries(wz_demo PRIVATE wz_core ${WZ_GLFW_TARGET})
    target_compile_features(wz_demo PRIVATE cxx_std_20)
    wz_enable_warnings(wz_demo)

    if(WZ_HAVE_OPENGL)
        target_link_libraries(wz_demo PRIVATE wz_opengl)
        target_compile_definitions(wz_demo PRIVATE WZ_WITH_OPENGL)
    endif()

    if(WZ_HAVE_VULKAN)
        target_link_libraries(wz_demo PRIVATE wz_vulkan)
        target_compile_definitions(wz_demo PRIVATE WZ_WITH_VULKAN)
        find_program(WZ_GLSLANGVALIDATOR NAMES glslangValidator)
        if(WZ_GLSLANGVALIDATOR)
            set(WZ_SHADER_OUTPUT_DIR "${CMAKE_CURRENT_BINARY_DIR}/shaders")
            file(MAKE_DIRECTORY "${WZ_SHADER_OUTPUT_DIR}")
            add_custom_command(
                OUTPUT "${WZ_SHADER_OUTPUT_DIR}/cube_vert.spv" "${WZ_SHADER_OUTPUT_DIR}/cube_frag.spv"
                COMMAND "${WZ_GLSLANGVALIDATOR}" -V "${CMAKE_CURRENT_SOURCE_DIR}/shaders/cube.vert" -o "${WZ_SHADER_OUTPUT_DIR}/cube_vert.spv"
                COMMAND "${WZ_GLSLANGVALIDATOR}" -V "${CMAKE_CURRENT_SOURCE_DIR}/shaders/cube.frag" -o "${WZ_SHADER_OUTPUT_DIR}/cube_frag.spv"
                DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/shaders/cube.vert" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/cube.frag"
                VERBATIM
            )
            add_custom_target(wz_vulkan_shaders DEPENDS "${WZ_SHADER_OUTPUT_DIR}/cube_vert.spv" "${WZ_SHADER_OUTPUT_DIR}/cube_frag.spv")
            add_dependencies(wz_demo wz_vulkan_shaders)
            target_compile_definitions(wz_demo PRIVATE WZ_VULKAN_SHADER_DIR="${WZ_SHADER_OUTPUT_DIR}")
        else()
            target_compile_definitions(wz_demo PRIVATE WZ_VULKAN_SHADER_DIR="${CMAKE_CURRENT_SOURCE_DIR}/shaders")
            message(WARNING "glslangValidator not found: Vulkan demo requires cube_vert.spv and cube_frag.spv in WZ_VULKAN_SHADER_DIR")
        endif()
    endif()
else()
    message(WARNING "No graphics backend available: wz_demo will not be built")
endif()

if(WZ_BUILD_TESTS)
    enable_testing()
    add_executable(wz_tests tests/tests.cpp)
    target_link_libraries(wz_tests PRIVATE wz_core)
    target_compile_features(wz_tests PRIVATE cxx_std_20)
    wz_enable_warnings(wz_tests)
    add_test(NAME wz_tests COMMAND wz_tests)
endif()
