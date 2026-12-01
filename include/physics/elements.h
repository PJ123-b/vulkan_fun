#pragma once

#include "physics/material.h"

#include <span>
#include <variant>

namespace physics {

struct TetElement {
    Tetrahedron indices;
    std::array<Vec3, 4> gradients;
    double restVolume;
    StableNeoHookean material;

    TetElement(Tetrahedron vertices, std::span<const Vec3> rest, const Material& parameters);
    Mat3 deformation(std::span<const Vec3> positions) const;
    double energy(std::span<const Vec3> positions) const;
    EnergyBlock block(std::span<const Vec3> positions, std::size_t localVertex) const;
};

struct TriangleElement {
    Triangle indices;
    std::array<std::array<double, 2>, 3> gradients;
    double restArea;
    double thickness;
    PlaneStressStVK material;

    TriangleElement(Triangle vertices, std::span<const Vec3> rest, const Material& parameters, double thickness);
    std::array<Vec3, 2> deformation(std::span<const Vec3> positions) const;
    double energy(std::span<const Vec3> positions) const;
    EnergyBlock block(std::span<const Vec3> positions, std::size_t localVertex) const;
};

struct HingeElement {
    // Endpoints of the shared edge, then the two opposite vertices.
    Tetrahedron indices;
    double weight;
    double restCos, restSin;
    double edgeEpsilon, areaEpsilon;
    bool flatReference;

    HingeElement(Tetrahedron vertices, std::span<const Vec3> rest, double bendingRigidity, double adjacentArea);
    double energy(std::span<const Vec3> positions) const;
    EnergyBlock block(std::span<const Vec3> positions, std::size_t localVertex) const;
};

using Element = std::variant<TetElement, TriangleElement, HingeElement>;

} // namespace physics
