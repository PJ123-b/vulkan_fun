#include "lib.h"
#include "app.h"

void HelloTriangleApplication::run() {
	appWindow.init(this);
	appWindow.initWindow();
	initVulkan();
	mainLoop();
	cleanup();
}

void HelloTriangleApplication::framebufferResizedCallback(GLFWwindow* window, int width, int height) {
	auto app = reinterpret_cast<HelloTriangleApplication*>(glfwGetWindowUserPointer(window));
	app->framebufferResized = true;
}

void HelloTriangleApplication::initVulkan() {
	createInstance();
	setupDebugMessenger();
	appWindow.createSurface(instance);
	appDevice.init(instance, appWindow.getSurface());
	appDevice.pickPhysicalDevice();
	appDevice.createLogicalDevice();
	appSwapChain.init(appWindow.getWindow(), appDevice.getPhysicalDevice(), appDevice.getDevice(), appWindow.getSurface());
	appSwapChain.createSwapChain();
	appSwapChain.createImageViews();
	appPipeline.init(appDevice.getDevice(), appSwapChain.getSurfaceFormat(), appSwapChain.getExtent());
	appPipeline.createGraphicsPipeline();
	appBuffer.init(appDevice.getDevice(),
		appDevice.getQueueFamilyIndex(),
		appSwapChain.getImages(),
		appSwapChain.getExtent(),
		appSwapChain.getImageViews(),
		appPipeline.getPipeline());
	appBuffer.createCommandPool();
	appBuffer.createCommandBuffers();
	createSyncObjects();
}

void HelloTriangleApplication::createInstance() {
	vk::ApplicationInfo appInfo;
	appInfo.pApplicationName = "Hello Triangle";
	appInfo.applicationVersion = VK_MAKE_VERSION(1, 0, 0);
	appInfo.pEngineName = "No Engine";
	appInfo.engineVersion = VK_MAKE_VERSION(1, 0, 0);
	appInfo.apiVersion = vk::ApiVersion14;

	// Get required layers
	std::vector<char const*> requiredLayers;
	if (enableValidationLayers) {
		requiredLayers.assign(validationLayers.begin(), validationLayers.end());
	}

	// Check if required layers are supported by Vulkan implementation
	auto layerProperties = context.enumerateInstanceLayerProperties();
	if (std::ranges::any_of(requiredLayers, [&layerProperties](auto const& requiredLayer) {
		return std::ranges::none_of(layerProperties,
			[requiredLayer](auto const& layerProperty)
			{ return strcmp(layerProperty.layerName, requiredLayer) == 0; });
		}))
	{
		throw std::runtime_error("One or more required layers are not supported!");
	}

	// Get required instance extensions from GLFW
	uint32_t glfwExtensionCount = 0;
	auto glfwExtensions = glfwGetRequiredInstanceExtensions(&glfwExtensionCount);

	auto extensions_required = appDevice.getRequiredExtensions();

	// Check if required GLFW extensions are supported by the Vulkan implementation
	auto extensionProperties = context.enumerateInstanceExtensionProperties();
	for (uint32_t i = 0; i < glfwExtensionCount; i++) {
		if (std::ranges::none_of(extensionProperties, [glfwExtension = glfwExtensions[i]](auto const& extensionProperty)
			{return strcmp(extensionProperty.extensionName, glfwExtension) == 0;})) {
			throw std::runtime_error("Required GLFW extension not supported!");
		}
	}

	vk::InstanceCreateInfo createInfo;
	createInfo.pApplicationInfo = &appInfo;
	createInfo.enabledLayerCount = static_cast<uint32_t>(requiredLayers.size());
	createInfo.ppEnabledLayerNames = requiredLayers.data();
	createInfo.enabledExtensionCount = static_cast<uint32_t>(extensions_required.size());
	createInfo.ppEnabledExtensionNames = extensions_required.data();

	instance = vk::raii::Instance(context, createInfo);

	auto extensions = context.enumerateInstanceExtensionProperties();

	std::cout << "Available Extensions:\n";
	for (const auto& extension : extensions) {
		std::cout << '\t' << extension.extensionName << "\n";
	}

	std::cout << "Supported GLFW Extensions:\n";
	for (uint32_t i = 0; i < glfwExtensionCount; i++) {
		auto glfwExtension = glfwExtensions[i];
		for (const auto& extension : extensions) {
			if (strcmp(extension.extensionName, glfwExtension) == 0) {
				std::cout << '\t' << extension.extensionName << "\n";
			}
		}
	}
}

VKAPI_ATTR vk::Bool32 VKAPI_CALL HelloTriangleApplication::debugCallback(vk::DebugUtilsMessageSeverityFlagBitsEXT severity, vk::DebugUtilsMessageTypeFlagsEXT type, const vk::DebugUtilsMessengerCallbackDataEXT* pCallbackData, void* pUserdata) { // take
	if (severity >= vk::DebugUtilsMessageSeverityFlagBitsEXT::eInfo) { // Return any validation layer that has severity greater than Info
		std::cerr << "\n" << "Validation Layer: Type " << to_string(type) << " message: " << pCallbackData->pMessage << std::endl;
	}
	return VK_FALSE;
}

void HelloTriangleApplication::setupDebugMessenger() {
	if (!enableValidationLayers) return;

	vk::DebugUtilsMessageSeverityFlagsEXT severityFlags(vk::DebugUtilsMessageSeverityFlagBitsEXT::eVerbose | vk::DebugUtilsMessageSeverityFlagBitsEXT::eWarning | vk::DebugUtilsMessageSeverityFlagBitsEXT::eError);
	vk::DebugUtilsMessageTypeFlagsEXT messageTypeFlags(vk::DebugUtilsMessageTypeFlagBitsEXT::eGeneral | vk::DebugUtilsMessageTypeFlagBitsEXT::ePerformance | vk::DebugUtilsMessageTypeFlagBitsEXT::eValidation);
	vk::DebugUtilsMessengerCreateInfoEXT debugUtilsMessengerCreateInfoEXT;

	debugUtilsMessengerCreateInfoEXT.messageSeverity = severityFlags;
	debugUtilsMessengerCreateInfoEXT.messageType = messageTypeFlags;
	debugUtilsMessengerCreateInfoEXT.pfnUserCallback = &debugCallback;

	debugMessenger = instance.createDebugUtilsMessengerEXT(debugUtilsMessengerCreateInfoEXT);
}

void HelloTriangleApplication::createSyncObjects() {
	assert(presentCompleteSemaphores.empty() && renderFinishedSemaphores.empty() && inFlightFences.empty());
	for (size_t i = 0; i < appSwapChain.getImages().size(); i++) {
		renderFinishedSemaphores.emplace_back(appDevice.getDevice(), vk::SemaphoreCreateInfo());
	}
	for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
		vk::FenceCreateInfo fenceInfo{};
		presentCompleteSemaphores.emplace_back(appDevice.getDevice(), vk::SemaphoreCreateInfo());
		inFlightFences.emplace_back(appDevice.getDevice(), vk::FenceCreateInfo(fenceInfo.flags = vk::FenceCreateFlagBits::eSignaled));
	}
}

void HelloTriangleApplication::createRenderPass() {
	vk::SubpassDependency dependency{};
	dependency.srcSubpass = vk::SubpassExternal;
	dependency.dstSubpass = 0;
	dependency.srcStageMask = vk::PipelineStageFlagBits::eColorAttachmentOutput;
	dependency.dstStageMask = vk::PipelineStageFlagBits::eColorAttachmentOutput;
	dependency.srcAccessMask = vk::AccessFlagBits::eNone;
	dependency.dstAccessMask = vk::AccessFlagBits::eColorAttachmentWrite;

	vk::RenderPassCreateInfo renderPassInfo{};
	renderPassInfo.dependencyCount = 1;
	renderPassInfo.pDependencies = &dependency;
}

void HelloTriangleApplication::recreateSwapChain() {
	int width, height = 0;
	glfwGetFramebufferSize(appWindow.getWindow(), &width, &height);
	while (width == 0 || height == 0) {
		glfwGetFramebufferSize(appWindow.getWindow(), &width, &height);
		glfwWaitEvents();
	}

	appDevice.getDevice().waitIdle();

	appSwapChain.cleanupSwapChain();

	appSwapChain.init(appWindow.getWindow(), appDevice.getPhysicalDevice(), appDevice.getDevice(), appWindow.getSurface());
	appSwapChain.createSwapChain();
	appSwapChain.createImageViews();
}


void HelloTriangleApplication::mainLoop() {
	while (!glfwWindowShouldClose(appWindow.getWindow())) {
		glfwPollEvents();
		drawFrame();
	}

	appDevice.getDevice().waitIdle();
}

void HelloTriangleApplication::drawFrame() {
	auto fenceResult = appDevice.getDevice().waitForFences(*inFlightFences[frameIndex], vk::True, UINT64_MAX);
	if (fenceResult != vk::Result::eSuccess) {
		throw std::runtime_error("Failed to wait for fence!");
	};

	vk::Result result;
	uint32_t imageIndex;
	try {
		auto [acquireResult, acquiredImageIndex] = appSwapChain.getSwapChain().acquireNextImage(
			UINT64_MAX, *presentCompleteSemaphores[frameIndex], nullptr);
		result = acquireResult;
		imageIndex = acquiredImageIndex;
	}
	catch (const vk::OutOfDateKHRError){
		HelloTriangleApplication::recreateSwapChain();
		return;
	}

	if (result != vk::Result::eSuccess && result != vk::Result::eSuboptimalKHR) {
		assert(result == vk::Result::eTimeout || result == vk::Result::eSuboptimalKHR);
		throw std::runtime_error("Failed to Acquire Swapchain Image!");
	}

	// Only reset the fence if we are submitting work
	appDevice.getDevice().resetFences(*inFlightFences[frameIndex]);

	appBuffer.frameIndex = frameIndex;
	appBuffer.recordCommandBuffer(imageIndex);

	vk::PipelineStageFlags waitDestinationStageMask(vk::PipelineStageFlagBits::eColorAttachmentOutput);
	vk::SubmitInfo submitInfo{};
	submitInfo.waitSemaphoreCount = 1;
	submitInfo.pWaitSemaphores = &*presentCompleteSemaphores[frameIndex];
	submitInfo.pWaitDstStageMask = &waitDestinationStageMask;
	submitInfo.commandBufferCount = 1;
	submitInfo.pCommandBuffers = &*appBuffer.getCommandBuffer(frameIndex);
	submitInfo.signalSemaphoreCount = 1;
	submitInfo.pSignalSemaphores = &*renderFinishedSemaphores[imageIndex];

	appDevice.getQueue().submit(submitInfo, *inFlightFences[frameIndex]);

	vk::PresentInfoKHR presentInfoKHR{};
	presentInfoKHR.waitSemaphoreCount = 1;
	presentInfoKHR.pWaitSemaphores = &*renderFinishedSemaphores[imageIndex];
	presentInfoKHR.swapchainCount = 1;
	presentInfoKHR.pSwapchains = &*appSwapChain.getSwapChain();
	presentInfoKHR.pImageIndices = &imageIndex;

	try {
		result = appDevice.getQueue().presentKHR(presentInfoKHR);
	}
	catch (const vk::OutOfDateKHRError) {
		framebufferResized = false;
		HelloTriangleApplication::recreateSwapChain();
		return;
	}

	if ((result == vk::Result::eSuboptimalKHR) || framebufferResized) {
		framebufferResized = false;
		HelloTriangleApplication::recreateSwapChain();
	}
	else {
		// There are not other success codes than eSuccess; on any other error code, presentKHR already threw an exception
		assert(result == vk::Result::eSuccess);
	}

	frameIndex = (frameIndex + 1) % MAX_FRAMES_IN_FLIGHT;
}

void HelloTriangleApplication::cleanup() {
	appDevice.getDevice().waitIdle();
	
	appBuffer.cleanup();
	appPipeline.cleanup();
	appSwapChain.cleanupSwapChain();
	
	inFlightFences.clear();
	presentCompleteSemaphores.clear();
	renderFinishedSemaphores.clear();
	
	appDevice.cleanup();

	appWindow.getSurface() = nullptr;
	debugMessenger = nullptr;
	instance = nullptr;
	glfwDestroyWindow(appWindow.getWindow());
	glfwTerminate();
}