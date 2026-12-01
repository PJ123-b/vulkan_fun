#ifndef DEVICE_H
#define DEVICE_H

#include "lib.h"

class device_c {
public:
    void init(const vk::raii::Instance& instance, const vk::raii::SurfaceKHR& surface);

    const vk::raii::PhysicalDevice& getPhysicalDevice() const { return physicalDevice; }
    const vk::raii::Device& getDevice() const { return device; }
    const vk::raii::Queue& getQueue() const { return queue; }
    std::uint32_t getQueueFamilyIndex() const { return queueFamilyIndex; }
    bool supportsCompute() const { return compute; }

private:
    vk::raii::PhysicalDevice physicalDevice = nullptr;
    vk::raii::Device device = nullptr;
    vk::raii::Queue queue = nullptr;
    std::uint32_t queueFamilyIndex{};
    bool compute{};
};

#endif
