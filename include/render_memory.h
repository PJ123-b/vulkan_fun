#pragma once

#include "lib.h"

inline std::uint32_t renderMemoryType(const vk::PhysicalDeviceMemoryProperties& properties, std::uint32_t bits,
                                     vk::MemoryPropertyFlags required) {
    for (std::uint32_t i = 0; i < properties.memoryTypeCount; ++i) {
        if ((bits & (1u << i)) && (properties.memoryTypes[i].propertyFlags & required) == required) return i;
    }
    throw std::runtime_error("No compatible Vulkan memory type for render resource");
}
