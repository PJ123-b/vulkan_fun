#ifndef SWAPCHAIN_H
#define SWAPCHAIN_H

#include "lib.h"

class swapchain {
public:
	void init(GLFWwindow* win,const vk::raii::PhysicalDevice& physdevice,const vk::raii::Device& device,const vk::raii::SurfaceKHR& surface);
	void createSwapChain();
	vk::SurfaceFormatKHR chooseSwapchainSurfaceFormat(const std::vector<vk::SurfaceFormatKHR>& availableFormats);
	vk::PresentModeKHR chooseSwapPresentMode(const std::vector<vk::PresentModeKHR>& availablePresentModes);
	vk::Extent2D chooseSwapExtent(const vk::SurfaceCapabilitiesKHR& capabilities);
	void createImageViews();
	uint32_t chooseSwapMinImageCount(const vk::SurfaceCapabilitiesKHR& capabilities);
	void cleanupSwapChain();

	vk::raii::SwapchainKHR& getSwapChain() { return swapChain; }
	const std::vector<vk::Image>& getImages() const { return swapChainImages; }
	const std::vector<vk::raii::ImageView>& getImageViews() const { return swapChainImageViews; }
	vk::SurfaceFormatKHR getSurfaceFormat() const { return swapChainSurfaceFormat; }
	vk::Extent2D getExtent() const { return swapChainExtent; }
private:
	GLFWwindow* window_ptr = nullptr;
	const vk::raii::PhysicalDevice* physicalDevice_ptr = nullptr;
	const vk::raii::Device* device_ptr = nullptr;
	const vk::raii::SurfaceKHR* surface_ptr = nullptr;
	vk::raii::SwapchainKHR swapChain = nullptr;
	std::vector<vk::Image> swapChainImages;
	vk::SurfaceFormatKHR swapChainSurfaceFormat;
	vk::Extent2D swapChainExtent;
	std::vector <vk::raii::ImageView> swapChainImageViews;
};

#endif
