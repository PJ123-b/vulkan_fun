#include "swapchain.h"

void swapchain::init(GLFWwindow* win, const vk::raii::PhysicalDevice& physdevice, const vk::raii::Device& device, const vk::raii::SurfaceKHR& surface) {
	window_ptr = win;
	physicalDevice_ptr = &physdevice;
	device_ptr = &device;
	surface_ptr = &surface;
}

void swapchain::createSwapChain() {
	std::vector<vk::SurfaceFormatKHR> availableFormats = physicalDevice_ptr->getSurfaceFormatsKHR(*surface_ptr);
	std::vector<vk::PresentModeKHR> availablePresentModes = physicalDevice_ptr->getSurfacePresentModesKHR(*surface_ptr);

	vk::SurfaceCapabilitiesKHR surfaceCapabilities = physicalDevice_ptr->getSurfaceCapabilitiesKHR(*surface_ptr);

	swapChainExtent = chooseSwapExtent(surfaceCapabilities);
	swapChainSurfaceFormat = chooseSwapchainSurfaceFormat(availableFormats);
	uint32_t minImageCount = chooseSwapMinImageCount(surfaceCapabilities);

	vk::SurfaceFormatKHR swapChainSurfaceFormat = chooseSwapchainSurfaceFormat(availableFormats);

	uint32_t imageCount = surfaceCapabilities.minImageCount + 1;

	vk::SwapchainCreateInfoKHR swapChainCreateInfo{};
	swapChainCreateInfo.surface = *surface_ptr;
	swapChainCreateInfo.minImageCount = minImageCount;
	swapChainCreateInfo.imageFormat = swapChainSurfaceFormat.format;
	swapChainCreateInfo.imageColorSpace = swapChainSurfaceFormat.colorSpace;
	swapChainCreateInfo.imageExtent = swapChainExtent;
	swapChainCreateInfo.imageArrayLayers = 1;
	swapChainCreateInfo.imageUsage = vk::ImageUsageFlagBits::eColorAttachment;
	swapChainCreateInfo.imageSharingMode = vk::SharingMode::eExclusive;
	swapChainCreateInfo.preTransform = surfaceCapabilities.currentTransform;
	swapChainCreateInfo.compositeAlpha = vk::CompositeAlphaFlagBitsKHR::eOpaque;
	swapChainCreateInfo.presentMode = chooseSwapPresentMode(availablePresentModes);
	swapChainCreateInfo.clipped = true;
	swapChainCreateInfo.oldSwapchain = nullptr;

	swapChain = vk::raii::SwapchainKHR(*device_ptr, swapChainCreateInfo);
	swapChainImages = swapChain.getImages();
}

vk::SurfaceFormatKHR swapchain::chooseSwapchainSurfaceFormat(const std::vector<vk::SurfaceFormatKHR>& availableFormats) {
	for (const auto& availableFormat : availableFormats) {
		if (availableFormat.format == vk::Format::eB8G8R8A8Srgb && availableFormat.colorSpace == vk::ColorSpaceKHR::eSrgbNonlinear) {
			return availableFormat;
		}
	}

	return availableFormats[0];
}

vk::PresentModeKHR swapchain::chooseSwapPresentMode(const std::vector<vk::PresentModeKHR>& availablePresentModes) {
	assert(std::ranges::any_of(availablePresentModes, [](auto presentMode) {return presentMode == vk::PresentModeKHR::eFifo; }));
	return std::ranges::any_of(availablePresentModes,
		[](const vk::PresentModeKHR value) {return vk::PresentModeKHR::eMailbox == value;}) ?
		vk::PresentModeKHR::eMailbox :
		vk::PresentModeKHR::eFifo;
}

vk::Extent2D swapchain::chooseSwapExtent(const vk::SurfaceCapabilitiesKHR& capabilities) {
	if (capabilities.currentExtent.width != std::numeric_limits<uint32_t>::max()) {
		return capabilities.currentExtent;
	}
	int width, height;
	glfwGetFramebufferSize(window_ptr, &width, &height);

	return {
		std::clamp<uint32_t>(width, capabilities.minImageExtent.width, capabilities.maxImageExtent.width),
		std::clamp<uint32_t>(height, capabilities.minImageExtent.height, capabilities.maxImageExtent.height)
	};
}

void swapchain::createImageViews() {
	assert(swapChainImageViews.empty());
	vk::ImageViewCreateInfo imageViewCreateInfo{};
	imageViewCreateInfo.viewType = vk::ImageViewType::e2D;
	imageViewCreateInfo.format = swapChainSurfaceFormat.format;
	imageViewCreateInfo.subresourceRange = { vk::ImageAspectFlagBits::eColor, 0, 1, 0, 1 };
	imageViewCreateInfo.components = { vk::ComponentSwizzle::eIdentity, vk::ComponentSwizzle::eIdentity, vk::ComponentSwizzle::eIdentity, vk::ComponentSwizzle::eIdentity };

	for (auto& image : swapChainImages) {
		imageViewCreateInfo.image = image;
		swapChainImageViews.emplace_back(vk::raii::ImageView(*device_ptr, imageViewCreateInfo));
	}
}

uint32_t swapchain::chooseSwapMinImageCount(const vk::SurfaceCapabilitiesKHR& capabilities) {
	auto minImageCount = std::max(3u, capabilities.minImageCount);
	if ((0 < capabilities.maxImageCount) && (capabilities.maxImageCount < minImageCount)) {
		minImageCount = capabilities.maxImageCount;
	}
	return minImageCount;
}

void swapchain::cleanupSwapChain() {
	swapChainImageViews.clear();
	swapChain = nullptr;
}