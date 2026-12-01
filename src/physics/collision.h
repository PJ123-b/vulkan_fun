#pragma once

#include "physics/world.h"

#include <compare>

namespace physics {

enum class ContactKind { plane, sphere, vertexTriangle, edgeEdge };

struct ContactKey {
    ContactKind kind;
    Index first, second;
    auto operator<=>(const ContactKey&) const = default;
};

struct Contact {
    ContactKey key;
    std::array<Index, 4> indices;
    std::array<double, 4> weights;
    Index count;
    Vec3 normal;
    double offset;
    double stiffness;
    double slipLength;
    Vec3 oldRelative;
    double frictionLoad{};

    Vec3 relative(std::span<const Vec3> x) const;
    double gap(std::span<const Vec3> x) const;
    void lagFriction(std::span<const Vec3> x, double friction);
    double energy(std::span<const Vec3> x) const;
    EnergyBlock block(std::span<const Vec3> x, Index localVertex) const;
};

std::vector<Contact> detectContacts(const World& world, std::span<const Vec3> start,
                                    std::span<const Vec3> end, const ContactSettings& settings, double h);

} // namespace physics
