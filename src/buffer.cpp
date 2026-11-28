#include "buffer.h"

void buffer::init(const vk::raii::Device& dev,
	uint32_t queueFamilyIndex,
	const std::vector<vk::Image>& images,
	vk::Extent2D extent,
	const std::vector<vk::raii::ImageView>& imageViews,
	const vk::raii::Pipeline& pipeline) {
	device_ptr = &dev;
	queueFamilyIndex_m = queueFamilyIndex;
	swapChainImages_ptr = &images;
	swapChainExtent = extent;
	swapChainImageViews_ptr = &imageViews;
	graphicsPipeline_ptr = &pipeline;
}

void buffer::updateExtent(vk::Extent2D extent) {
	swapChainExtent = extent;
}

void buffer::createCommandPool() {
	vk::CommandPoolCreateInfo poolInfo{};
	poolInfo.flags = vk::CommandPoolCreateFlagBits::eResetCommandBuffer;
	poolInfo.queueFamilyIndex = queueFamilyIndex_m;

	commandPool = vk::raii::CommandPool(*device_ptr, poolInfo);
}

void buffer::createCommandBuffers() {
	vk::CommandBufferAllocateInfo allocInfo{};
	allocInfo.commandPool = commandPool;
	allocInfo.level = vk::CommandBufferLevel::ePrimary;
	allocInfo.commandBufferCount = MAX_FRAMES_IN_FLIGHT;

	commandBuffers = vk::raii::CommandBuffers(*device_ptr, allocInfo);
}

void buffer::recordCommandBuffer(uint32_t imageIndex) {
	commandBuffers[frameIndex].reset();
	commandBuffers[frameIndex].begin({});

	// Before starting rendering, transition the swapchain image to vk::ImageLayout::eColorAttachmentOptimal
	transition_image_layout(imageIndex,
		vk::ImageLayout::eUndefined,
		vk::ImageLayout::eColorAttachmentOptimal,
		{},														// srcAccessMask (no need to wait for previous operations)
		vk::AccessFlagBits2::eColorAttachmentWrite,				// dstAccessMask
		vk::PipelineStageFlagBits2::eColorAttachmentOutput,		// srcStage
		vk::PipelineStageFlagBits2::eColorAttachmentOutput);	// dstStage

	// Set up the color attachment
	vk::ClearValue clearColor = vk::ClearColorValue(0.0f, 0.0f, 0.0f, 0.0f);
	vk::RenderingAttachmentInfo attachmentInfo{};
	attachmentInfo.imageView = *(*swapChainImageViews_ptr)[imageIndex];
	attachmentInfo.imageLayout = vk::ImageLayout::eColorAttachmentOptimal;
	attachmentInfo.loadOp = vk::AttachmentLoadOp::eClear;
	attachmentInfo.storeOp = vk::AttachmentStoreOp::eStore;
	attachmentInfo.clearValue = clearColor;

	// Set up the rendering info
	vk::RenderingInfo renderingInfo{};
	renderingInfo.renderArea.offset = vk::Offset2D{ 0, 0 };
	renderingInfo.renderArea.extent = swapChainExtent;
	renderingInfo.layerCount = 1;
	renderingInfo.colorAttachmentCount = 1;
	renderingInfo.pColorAttachments = &attachmentInfo;

	// Begin rendering
	commandBuffers[frameIndex].beginRendering(renderingInfo);

	// Render commands
	commandBuffers[frameIndex].bindPipeline(vk::PipelineBindPoint::eGraphics, **graphicsPipeline_ptr);
	commandBuffers[frameIndex].setViewport(0, vk::Viewport(0.0f, 0.0f, static_cast<float>(swapChainExtent.width), static_cast<float>(swapChainExtent.height), 0.0f, 1.0f));
	commandBuffers[frameIndex].setScissor(0, vk::Rect2D(vk::Offset2D{ 0, 0 }, swapChainExtent));
	commandBuffers[frameIndex].draw(3, 1, 0, 0); // Vertex count, Instance Count, First Vertex, First Instance

	// End Rendering
	commandBuffers[frameIndex].endRendering();

	// After rendering, transition the swapchain image to vk::ImageLayout::ePresentSrcKHR
	transition_image_layout(imageIndex,
		vk::ImageLayout::eColorAttachmentOptimal,
		vk::ImageLayout::ePresentSrcKHR,
		vk::AccessFlagBits2::eColorAttachmentWrite,		// srcAccessMask
		{},												// dstAccessMask
		vk::PipelineStageFlagBits2::eColorAttachmentOutput, //srcStage
		vk::PipelineStageFlagBits2::eBottomOfPipe		// dstStage
	);

	// End command buffer
	commandBuffers[frameIndex].end();
}

void buffer::transition_image_layout(uint32_t imageIndex,
	vk::ImageLayout old_layout,
	vk::ImageLayout new_layout,
	vk::AccessFlags2 src_access_mask,
	vk::AccessFlags2 dst_access_mask,
	vk::PipelineStageFlags2 src_stage_mask,
	vk::PipelineStageFlags2 dst_stage_mask) {

	vk::ImageMemoryBarrier2 barrier{};

	barrier.srcStageMask = src_stage_mask;
	barrier.srcAccessMask = src_access_mask;
	barrier.dstStageMask = dst_stage_mask;
	barrier.dstAccessMask = dst_access_mask;
	barrier.oldLayout = old_layout;
	barrier.newLayout = new_layout;
	barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
	barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
	barrier.image = (*swapChainImages_ptr)[imageIndex];

	barrier.subresourceRange.aspectMask = vk::ImageAspectFlagBits::eColor;
	barrier.subresourceRange.baseMipLevel = 0;
	barrier.subresourceRange.levelCount = 1;
	barrier.subresourceRange.baseArrayLayer = 0;
	barrier.subresourceRange.layerCount = 1;

	vk::DependencyInfo dependency_info{};
	dependency_info.dependencyFlags = {};
	dependency_info.imageMemoryBarrierCount = 1;
	dependency_info.pImageMemoryBarriers = &barrier;

	commandBuffers[frameIndex].pipelineBarrier2(dependency_info);
}

void buffer::cleanup() {
	commandBuffers.clear();
	commandPool = nullptr;
}
