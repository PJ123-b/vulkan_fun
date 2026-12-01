#pragma once

#include "physics/scenes.h"

#include <cstdint>

struct alignas(16) MeshPoint {
    std::array<float, 4> coord;
};

struct alignas(16) MeshFace {
    std::array<std::uint32_t, 4> indices;
    std::array<float, 4> color;
};

struct alignas(16) MeshVertex {
    MeshPoint point;
    std::array<float, 4> color;
};

struct alignas(16) MeshCamera {
    std::array<float, 4> right, up, depth;
};

static_assert(sizeof(MeshPoint) == 16);
static_assert(sizeof(MeshFace) == 32 && offsetof(MeshFace, color) == 16);
static_assert(sizeof(MeshVertex) == 32 && offsetof(MeshVertex, color) == 16);
static_assert(sizeof(MeshCamera) == 48);

struct RenderMesh {
    std::vector<MeshPoint> points;
    std::vector<MeshFace> faces;
    std::size_t dynamicPoints{};

    void update(std::span<const physics::Vec3> positions);
    void expand(std::span<MeshVertex> output) const;
};

RenderMesh makeRenderMesh(const physics::Scene& scene);
MeshCamera makeMeshCamera(std::uint32_t width, std::uint32_t height);
