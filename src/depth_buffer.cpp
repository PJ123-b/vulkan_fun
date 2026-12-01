#include "depth_buffer.h"

#include "render_memory.h"

void DepthBuffer::rebuild(const vk::raii::PhysicalDevice& physical, const vk::raii::Device& device,
                          vk::Extent2D extent, std::size_t imageCount) {
    clear();
    for (auto format : {vk::Format::eD32Sfloat, vk::Format::eD16Unorm}) {
        if (physical.getFormatProperties(format).optimalTilingFeatures & vk::FormatFeatureFlagBits::eDepthStencilAttachment) {
            format_ = format;
            break;
        }
    }
    if (format_ == vk::Format::eUndefined) throw std::runtime_error("No supported depth attachment format");

    const auto memory = physical.getMemoryProperties();
    attachments_.reserve(imageCount);
    for (std::size_t i = 0; i < imageCount; ++i) {
        Attachment attachment;
        vk::ImageCreateInfo info{};
        info.setImageType(vk::ImageType::e2D).setFormat(format_)
            .setExtent(vk::Extent3D(extent.width, extent.height, 1)).setMipLevels(1).setArrayLayers(1)
            .setSamples(vk::SampleCountFlagBits::e1).setUsage(vk::ImageUsageFlagBits::eDepthStencilAttachment);
        attachment.image = vk::raii::Image(device, info);
        const auto requirements = attachment.image.getMemoryRequirements();
        const auto index = renderMemoryType(memory, requirements.memoryTypeBits, vk::MemoryPropertyFlagBits::eDeviceLocal);
        attachment.memory = vk::raii::DeviceMemory(device, vk::MemoryAllocateInfo(requirements.size, index));
        attachment.image.bindMemory(*attachment.memory, 0);
        const vk::ImageSubresourceRange range(vk::ImageAspectFlagBits::eDepth, 0, 1, 0, 1);
        attachment.view = vk::raii::ImageView(device,
            vk::ImageViewCreateInfo({}, *attachment.image, vk::ImageViewType::e2D, format_, {}, range));
        attachments_.push_back(std::move(attachment));
    }
}

void DepthBuffer::clear() {
    attachments_.clear();
    format_ = vk::Format::eUndefined;
}

vk::RenderingAttachmentInfo DepthBuffer::prepare(const vk::raii::CommandBuffer& commands, std::uint32_t imageIndex) const {
    const auto& attachment = attachments_.at(imageIndex);
    const auto tests = vk::PipelineStageFlagBits2::eEarlyFragmentTests | vk::PipelineStageFlagBits2::eLateFragmentTests;
    vk::ImageMemoryBarrier2 barrier{};
    barrier.setSrcStageMask(tests).setSrcAccessMask(vk::AccessFlagBits2::eDepthStencilAttachmentWrite)
        .setDstStageMask(tests).setDstAccessMask(vk::AccessFlagBits2::eDepthStencilAttachmentRead |
                                                vk::AccessFlagBits2::eDepthStencilAttachmentWrite)
        .setOldLayout(vk::ImageLayout::eUndefined).setNewLayout(vk::ImageLayout::eDepthAttachmentOptimal)
        .setSrcQueueFamilyIndex(VK_QUEUE_FAMILY_IGNORED).setDstQueueFamilyIndex(VK_QUEUE_FAMILY_IGNORED)
        .setImage(*attachment.image).setSubresourceRange(vk::ImageSubresourceRange(vk::ImageAspectFlagBits::eDepth,0,1,0,1));
    commands.pipelineBarrier2(vk::DependencyInfo{}.setImageMemoryBarriers(barrier));
    vk::RenderingAttachmentInfo result{};
    result.setImageView(*attachment.view).setImageLayout(vk::ImageLayout::eDepthAttachmentOptimal)
        .setLoadOp(vk::AttachmentLoadOp::eClear).setStoreOp(vk::AttachmentStoreOp::eDontCare)
        .setClearValue(vk::ClearValue(vk::ClearDepthStencilValue(1.0f, 0)));
    return result;
}
