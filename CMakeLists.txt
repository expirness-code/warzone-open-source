cmake_minimum_required(VERSION 3.20)

project(warzone_engine VERSION 0.1.0 LANGUAGES CXX)

option(WZ_BUILD_TESTS "Build unit tests" ON)
option(WZ_WITH_OPENGL "Build OpenGL renderer backend" ON)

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

if(WZ_HAVE_OPENGL)
    add_executable(wz_demo src/main.cpp)
    target_link_libraries(wz_demo PRIVATE wz_core wz_opengl ${WZ_GLFW_TARGET})
    target_compile_features(wz_demo PRIVATE cxx_std_20)
    wz_enable_warnings(wz_demo)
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
