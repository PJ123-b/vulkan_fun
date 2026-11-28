#ifndef WINDOW_H
#define WINDOW_H

#include "lib.h"

class HelloTriangleApplication;

class window {
public:
	void init(HelloTriangleApplication* app);
	void initWindow();
	void createSurface(vk::raii::Instance& inst);
	void surfaceInfo(vk::raii::Instance& inst);

	GLFWwindow* getWindow() const { return window_m; }
	vk::raii::SurfaceKHR& getSurface() { return surface; }
private:
	HelloTriangleApplication* app_ptr = nullptr;
	GLFWwindow* window_m = nullptr;
	vk::raii::SurfaceKHR surface = nullptr;
};

#endif