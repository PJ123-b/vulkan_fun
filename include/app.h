#ifndef APP_H
#define APP_H

#include "buffer.h"
#include "depth_buffer.h"
#include "device.h"
#include "mesh_renderer.h"
#include "pipeline.h"
#include "swapchain.h"
#include "window.h"

#include <memory>

class HelloTriangleApplication {
public:
    explicit HelloTriangleApplication(physics::DemoOptions options);
    void run();
    static void framebufferResizedCallback(GLFWwindow* window, int width, int height);
    static void keyCallback(GLFWwindow* window, int key, int scancode, int action, int mods);

private:
    void createInstance();
    void initVulkan();
    void createPresentSemaphores();
    void rebuildTargets();
    void recreateSwapChain();
    void loadScene(physics::SceneId scene);
    void stepSimulation();
    void mainLoop();
    bool drawFrame();
    static VKAPI_ATTR vk::Bool32 VKAPI_CALL debugCallback(vk::DebugUtilsMessageSeverityFlagBitsEXT severity,
        vk::DebugUtilsMessageTypeFlagsEXT type, const vk::DebugUtilsMessengerCallbackDataEXT* data, void* user);

    physics::DemoOptions options_;
    physics::Scene scene_;
    std::optional<physics::SceneId> requestedScene_;
    double simulatedTime_{};
    double maxGpuDifference_{};
    std::uint32_t verifiedFrames_{};

    vk::raii::Context context;
    vk::raii::Instance instance = nullptr;
    vk::raii::DebugUtilsMessengerEXT debugMessenger = nullptr;
    window appWindow;
    device_c appDevice;
    swapchain appSwapChain;
    pipeline appPipeline;
    DepthBuffer depth_;
    std::unique_ptr<MeshRenderer> mesh_;
    buffer appBuffer;
    std::vector<vk::raii::Semaphore> presentCompleteSemaphores;
    std::vector<vk::raii::Semaphore> renderFinishedSemaphores;
    std::vector<vk::raii::Fence> inFlightFences;
    std::uint32_t frameIndex{};
    bool framebufferResized{}, paused_{};
};

#endif
