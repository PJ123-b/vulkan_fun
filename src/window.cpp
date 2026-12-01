#include "window.h"
#include "app.h"

void window::initWindow(HelloTriangleApplication* app) {
    if (!glfwInit()) throw std::runtime_error("GLFW could not open the window system");
    if (!glfwVulkanSupported()) {
        glfwTerminate();
        throw std::runtime_error("GLFW could not find a Vulkan loader and graphics driver");
    }

    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    window_m = glfwCreateWindow(WIDTH, HEIGHT, "Vulkan FEM", nullptr, nullptr);
    if (!window_m) {
        glfwTerminate();
        throw std::runtime_error("GLFW could not create the Vulkan window");
    }
    glfwSetWindowUserPointer(window_m, app);
    glfwSetFramebufferSizeCallback(window_m, HelloTriangleApplication::framebufferResizedCallback);
    glfwSetKeyCallback(window_m, HelloTriangleApplication::keyCallback);
}

void window::createSurface(vk::raii::Instance& instance) {
    VkSurfaceKHR handle = VK_NULL_HANDLE;
    if (glfwCreateWindowSurface(*instance, window_m, nullptr, &handle) != VK_SUCCESS) {
        throw std::runtime_error("Failed to create Vulkan window surface");
    }
    surface = vk::raii::SurfaceKHR(instance, handle);
}

window::~window() {
    surface = nullptr;
    if (window_m) {
        glfwDestroyWindow(window_m);
        glfwTerminate();
    }
}
