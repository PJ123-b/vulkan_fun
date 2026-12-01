#ifndef BUFFER_H
#define BUFFER_H

#include "lib.h"

class pipeline;
class MeshRenderer;
class DepthBuffer;

class buffer {
public:
	void init(const vk::raii::Device& dev,
		uint32_t queueFamilyIndex,
		const std::vector<vk::Image>& images,
		vk::Extent2D extent,
		const std::vector<vk::raii::ImageView>& imageViews,
		const pipeline& graphics);
	void updateExtent(vk::Extent2D extent);
	void createCommandPool();
	void createCommandBuffers();
	void recordCommandBuffer(uint32_t imageIndex, const MeshRenderer* mesh, const DepthBuffer& depth);
	void transition_image_layout(uint32_t imageIndex,
		vk::ImageLayout old_layout,
		vk::ImageLayout new_layout,
		vk::AccessFlags2 src_access_mask,
		vk::AccessFlags2 dst_access_mask,
		vk::PipelineStageFlags2 src_stage_mask,
		vk::PipelineStageFlags2 dst_stage_mask);

	vk::raii::CommandBuffer& getCommandBuffer(uint32_t index) { return commandBuffers[index]; }

	uint32_t frameIndex = 0;
private:
	const vk::raii::Device* device_ptr = nullptr;
	uint32_t queueFamilyIndex_m = 0;
	const std::vector<vk::Image>* swapChainImages_ptr = nullptr;
	vk::Extent2D swapChainExtent{};
	const std::vector<vk::raii::ImageView>* swapChainImageViews_ptr = nullptr;
	const pipeline* graphicsPipeline_ptr = nullptr;
	vk::raii::CommandPool commandPool = nullptr;
	std::vector<vk::raii::CommandBuffer> commandBuffers;
};


#endif

