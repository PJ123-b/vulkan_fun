#ifndef DEVICE_H
#define DEVICE_H

#include "lib.h"

class device_c {
public:
	void init(const vk::raii::Instance& inst, const vk::raii::SurfaceKHR& surf);
	void cleanup();
	void createLogicalDevice();

	void pickPhysicalDevice();
	std::vector<const char*> getRequiredExtensions();

	vk::raii::PhysicalDevice& getPhysicalDevice() { return physicalDevice; }
	vk::raii::Device& getDevice() { return device; }
	vk::raii::Queue& getQueue() { return queue; }
	uint32_t getQueueFamilyIndex() const { return queueFamilyIndex_m; }
private:
	const vk::raii::Instance* instance_ptr = nullptr;
	vk::raii::PhysicalDevice physicalDevice = nullptr;
	vk::raii::Device device = nullptr;
	vk::raii::Queue queue = nullptr;
	const vk::raii::SurfaceKHR* surface_ptr = nullptr;
	uint32_t queueFamilyIndex_m = 0;
	std::vector<const char*> deviceExtensions = {
		vk::KHRSwapchainExtensionName,
		vk::KHRSpirv14ExtensionName,
		vk::KHRSynchronization2ExtensionName,
		vk::KHRCreateRenderpass2ExtensionName
	};
};

#endif
