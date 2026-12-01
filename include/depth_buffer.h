#pragma once

#include "lib.h"

class DepthBuffer {
public:
    void rebuild(const vk::raii::PhysicalDevice& physical, const vk::raii::Device& device,
                 vk::Extent2D extent, std::size_t imageCount);
    void clear();
    vk::Format format() const { return format_; }
    vk::RenderingAttachmentInfo prepare(const vk::raii::CommandBuffer& commands, std::uint32_t imageIndex) const;

private:
    struct Attachment {
        vk::raii::DeviceMemory memory = nullptr;
        vk::raii::Image image = nullptr;
        vk::raii::ImageView view = nullptr;
    };
    std::vector<Attachment> attachments_;
    vk::Format format_ = vk::Format::eUndefined;
};
