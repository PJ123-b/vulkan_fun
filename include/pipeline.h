#ifndef PIPELINE_H
#define PIPELINE_H

#include "lib.h"

class pipeline {
public:
    void rebuild(const vk::raii::Device& device, vk::Format colorFormat,
                 vk::Format depthFormat = vk::Format::eUndefined);
    static vk::raii::ShaderModule loadShader(const vk::raii::Device& device, const char* filename);
    const vk::raii::Pipeline& getPipeline() const { return graphicsPipeline; }
    vk::PipelineLayout layout() const { return *pipelineLayout; }

private:
    vk::raii::PipelineLayout pipelineLayout = nullptr;
    vk::raii::Pipeline graphicsPipeline = nullptr;
};

#endif
