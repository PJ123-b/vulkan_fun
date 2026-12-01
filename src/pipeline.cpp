#include "pipeline.h"

#include "mesh_geometry.h"

vk::raii::ShaderModule pipeline::loadShader(const vk::raii::Device& device, const char* filename) {
    std::ifstream file(filename, std::ios::ate | std::ios::binary);
    const std::streamoff size = file.tellg();
    if (size <= 0 || size % sizeof(std::uint32_t) != 0) {
        throw std::runtime_error(std::string("Missing or invalid SPIR-V shader: ") + filename);
    }
    std::vector<std::uint32_t> words(static_cast<std::size_t>(size) / sizeof(std::uint32_t));
    file.seekg(0);
    if (!file.read(reinterpret_cast<char*>(words.data()), size) || words.front() != 0x07230203u) {
        throw std::runtime_error(std::string("Could not read SPIR-V shader: ") + filename);
    }
    return vk::raii::ShaderModule(device, vk::ShaderModuleCreateInfo({}, words));
}

void pipeline::rebuild(const vk::raii::Device& device, vk::Format colorFormat, vk::Format depthFormat) {
    const bool mesh = depthFormat != vk::Format::eUndefined;
    const auto shader = loadShader(device, mesh ? "shaders/physics/mesh.spv" : "shaders/slang.spv");
    const std::array stages{
        vk::PipelineShaderStageCreateInfo({}, vk::ShaderStageFlagBits::eVertex, *shader, "vertMain"),
        vk::PipelineShaderStageCreateInfo({}, vk::ShaderStageFlagBits::eFragment, *shader, "fragMain")
    };
    const std::array states{vk::DynamicState::eViewport, vk::DynamicState::eScissor};
    const vk::PipelineDynamicStateCreateInfo dynamicInfo({}, states);

    vk::PipelineVertexInputStateCreateInfo vertexInput;
    const vk::VertexInputBindingDescription binding(0, sizeof(MeshVertex), vk::VertexInputRate::eVertex);
    const std::array attributes{
        vk::VertexInputAttributeDescription(0, 0, vk::Format::eR32G32B32A32Sfloat, offsetof(MeshVertex, point)),
        vk::VertexInputAttributeDescription(1, 0, vk::Format::eR32G32B32A32Sfloat, offsetof(MeshVertex, color))
    };
    if (mesh) vertexInput.setVertexBindingDescriptions(binding).setVertexAttributeDescriptions(attributes);
    const vk::PipelineInputAssemblyStateCreateInfo assembly({}, vk::PrimitiveTopology::eTriangleList);
    const vk::PipelineViewportStateCreateInfo viewport({}, 1, nullptr, 1);
    vk::PipelineRasterizationStateCreateInfo rasterizer;
    rasterizer.setPolygonMode(vk::PolygonMode::eFill).setLineWidth(1.0f)
        .setCullMode(mesh ? vk::CullModeFlagBits::eNone : vk::CullModeFlagBits::eBack)
        .setFrontFace(vk::FrontFace::eClockwise);
    const vk::PipelineMultisampleStateCreateInfo samples({}, vk::SampleCountFlagBits::e1);
    const vk::PipelineDepthStencilStateCreateInfo depth({}, mesh, mesh, vk::CompareOp::eLess);
    vk::PipelineColorBlendAttachmentState attachment;
    attachment.setColorWriteMask(vk::ColorComponentFlagBits::eR | vk::ColorComponentFlagBits::eG |
        vk::ColorComponentFlagBits::eB | vk::ColorComponentFlagBits::eA);
    const vk::PipelineColorBlendStateCreateInfo blend({}, false, vk::LogicOp::eCopy, attachment);

    graphicsPipeline = nullptr;
    vk::PipelineLayoutCreateInfo layoutInfo;
    const vk::PushConstantRange camera(vk::ShaderStageFlagBits::eVertex, 0, sizeof(MeshCamera));
    if (mesh) layoutInfo.setPushConstantRanges(camera);
    pipelineLayout = vk::raii::PipelineLayout(device, layoutInfo);

    vk::PipelineRenderingCreateInfo rendering;
    rendering.setColorAttachmentFormats(colorFormat).setDepthAttachmentFormat(depthFormat);
    vk::GraphicsPipelineCreateInfo info;
    info.setPNext(&rendering).setStages(stages).setPVertexInputState(&vertexInput).setPInputAssemblyState(&assembly)
        .setPViewportState(&viewport).setPRasterizationState(&rasterizer).setPMultisampleState(&samples)
        .setPColorBlendState(&blend).setPDynamicState(&dynamicInfo).setLayout(*pipelineLayout);
    if (mesh) info.setPDepthStencilState(&depth);
    graphicsPipeline = vk::raii::Pipeline(device, nullptr, info);
}
