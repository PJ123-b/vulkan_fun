#include "window.h"
#include "app.h"

void window::init(HelloTriangleApplication* app) {
	app_ptr = app;
}

void window::initWindow() {
	glfwInit();

	glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API); // We don't need to work in OpenGL
	glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE); // No need for resizability, yet

	window_m = glfwCreateWindow(WIDTH, HEIGHT, "Christian Dior Denim Flow", nullptr, nullptr);
	glfwSetWindowUserPointer(window_m, app_ptr);
	glfwSetFramebufferSizeCallback(window_m, HelloTriangleApplication::framebufferResizedCallback);
}

void window::createSurface(vk::raii::Instance& inst) { 
	VkSurfaceKHR _surface;
	if (glfwCreateWindowSurface(*inst, window_m, nullptr, &_surface) != 0) {
		throw std::runtime_error("Failed to create window surface!");
	}
	surface = vk::raii::SurfaceKHR(inst, _surface);
}

VkWin32SurfaceCreateInfoKHR createSurfaceInfo{};

void window::surfaceInfo(vk::raii::Instance& inst) {
	createSurfaceInfo.sType = VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR;
	createSurfaceInfo.hwnd = glfwGetWin32Window(window_m);
	createSurfaceInfo.hinstance = GetModuleHandle(nullptr);
	surface = inst.createWin32SurfaceKHR(createSurfaceInfo);}