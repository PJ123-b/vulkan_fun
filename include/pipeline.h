#ifndef PIPELINE_H
#define PIPELINE_H

#include "lib.h"

class pipeline {
public:
	void init(const vk::raii::Device& device,
		vk::SurfaceFormatKHR surfaceFormat,
		vk::Extent2D extent);
	void cleanup();
	void createGraphicsPipeline();
	static std::vector<char> readFile(const std::string& filename);
	[[nodiscard]] vk::raii::ShaderModule createShaderModule(const std::vector<char>& code) const;
	const vk::raii::Pipeline& getPipeline() const { return graphicsPipeline; }
private:
	const vk::raii::Device* device_ptr = nullptr;
	vk::SurfaceFormatKHR swapChainSurfaceFormat;
	vk::Extent2D swapChainExtent;
	vk::raii::PipelineLayout pipelineLayout = nullptr;
	vk::raii::Pipeline graphicsPipeline = nullptr;
};

#endif
