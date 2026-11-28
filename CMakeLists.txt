cmake_minimum_required(VERSION 3.30.4)
project(vulkan LANGUAGES CXX)

find_package(Vulkan REQUIRED)
find_package(glfw3 CONFIG REQUIRED)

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
target_link_libraries(vulkan PRIVATE Vulkan::Vulkan glfw)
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
