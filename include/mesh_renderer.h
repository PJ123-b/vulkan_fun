#pragma once

#include "lib.h"
#include "mesh_geometry.h"

#include <optional>

class MeshRenderer {
public:
    MeshRenderer(const vk::raii::PhysicalDevice& physical, const vk::raii::Device& device,
                 const physics::Scene& scene, bool useCompute, bool verifyCompute);

    void update(std::uint32_t frame, std::span<const physics::Vec3> positions);
    void recordExpansion(const vk::raii::CommandBuffer& commands, std::uint32_t frame) const;
    void draw(const vk::raii::CommandBuffer& commands, vk::PipelineLayout layout, std::uint32_t frame,
              vk::Extent2D extent) const;
    double verify(std::uint32_t frame);

private:
    struct Allocation {
        vk::raii::DeviceMemory memory = nullptr;
        vk::raii::Buffer buffer = nullptr;
        void* mapping = nullptr;
        vk::DeviceSize size;

        Allocation(const vk::raii::Device& device, const vk::PhysicalDeviceMemoryProperties& properties,
                   vk::DeviceSize size, vk::BufferUsageFlags usage, bool visible);
    };

    struct Frame {
        std::optional<Allocation> points;
        Allocation vertices;
    };

    void initCompute(const vk::raii::Device& device);
    void updateDescriptors(const vk::raii::Device& device);

    RenderMesh mesh_;
    bool compute_, verifyCompute_;
    std::uint32_t groups_;
    std::vector<Frame> frames_;
    std::optional<Allocation> faces_;
    std::vector<MeshVertex> cpuVertices_;
    vk::raii::DescriptorSetLayout descriptorLayout_ = nullptr;
    vk::raii::PipelineLayout computeLayout_ = nullptr;
    vk::raii::Pipeline computePipeline_ = nullptr;
    vk::raii::DescriptorPool descriptorPool_ = nullptr;
    std::vector<vk::raii::DescriptorSet> descriptors_;
};
