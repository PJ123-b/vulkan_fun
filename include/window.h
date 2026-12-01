#ifndef WINDOW_H
#define WINDOW_H

#include "lib.h"

class HelloTriangleApplication;

class window {
public:
    window() = default;
    ~window();
    window(const window&) = delete;
    window& operator=(const window&) = delete;

    void initWindow(HelloTriangleApplication* app);
    void createSurface(vk::raii::Instance& instance);

    GLFWwindow* getWindow() const { return window_m; }
    const vk::raii::SurfaceKHR& getSurface() const { return surface; }

private:
    GLFWwindow* window_m = nullptr;
    vk::raii::SurfaceKHR surface = nullptr;
};

#endif
