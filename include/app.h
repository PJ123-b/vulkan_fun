#ifndef APP_H
#define APP_H

#include "lib.h"
#include "pipeline.h"
#include "swapchain.h"
#include "window.h"
#include "device.h"
#include "buffer.h"

class HelloTriangleApplication {
public:
	void run();
	static void framebufferResizedCallback(GLFWwindow* window, int width, int height);
	void initVulkan();
	void mainLoop();
	void cleanup();

	uint32_t frameIndex = 0;
	bool framebufferResized = false;
private:
	vk::raii::Context context;
	vk::raii::Instance instance = nullptr;

	vk::raii::DebugUtilsMessengerEXT debugMessenger = nullptr;
	
	window appWindow;
	device_c appDevice;
	pipeline appPipeline;
	swapchain appSwapChain;
	buffer appBuffer;

	vk::PhysicalDeviceFeatures deviceFeatures;
	std::optional<vk::raii::Queue> graphicsQueue;
	std::optional<vk::raii::Queue> presentQueue;
	std::vector<vk::raii::Semaphore> presentCompleteSemaphores;
	std::vector<vk::raii::Semaphore> renderFinishedSemaphores;
	std::vector<vk::raii::Fence> inFlightFences;

	void createInstance();
	static VKAPI_ATTR vk::Bool32 VKAPI_CALL debugCallback(vk::DebugUtilsMessageSeverityFlagBitsEXT severity, vk::DebugUtilsMessageTypeFlagsEXT type, const vk::DebugUtilsMessengerCallbackDataEXT* pCallbackData, void* pUserdata);
	void setupDebugMessenger();
	void createSyncObjects();
	void createRenderPass();
	void recreateSwapChain();
	void drawFrame();
};

#endif

