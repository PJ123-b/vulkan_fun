#include "app.h"

#include <chrono>
#include <cstring>
#include <string>

HelloTriangleApplication::HelloTriangleApplication(physics::DemoOptions options) : options_(std::move(options)) {}

void HelloTriangleApplication::run() {
    appWindow.initWindow(this);
    try {
        initVulkan();
        if (!options_.triangle) loadScene(options_.scene);
        mainLoop();
        appDevice.getDevice().waitIdle();
    } catch (...) {
        if (*appDevice.getDevice()) {
            // A late error can occur while another frame is still in flight.
            try { appDevice.getDevice().waitIdle(); } catch (const vk::SystemError&) {}
        }
        throw;
    }
    if (options_.verifyGpu) {
        std::cout << "gpu_verified_frames=" << verifiedFrames_
                  << " max_component_error=" << maxGpuDifference_ << '\n';
    }
}

void HelloTriangleApplication::framebufferResizedCallback(GLFWwindow* window, int, int) {
    auto* app = static_cast<HelloTriangleApplication*>(glfwGetWindowUserPointer(window));
    app->framebufferResized = true;
}

void HelloTriangleApplication::keyCallback(GLFWwindow* window, int key, int, int action, int) {
    if (action != GLFW_PRESS) return;
    auto* app = static_cast<HelloTriangleApplication*>(glfwGetWindowUserPointer(window));
    if (key == GLFW_KEY_ESCAPE) glfwSetWindowShouldClose(window, GLFW_TRUE);
    if (app->options_.triangle) return;
    if (key == GLFW_KEY_SPACE) app->paused_ = !app->paused_;
    if (key == GLFW_KEY_R) app->requestedScene_ = app->options_.scene;
    if (key >= GLFW_KEY_1 && key < GLFW_KEY_1 + static_cast<int>(physics::sceneCount)) {
        app->requestedScene_ = static_cast<physics::SceneId>(key - GLFW_KEY_1 + 1);
    }
}

void HelloTriangleApplication::createInstance() {
    const vk::ApplicationInfo appInfo("Vulkan FEM", 1, "vulkan_fun", 1, vk::ApiVersion14);
    std::uint32_t requiredCount = 0;
    const char* const* required = glfwGetRequiredInstanceExtensions(&requiredCount);
    if (!required) throw std::runtime_error("GLFW has no Vulkan window-system extensions");
    std::vector<const char*> extensions(required, required+requiredCount);
    std::vector<const char*> layers;
#ifndef NDEBUG
    const auto available = context.enumerateInstanceLayerProperties();
    constexpr const char* validation = "VK_LAYER_KHRONOS_validation";
    if (std::ranges::any_of(available, [&](const auto& entry) { return std::strcmp(entry.layerName, validation) == 0; })) {
        layers.push_back(validation);
        extensions.push_back(vk::EXTDebugUtilsExtensionName);
    } else {
        std::cerr << "VK_LAYER_KHRONOS_validation is unavailable\n";
    }
#endif
    vk::InstanceCreateInfo info;
    info.setPApplicationInfo(&appInfo).setPEnabledLayerNames(layers).setPEnabledExtensionNames(extensions);
    instance = vk::raii::Instance(context, info);
    if (!layers.empty()) {
        using Severity = vk::DebugUtilsMessageSeverityFlagBitsEXT;
        using Type = vk::DebugUtilsMessageTypeFlagBitsEXT;
        vk::DebugUtilsMessengerCreateInfoEXT debugInfo;
        debugInfo.setMessageSeverity(Severity::eWarning | Severity::eError)
            .setMessageType(Type::eGeneral | Type::ePerformance | Type::eValidation)
            .setPfnUserCallback(&debugCallback);
        debugMessenger = vk::raii::DebugUtilsMessengerEXT(instance, debugInfo);
    }
}

VKAPI_ATTR vk::Bool32 VKAPI_CALL HelloTriangleApplication::debugCallback(vk::DebugUtilsMessageSeverityFlagBitsEXT severity,
        vk::DebugUtilsMessageTypeFlagsEXT, const vk::DebugUtilsMessengerCallbackDataEXT* data, void*) {
    std::cerr << "Vulkan " << vk::to_string(severity) << ": " << data->pMessage << '\n';
    return VK_FALSE;
}

void HelloTriangleApplication::initVulkan() {
    createInstance();
    appWindow.createSurface(instance);
    appDevice.init(instance, appWindow.getSurface());
    appSwapChain.init(appWindow.getWindow(), appDevice.getPhysicalDevice(), appDevice.getDevice(), appWindow.getSurface());
    rebuildTargets();
    appBuffer.init(appDevice.getDevice(), appDevice.getQueueFamilyIndex(), appSwapChain.getImages(),
        appSwapChain.getExtent(), appSwapChain.getImageViews(), appPipeline);
    appBuffer.createCommandPool();
    appBuffer.createCommandBuffers();

    const auto& device = appDevice.getDevice();
    for (std::uint32_t i = 0; i < MAX_FRAMES_IN_FLIGHT; ++i) {
        presentCompleteSemaphores.emplace_back(device, vk::SemaphoreCreateInfo());
        inFlightFences.emplace_back(device, vk::FenceCreateInfo(vk::FenceCreateFlagBits::eSignaled));
    }
}

void HelloTriangleApplication::createPresentSemaphores() {
    renderFinishedSemaphores.clear();
    for (std::size_t i = 0; i < appSwapChain.getImages().size(); ++i) {
        renderFinishedSemaphores.emplace_back(appDevice.getDevice(), vk::SemaphoreCreateInfo());
    }
}

void HelloTriangleApplication::rebuildTargets() {
    appSwapChain.createSwapChain();
    appSwapChain.createImageViews();
    if (!options_.triangle) {
        depth_.rebuild(appDevice.getPhysicalDevice(), appDevice.getDevice(), appSwapChain.getExtent(), appSwapChain.getImages().size());
    }
    appPipeline.rebuild(appDevice.getDevice(), appSwapChain.getSurfaceFormat().format, depth_.format());
    createPresentSemaphores();
}

void HelloTriangleApplication::recreateSwapChain() {
    GLFWwindow* window = appWindow.getWindow();
    int width = 0, height = 0;
    glfwGetFramebufferSize(window, &width, &height);
    while ((width == 0 || height == 0) && !glfwWindowShouldClose(window)) {
        glfwWaitEvents();
        glfwGetFramebufferSize(window, &width, &height);
    }
    if (glfwWindowShouldClose(window)) return;
    appDevice.getDevice().waitIdle();
    appSwapChain.cleanupSwapChain();
    rebuildTargets();
    appBuffer.updateExtent(appSwapChain.getExtent());
    framebufferResized = false;
}

void HelloTriangleApplication::loadScene(physics::SceneId id) {
    auto next = physics::makeScene(id, options_);
    auto render = std::make_unique<MeshRenderer>(appDevice.getPhysicalDevice(), appDevice.getDevice(), next,
        appDevice.supportsCompute() && !options_.cpuMesh, options_.verifyGpu);
    appDevice.getDevice().waitIdle();
    mesh_ = std::move(render);
    scene_ = std::move(next);
    options_.scene = id;
    simulatedTime_ = 0;
    const std::string title = "Vulkan FEM | " + std::string(physics::sceneName(id));
    glfwSetWindowTitle(appWindow.getWindow(), title.c_str());
}

void HelloTriangleApplication::stepSimulation() {
    const double timestep = options_.frameTime/options_.substeps;
    for (unsigned i = 0; i < options_.substeps; ++i) {
        simulatedTime_ += timestep;
        scene_.applyLoads(simulatedTime_, options_);
        scene_.world.step(timestep, options_.solver);
    }
}

void HelloTriangleApplication::mainLoop() {
    using Clock = std::chrono::steady_clock;
    GLFWwindow* window = appWindow.getWindow();
    if (options_.triangle) glfwSetWindowTitle(window, "Vulkan | Triangle");
    auto previous = Clock::now();
    double elapsed = 0;
    unsigned rendered = 0;
    while (!glfwWindowShouldClose(window) && (!options_.frames || rendered < *options_.frames)) {
        glfwPollEvents();
        if (requestedScene_) {
            loadScene(*requestedScene_);
            requestedScene_.reset();
            elapsed = 0;
        }
        const auto now = Clock::now();
        elapsed = std::min(elapsed + std::chrono::duration<double>(now-previous).count(), 4*options_.frameTime);
        previous = now;
        if (mesh_ && !paused_) {
            if (options_.frames) {
                stepSimulation();
            } else {
                while (elapsed >= options_.frameTime) {
                    elapsed -= options_.frameTime;
                    stepSimulation();
                }
            }
        } else {
            elapsed = 0;
        }
        if (drawFrame()) ++rendered;
    }
}

bool HelloTriangleApplication::drawFrame() {
    const auto& device = appDevice.getDevice();
    const auto frameFence = *inFlightFences[frameIndex];
    if (device.waitForFences(frameFence, true, UINT64_MAX) != vk::Result::eSuccess) {
        throw std::runtime_error("Failed to wait for frame fence");
    }

    bool suboptimal = false;
    std::uint32_t imageIndex;
    try {
        auto [result, index] = appSwapChain.getSwapChain().acquireNextImage(
            UINT64_MAX, *presentCompleteSemaphores[frameIndex], nullptr);
        if (result != vk::Result::eSuccess && result != vk::Result::eSuboptimalKHR) {
            throw std::runtime_error("Failed to acquire swapchain image");
        }
        suboptimal = result == vk::Result::eSuboptimalKHR;
        imageIndex = index;
    } catch (const vk::OutOfDateKHRError&) {
        recreateSwapChain();
        return false;
    }

    if (mesh_) mesh_->update(frameIndex, scene_.world.positions());
    appBuffer.frameIndex = frameIndex;
    appBuffer.recordCommandBuffer(imageIndex, mesh_.get(), depth_);

    const vk::PipelineStageFlags stage = vk::PipelineStageFlagBits::eColorAttachmentOutput;
    const auto wait = *presentCompleteSemaphores[frameIndex];
    const auto signal = *renderFinishedSemaphores[imageIndex];
    const auto command = *appBuffer.getCommandBuffer(frameIndex);
    const vk::SubmitInfo submission(wait, stage, command, signal);
    device.resetFences(frameFence);
    appDevice.getQueue().submit(submission, frameFence);
    if (options_.verifyGpu) {
        if (device.waitForFences(frameFence, true, UINT64_MAX) != vk::Result::eSuccess) {
            throw std::runtime_error("Failed to wait for compute verification");
        }
        maxGpuDifference_ = std::max(maxGpuDifference_, mesh_->verify(frameIndex));
        ++verifiedFrames_;
    }

    const auto swapchain = *appSwapChain.getSwapChain();
    const vk::PresentInfoKHR present(signal, swapchain, imageIndex);
    try {
        suboptimal |= appDevice.getQueue().presentKHR(present) == vk::Result::eSuboptimalKHR;
    } catch (const vk::OutOfDateKHRError&) {
        suboptimal = true;
    }
    if (suboptimal || framebufferResized) recreateSwapChain();
    frameIndex = (frameIndex + 1) % MAX_FRAMES_IN_FLIGHT;
    return true;
}
