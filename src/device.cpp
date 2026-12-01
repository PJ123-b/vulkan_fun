#include "device.h"

#include <cstring>

namespace {

struct GraphicsQueue {
    std::uint32_t index;
    bool compute;
};

std::optional<GraphicsQueue> findQueue(const vk::raii::PhysicalDevice& physical, vk::SurfaceKHR surface) {
    std::optional<GraphicsQueue> selected;
    const auto families = physical.getQueueFamilyProperties();
    for (std::uint32_t i = 0; i < families.size(); ++i) {
        const auto flags = families[i].queueFlags;
        if (!(flags & vk::QueueFlagBits::eGraphics) || !physical.getSurfaceSupportKHR(i, surface)) continue;
        selected = GraphicsQueue{i, bool(flags & vk::QueueFlagBits::eCompute)};
        if (selected->compute) break;
    }
    return selected;
}

} // namespace

void device_c::init(const vk::raii::Instance& instance, const vk::raii::SurfaceKHR& surface) {
    constexpr const char* extension = vk::KHRSwapchainExtensionName;
    int bestScore = -1;
    auto devices = instance.enumeratePhysicalDevices();
    for (auto& candidate : devices) {
        const auto props = candidate.getProperties();
        if (props.apiVersion < vk::ApiVersion14) continue;
        const auto features = candidate.getFeatures2<vk::PhysicalDeviceFeatures2, vk::PhysicalDeviceVulkan13Features>();
        const auto& core13 = features.get<vk::PhysicalDeviceVulkan13Features>();
        if (!core13.dynamicRendering || !core13.synchronization2) continue;
        const auto extensions = candidate.enumerateDeviceExtensionProperties();
        if (std::ranges::none_of(extensions, [&](const auto& entry) {
            return std::strcmp(entry.extensionName, extension) == 0;
        })) continue;
        const auto family = findQueue(candidate, *surface);
        if (!family || candidate.getSurfaceFormatsKHR(*surface).empty() ||
            candidate.getSurfacePresentModesKHR(*surface).empty()) continue;

        const int score = (props.deviceType == vk::PhysicalDeviceType::eDiscreteGpu ? 2 : 0) + family->compute;
        if (score <= bestScore) continue;
        bestScore = score;
        physicalDevice = std::move(candidate);
        queueFamilyIndex = family->index;
        compute = family->compute;
    }
    if (bestScore < 0) {
        throw std::runtime_error("Need a Vulkan 1.4 graphics driver with presentation, dynamic rendering, and synchronization2");
    }

    constexpr float priority = 1;
    const vk::DeviceQueueCreateInfo queueInfo({}, queueFamilyIndex, 1, &priority);
    vk::PhysicalDeviceVulkan13Features core13;
    core13.setDynamicRendering(true).setSynchronization2(true);
    auto core11 = physicalDevice.getFeatures2<vk::PhysicalDeviceFeatures2, vk::PhysicalDeviceVulkan11Features>()
        .get<vk::PhysicalDeviceVulkan11Features>();
    const bool drawParameters = core11.shaderDrawParameters;
    core11 = vk::PhysicalDeviceVulkan11Features{};
    core11.setShaderDrawParameters(drawParameters).setPNext(&core13);
    vk::DeviceCreateInfo info;
    info.setPNext(&core11).setQueueCreateInfos(queueInfo).setPEnabledExtensionNames(extension);
    device = vk::raii::Device(physicalDevice, info);
    queue = vk::raii::Queue(device, queueFamilyIndex, 0);
}
