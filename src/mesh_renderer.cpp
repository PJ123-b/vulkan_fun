#include "mesh_renderer.h"

#include "pipeline.h"
#include "render_memory.h"

#include <cstring>

MeshRenderer::Allocation::Allocation(const vk::raii::Device& device, const vk::PhysicalDeviceMemoryProperties& properties,
                                     vk::DeviceSize bytes, vk::BufferUsageFlags usage, bool visible)
    : buffer(device, vk::BufferCreateInfo({}, bytes, usage, vk::SharingMode::eExclusive)), size(bytes) {
    const auto requirements = buffer.getMemoryRequirements();
    const auto flags = visible ?
        vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent :
        vk::MemoryPropertyFlags(vk::MemoryPropertyFlagBits::eDeviceLocal);
    const auto type = renderMemoryType(properties, requirements.memoryTypeBits, flags);
    memory = vk::raii::DeviceMemory(device, vk::MemoryAllocateInfo(requirements.size, type));
    buffer.bindMemory(*memory, 0);
    if (visible) mapping = memory.mapMemory(0, size);
}

MeshRenderer::MeshRenderer(const vk::raii::PhysicalDevice& physical, const vk::raii::Device& device,
                           const physics::Scene& scene, bool useCompute, bool verifyCompute)
    : mesh_(makeRenderMesh(scene)), compute_(useCompute), verifyCompute_(verifyCompute) {
    if (verifyCompute_ && !compute_) throw std::runtime_error("GPU verification needs a compute-capable graphics queue");
    if (mesh_.faces.size() > UINT32_MAX/3) throw std::length_error("Render mesh exceeds draw vertex limit");
    groups_ = static_cast<std::uint32_t>((mesh_.faces.size() + 63)/64);
    const auto props = physical.getMemoryProperties();
    const auto limits = physical.getProperties().limits;
    const vk::DeviceSize pointBytes = mesh_.points.size()*sizeof(MeshPoint);
    const vk::DeviceSize faceBytes = mesh_.faces.size()*sizeof(MeshFace);
    const vk::DeviceSize vertexBytes = mesh_.faces.size()*3*sizeof(MeshVertex);
    if (compute_ && (std::max({pointBytes, faceBytes, vertexBytes}) > limits.maxStorageBufferRange ||
                     groups_ > limits.maxComputeWorkGroupCount[0])) {
        if (verifyCompute_) throw std::runtime_error("Render mesh exceeds compute limits");
        compute_ = false;
    }
    if (compute_) {
        faces_.emplace(device, props, faceBytes, vk::BufferUsageFlagBits::eStorageBuffer, true);
        std::memcpy(faces_->mapping, mesh_.faces.data(), faceBytes);
    }
    if (!compute_ || verifyCompute_) cpuVertices_.resize(mesh_.faces.size()*3);

    auto vertexUsage = vk::BufferUsageFlags(vk::BufferUsageFlagBits::eVertexBuffer);
    if (compute_) vertexUsage |= vk::BufferUsageFlagBits::eStorageBuffer;
    frames_.reserve(MAX_FRAMES_IN_FLIGHT);
    for (std::uint32_t i = 0; i < MAX_FRAMES_IN_FLIGHT; ++i) {
        std::optional<Allocation> points;
        if (compute_) {
            points.emplace(device, props, pointBytes, vk::BufferUsageFlagBits::eStorageBuffer, true);
            std::memcpy(points->mapping, mesh_.points.data(), pointBytes);
        }
        frames_.push_back({std::move(points), Allocation(device, props, vertexBytes, vertexUsage, !compute_ || verifyCompute_)});
    }
    if (compute_) {
        initCompute(device);
        updateDescriptors(device);
    }
}

void MeshRenderer::initCompute(const vk::raii::Device& device) {
    constexpr auto computeStage = vk::ShaderStageFlagBits::eCompute;
    const std::array bindings{
        vk::DescriptorSetLayoutBinding(0, vk::DescriptorType::eStorageBuffer, 1, computeStage),
        vk::DescriptorSetLayoutBinding(1, vk::DescriptorType::eStorageBuffer, 1, computeStage),
        vk::DescriptorSetLayoutBinding(2, vk::DescriptorType::eStorageBuffer, 1, computeStage)
    };
    descriptorLayout_ = vk::raii::DescriptorSetLayout(device, vk::DescriptorSetLayoutCreateInfo({}, bindings));
    const vk::PushConstantRange range(computeStage, 0, sizeof(std::uint32_t));
    computeLayout_ = vk::raii::PipelineLayout(device, vk::PipelineLayoutCreateInfo({}, *descriptorLayout_, range));
    const auto shader = pipeline::loadShader(device, "shaders/physics/expand.spv");
    const vk::PipelineShaderStageCreateInfo stage({}, computeStage, *shader, "expandMain");
    computePipeline_ = vk::raii::Pipeline(device, nullptr, vk::ComputePipelineCreateInfo({}, stage, *computeLayout_));
}

void MeshRenderer::updateDescriptors(const vk::raii::Device& device) {
    constexpr auto storage = vk::DescriptorType::eStorageBuffer;
    const vk::DescriptorPoolSize counts(storage, 3*MAX_FRAMES_IN_FLIGHT);
    descriptorPool_ = vk::raii::DescriptorPool(device, vk::DescriptorPoolCreateInfo(
        vk::DescriptorPoolCreateFlagBits::eFreeDescriptorSet, MAX_FRAMES_IN_FLIGHT, counts));
    std::array<vk::DescriptorSetLayout, MAX_FRAMES_IN_FLIGHT> layouts;
    layouts.fill(*descriptorLayout_);
    descriptors_ = device.allocateDescriptorSets(vk::DescriptorSetAllocateInfo(*descriptorPool_, layouts));

    for (std::uint32_t i = 0; i < MAX_FRAMES_IN_FLIGHT; ++i) {
        const auto& frame = frames_[i];
        const std::array buffers{
            vk::DescriptorBufferInfo(*frame.points->buffer, 0, frame.points->size),
            vk::DescriptorBufferInfo(*faces_->buffer, 0, faces_->size),
            vk::DescriptorBufferInfo(*frame.vertices.buffer, 0, frame.vertices.size)
        };
        std::array<vk::WriteDescriptorSet, 3> writes;
        for (std::uint32_t binding = 0; binding < writes.size(); ++binding) {
            writes[binding].setDstSet(*descriptors_[i]).setDstBinding(binding).setDescriptorType(storage)
                .setBufferInfo(buffers[binding]);
        }
        device.updateDescriptorSets(writes, {});
    }
}

void MeshRenderer::update(std::uint32_t frame, std::span<const physics::Vec3> positions) {
    mesh_.update(positions);
    auto& allocation = frames_[frame];
    if (compute_) {
        std::memcpy(allocation.points->mapping, mesh_.points.data(), positions.size()*sizeof(MeshPoint));
    } else {
        mesh_.expand(cpuVertices_);
        std::memcpy(allocation.vertices.mapping, cpuVertices_.data(), allocation.vertices.size);
    }
}

void MeshRenderer::recordExpansion(const vk::raii::CommandBuffer& commands, std::uint32_t frame) const {
    if (!compute_) return;
    commands.bindPipeline(vk::PipelineBindPoint::eCompute, *computePipeline_);
    commands.bindDescriptorSets(vk::PipelineBindPoint::eCompute, *computeLayout_, 0, *descriptors_[frame], {});
    const auto count = static_cast<std::uint32_t>(mesh_.faces.size());
    commands.pushConstants<std::uint32_t>(*computeLayout_, vk::ShaderStageFlagBits::eCompute, 0, count);
    commands.dispatch(groups_, 1, 1);

    vk::BufferMemoryBarrier2 barrier{};
    barrier.setSrcStageMask(vk::PipelineStageFlagBits2::eComputeShader)
        .setSrcAccessMask(vk::AccessFlagBits2::eShaderStorageWrite)
        .setDstStageMask(vk::PipelineStageFlagBits2::eVertexInput)
        .setDstAccessMask(vk::AccessFlagBits2::eVertexAttributeRead)
        .setSrcQueueFamilyIndex(VK_QUEUE_FAMILY_IGNORED).setDstQueueFamilyIndex(VK_QUEUE_FAMILY_IGNORED)
        .setBuffer(*frames_[frame].vertices.buffer).setSize(VK_WHOLE_SIZE);
    if (verifyCompute_) {
        barrier.dstStageMask |= vk::PipelineStageFlagBits2::eHost;
        barrier.dstAccessMask |= vk::AccessFlagBits2::eHostRead;
    }
    commands.pipelineBarrier2(vk::DependencyInfo{}.setBufferMemoryBarriers(barrier));
}

void MeshRenderer::draw(const vk::raii::CommandBuffer& commands, vk::PipelineLayout layout,
                        std::uint32_t frame, vk::Extent2D extent) const {
    const MeshCamera camera = makeMeshCamera(extent.width, extent.height);
    commands.pushConstants<MeshCamera>(layout, vk::ShaderStageFlagBits::eVertex, 0, camera);
    commands.bindVertexBuffers(0, *frames_[frame].vertices.buffer, vk::DeviceSize(0));
    commands.draw(static_cast<std::uint32_t>(mesh_.faces.size()*3), 1, 0, 0);
}

double MeshRenderer::verify(std::uint32_t frame) {
    if (!verifyCompute_) throw std::logic_error("GPU verification was not enabled");
    mesh_.expand(cpuVertices_);
    const auto* bytes = static_cast<const std::byte*>(frames_[frame].vertices.mapping);
    double worst = 0;
    for (std::size_t i = 0; i < cpuVertices_.size(); ++i) {
        MeshVertex actual;
        std::memcpy(&actual, bytes+i*sizeof(MeshVertex), sizeof(actual));
        const MeshVertex& expected = cpuVertices_[i];
        for (std::size_t j = 0; j < 4; ++j) {
            if (!std::isfinite(actual.point.coord[j]) || !std::isfinite(actual.color[j])) {
                throw std::runtime_error("Non-finite Vulkan mesh compute output");
            }
            worst = std::max({worst, std::abs(static_cast<double>(actual.point.coord[j])-expected.point.coord[j]),
                std::abs(static_cast<double>(actual.color[j])-expected.color[j])});
        }
    }
    if (worst > 3e-4) throw std::runtime_error("GPU render mesh differs from CPU reference by " + std::to_string(worst));
    return worst;
}
