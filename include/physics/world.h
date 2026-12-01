#pragma once

#include "physics/elements.h"

#include <optional>
#include <vector>

namespace physics {

struct BodyRange {
    Index firstVertex, vertexCount, firstTriangle, triangleCount;
};

struct Plane {
    Vec3 normal{0, 1, 0};
    double offset{}; // The solid half-space satisfies dot(normal, x) < offset.
};

struct Sphere {
    Vec3 center;
    double radius;
};

struct ContactSettings {
    double thickness = 0.035; // m
    double stiffness = 100000.0; // N/m per contact
    double friction = 0.45;
    double frictionVelocity = 0.025; // m/s, span of the regularized static-friction regime
    bool meshContacts = true;
};

struct SolverSettings {
    Vec3 gravity{0, -9.81, 0};
    double damping = 0.65; // mass-proportional, 1/s
    unsigned iterations = 12;
    double forceTolerance = 0; // N; 0 selects the full iteration budget
    ContactSettings contact;
};

struct StepStats {
    unsigned sweeps{};
    std::size_t candidateContacts{}, activeContacts{}, activeMeshContacts{}, activeSphereContacts{};
    std::size_t regularizedBlocks{}, backtrackedBlocks{}, stalledBlocks{};
    double maxResidual{}; // infinity norm across free-vertex force lengths, N
    double initialObjective{}, finalObjective{}; // compared with identical final lagged contacts, J
};

class World {
public:
    BodyRange addTetBody(std::span<const Vec3> rest, std::span<const Tetrahedron> tets, const Material& material);
    BodyRange addCloth(std::span<const Vec3> rest, std::span<const Triangle> triangles,
                       const Material& material, double thickness, double bendingScale = 1.0);

    void addPlane(Plane plane);
    void addSphere(Sphere sphere);
    void setPosition(Index i, Vec3 position);
    void setVelocity(Index i, Vec3 velocity);
    void setForce(Index i, Vec3 force);
    void setPin(Index i, std::optional<Vec3> target);

    StepStats step(double timestep, const SolverSettings& settings = {});

    std::span<const Vec3> positions() const { return positions_; }
    std::span<const Triangle> triangles() const { return triangles_; }
    std::span<const Edge> surfaceEdges() const { return edges_; }
    std::span<const Index> surfaceVertices() const { return surfaceVertices_; }
    std::span<const Plane> planes() const { return planes_; }
    std::span<const Sphere> spheres() const { return spheres_; }
    std::span<const Element> elements() const { return elements_; }
    bool surfaceAdjacent(Index a, Index b) const;
    bool pinned(Index i) const { return vertices_.at(i).target.has_value(); }
    double mass(Index i) const { return vertices_.at(i).mass; }
    Vec3 velocity(Index i) const { return vertices_.at(i).velocity; }
    double elasticEnergy() const;
    double minimumJacobian() const;

private:
    struct Vertex {
        double mass;
        Vec3 velocity, force;
        std::optional<Vec3> target;
    };
    struct Incidence {
        Index element, localVertex;
    };

    BodyRange appendBody(std::span<const Vec3> rest, std::vector<Element> elements,
                         std::span<const Triangle> faces, std::span<const double> masses);

    std::vector<Vec3> positions_;
    std::vector<Vertex> vertices_;
    std::vector<Element> elements_;
    std::vector<std::vector<Incidence>> incidence_;
    std::vector<Triangle> triangles_;
    std::vector<Edge> edges_;
    std::vector<Index> surfaceVertices_;
    std::vector<std::vector<Index>> neighbors_;
    std::vector<Plane> planes_;
    std::vector<Sphere> spheres_;
};

} // namespace physics
