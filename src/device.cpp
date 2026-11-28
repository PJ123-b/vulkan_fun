#include "device.h"

void device_c::init(const vk::raii::Instance& inst, const vk::raii::SurfaceKHR& surf) {
	instance_ptr = &inst;
	surface_ptr = &surf;
}

void device_c::createLogicalDevice() {
	// find the index of the first queue family that supports graphics
	std::vector<vk::QueueFamilyProperties> queueFamilyProperties = physicalDevice.getQueueFamilyProperties();

	// get the first index into queueFamilyProperties which supports both graphics and present
	uint32_t queueIndex = ~0;
	for (uint32_t qfpIndex = 0; qfpIndex < queueFamilyProperties.size(); qfpIndex++) {
		if ((queueFamilyProperties[qfpIndex].queueFlags & vk::QueueFlagBits::eGraphics) &&
			physicalDevice.getSurfaceSupportKHR(qfpIndex, *surface_ptr)) {
			// found a queue family that supports both graphics and present
			queueIndex = qfpIndex;
			break;
		}
	}
	if (queueIndex == ~0) {
		throw std::runtime_error("Could not find a queue that supports both graphics and present -> terminating");
	}

	queueFamilyIndex_m = queueIndex;

	// query for Vulkan 1.3 features
	vk::StructureChain<vk::PhysicalDeviceFeatures2, vk::PhysicalDeviceVulkan13Features, vk::PhysicalDeviceExtendedDynamicStateFeaturesEXT> featureChain{};

	featureChain.get<vk::PhysicalDeviceVulkan13Features>().dynamicRendering = VK_TRUE;
	featureChain.get<vk::PhysicalDeviceVulkan13Features>().synchronization2 = VK_TRUE;
	featureChain.get<vk::PhysicalDeviceExtendedDynamicStateFeaturesEXT>().extendedDynamicState = VK_TRUE;

	std::vector requiredDeviceExtension = {
		vk::KHRSwapchainExtensionName
	};

	// create a Device
	float queuePriority = 0.5f;
	vk::DeviceQueueCreateInfo deviceQueueCreateInfo{};
	deviceQueueCreateInfo.queueFamilyIndex = queueIndex;
	deviceQueueCreateInfo.queueCount = 1;
	deviceQueueCreateInfo.pQueuePriorities = &queuePriority;

	vk::DeviceCreateInfo deviceCreateInfo{};
	deviceCreateInfo.pNext = &featureChain.get<vk::PhysicalDeviceFeatures2>();
	deviceCreateInfo.queueCreateInfoCount = 1;
	deviceCreateInfo.pQueueCreateInfos = &deviceQueueCreateInfo;
	deviceCreateInfo.enabledExtensionCount = static_cast<uint32_t>(requiredDeviceExtension.size());
	deviceCreateInfo.ppEnabledExtensionNames = requiredDeviceExtension.data();

	device = vk::raii::Device(physicalDevice, deviceCreateInfo);
	queue = vk::raii::Queue(device, queueIndex, 0);
}

void device_c::pickPhysicalDevice() {
	auto physicalDevices = vk::raii::PhysicalDevices(*instance_ptr);
	if (physicalDevices.empty()) {
		throw std::runtime_error("Failed to find any GPUs with Vulkan support");
	}

	// We make a multimap to order GPUs based on a score
	std::multimap<int, vk::raii::PhysicalDevice> candidates;

	for (auto const& pd : physicalDevices) {
		auto deviceProperties = pd.getProperties();
		auto deviceFeatures = pd.getFeatures();
		uint32_t score = 0;

		// A Discrete GPU property is very good
		if (deviceProperties.deviceType == vk::PhysicalDeviceType::eDiscreteGpu) {
			score += 1000;
		}

		// Maximum possible size of textures affects graphics quality
		score += (deviceProperties.limits.maxImageDimension2D + deviceProperties.limits.maxImageDimension3D);

		// Application can't function without geometry shaders
		if (!deviceFeatures.geometryShader) {
			continue;
		}
		candidates.insert(std::make_pair(score, pd));
	}

	// Check if chosen GPU is good at all
	if (!candidates.empty() && candidates.rbegin()->first > 0) {
		physicalDevice = candidates.rbegin()->second;
	}
	else
	{
		throw std::runtime_error("Failed to find a suitable GPU!");
	}
}

std::vector<char const*> device_c::getRequiredExtensions() { 
	uint32_t glfwExtensionCount = 0;
	auto glfwExtensions = glfwGetRequiredInstanceExtensions(&glfwExtensionCount);

	std::vector extensions(glfwExtensions, glfwExtensions + glfwExtensionCount);
	if (enableValidationLayers) {
		extensions.push_back(vk::EXTDebugUtilsExtensionName);
	}

	return extensions;
}

void device_c::cleanup() {
	queue = nullptr;
	device = nullptr;
	physicalDevice = nullptr;
}