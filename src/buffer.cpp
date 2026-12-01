#include "buffer.h"

#include "depth_buffer.h"
#include "mesh_renderer.h"
#include "pipeline.h"

void buffer::init(const vk::raii::Device& dev,
	uint32_t queueFamilyIndex,
	const std::vector<vk::Image>& images,
	vk::Extent2D extent,
	const std::vector<vk::raii::ImageView>& imageViews,
	const pipeline& graphics) {
	device_ptr = &dev;
	queueFamilyIndex_m = queueFamilyIndex;
	swapChainImages_ptr = &images;
	swapChainExtent = extent;
	swapChainImageViews_ptr = &imageViews;
	graphicsPipeline_ptr = &graphics;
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

void buffer::recordCommandBuffer(uint32_t imageIndex, const MeshRenderer* mesh, const DepthBuffer& depth) {
	auto& commands = commandBuffers[frameIndex];
	commands.reset();
	commands.begin({});
	if (mesh) mesh->recordExpansion(commands, frameIndex);

	// Before starting rendering, transition the swapchain image to vk::ImageLayout::eColorAttachmentOptimal
	transition_image_layout(imageIndex,
		vk::ImageLayout::eUndefined,
		vk::ImageLayout::eColorAttachmentOptimal,
		{},														// srcAccessMask (no need to wait for previous operations)
		vk::AccessFlagBits2::eColorAttachmentWrite,				// dstAccessMask
		vk::PipelineStageFlagBits2::eColorAttachmentOutput,		// srcStage
		vk::PipelineStageFlagBits2::eColorAttachmentOutput);	// dstStage

	// Set up the color attachment
	vk::ClearValue clearColor = mesh ? vk::ClearColorValue(0.016f,0.024f,0.041f,1.0f) :
		vk::ClearColorValue(0.0f,0.0f,0.0f,0.0f);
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
	vk::RenderingAttachmentInfo depthInfo;
	if (mesh) {
		depthInfo = depth.prepare(commands, imageIndex);
		renderingInfo.pDepthAttachment = &depthInfo;
	}

	// Begin rendering
	commands.beginRendering(renderingInfo);

	// Render commands
	commands.bindPipeline(vk::PipelineBindPoint::eGraphics, *graphicsPipeline_ptr->getPipeline());
	commands.setViewport(0, vk::Viewport(0.0f, 0.0f, static_cast<float>(swapChainExtent.width), static_cast<float>(swapChainExtent.height), 0.0f, 1.0f));
	commands.setScissor(0, vk::Rect2D(vk::Offset2D{ 0, 0 }, swapChainExtent));
	if (mesh) mesh->draw(commands, graphicsPipeline_ptr->layout(), frameIndex, swapChainExtent);
	else commands.draw(3, 1, 0, 0);

	// End Rendering
	commands.endRendering();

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
	commands.end();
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
