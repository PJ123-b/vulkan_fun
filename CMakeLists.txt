cmake_minimum_required(VERSION 3.30.4)
project(vulkan LANGUAGES CXX)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

option(VULKAN_FUN_BUILD_VIEWER "Build the interactive Vulkan viewer" ON)

add_library(fem_physics STATIC
    src/physics/material.cpp
    src/physics/elements.cpp
    src/physics/world.cpp
    src/physics/collision.cpp
    src/physics/vbd.cpp
    src/physics/scenes.cpp
    src/physics/demo_options.cpp
)
target_compile_features(fem_physics PUBLIC cxx_std_20)
target_include_directories(fem_physics PUBLIC include)

add_executable(fem_demo src/physics/demo_main.cpp)
target_link_libraries(fem_demo PRIVATE fem_physics)

include(CTest)
if(BUILD_TESTING)
    add_executable(fem_tests tests/physics_tests.cpp)
    target_include_directories(fem_tests PRIVATE src/physics)
    target_link_libraries(fem_tests PRIVATE fem_physics)
    add_test(NAME fem_numerics COMMAND fem_tests)
endif()

if(NOT VULKAN_FUN_BUILD_VIEWER)
    return()
endif()

set(EXTERNAL_DIR "${CMAKE_CURRENT_SOURCE_DIR}/External_Libraries")
set(GLFW_DIR "${EXTERNAL_DIR}/GLFW")
set(VULKAN_DIR "${EXTERNAL_DIR}/Vulkan")
if(WIN32 AND CMAKE_SIZEOF_VOID_P EQUAL 8)
    if(EXISTS "${VULKAN_DIR}/Include/vulkan/vulkan.h" AND EXISTS "${VULKAN_DIR}/Lib/vulkan-1.lib")
        set(Vulkan_INCLUDE_DIR "${VULKAN_DIR}/Include" CACHE PATH "Vulkan headers")
        set(Vulkan_LIBRARY "${VULKAN_DIR}/Lib/vulkan-1.lib" CACHE FILEPATH "Vulkan library")
    endif()
    if(EXISTS "${GLFW_DIR}/include/GLFW/glfw3.h" AND EXISTS "${GLFW_DIR}/lib-vc2022/glfw3.lib")
        add_library(glfw STATIC IMPORTED)
        set_target_properties(glfw PROPERTIES
            IMPORTED_LOCATION "${GLFW_DIR}/lib-vc2022/glfw3.lib"
            INTERFACE_INCLUDE_DIRECTORIES "${GLFW_DIR}/include"
            INTERFACE_LINK_LIBRARIES gdi32
        )
    endif()
endif()

find_package(Vulkan 1.4 REQUIRED)

option(VULKAN_FUN_FETCH_GLFW "Download GLFW when a local package is unavailable" ON)
if(NOT TARGET glfw)
    if(VULKAN_FUN_FETCH_GLFW)
        find_package(glfw3 CONFIG QUIET)
        if(NOT TARGET glfw)
            include(FetchContent)
            set(GLFW_BUILD_DOCS OFF CACHE BOOL "Build GLFW documentation")
            set(GLFW_INSTALL OFF CACHE BOOL "Install GLFW")
            FetchContent_Declare(glfw
                URL https://codeload.github.com/glfw/glfw/tar.gz/7b6aead9fb88b3623e3b3725ebb42670cbe4c579
                URL_HASH SHA256=169d49096e339caabbc12e1762273c5cb9130a535a282ba46cf5c14ab6e55694
            )
            FetchContent_MakeAvailable(glfw)
        endif()
    else()
        find_package(glfw3 CONFIG REQUIRED)
    endif()
endif()

add_executable(vulkan
    src/app.cpp
    src/buffer.cpp
    src/device.cpp
    src/main.cpp
    src/pipeline.cpp
    src/swapchain.cpp
    src/window.cpp
)
target_compile_features(vulkan PRIVATE cxx_std_20)

target_include_directories(vulkan PRIVATE include)
target_link_libraries(vulkan PRIVATE Vulkan::Vulkan glfw fem_physics)
set_property(TARGET vulkan PROPERTY VS_DEBUGGER_WORKING_DIRECTORY "$<TARGET_FILE_DIR:vulkan>")

find_program(SLANGC_EXECUTABLE NAMES slangc HINTS "$ENV{VULKAN_SDK}/Bin")
set(SHADER_OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/compiled-shaders/slang.spv")
if(SLANGC_EXECUTABLE)
    set(SHADER_INPUT "${CMAKE_CURRENT_SOURCE_DIR}/shaders/shader.slang")
    set(SHADER_COMMAND "${SLANGC_EXECUTABLE}" "${SHADER_INPUT}"
        -target spirv -profile spirv_1_4 -emit-spirv-directly
        -fvk-use-entrypoint-name -entry vertMain -entry fragMain -o "${SHADER_OUTPUT}")
else()
    set(SHADER_INPUT "${CMAKE_CURRENT_SOURCE_DIR}/shaders/slang.spv")
    set(SHADER_COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${SHADER_INPUT}" "${SHADER_OUTPUT}")
endif()

add_custom_command(
    OUTPUT "${SHADER_OUTPUT}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/compiled-shaders"
    COMMAND ${SHADER_COMMAND}
    DEPENDS "${SHADER_INPUT}"
    VERBATIM
)
add_custom_target(vulkan_shader
    COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:vulkan>/shaders"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${SHADER_OUTPUT}" "$<TARGET_FILE_DIR:vulkan>/shaders/slang.spv"
    DEPENDS "${SHADER_OUTPUT}"
    VERBATIM
)
add_dependencies(vulkan vulkan_shader)
