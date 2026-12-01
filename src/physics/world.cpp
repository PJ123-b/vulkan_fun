#include "physics/world.h"

#include <algorithm>
#include <limits>
#include <map>
#include <set>
#include <stdexcept>
#include <utility>

namespace physics {
namespace {

template<std::size_t N>
std::array<Index, N> sorted(std::array<Index, N> ids) {
    std::ranges::sort(ids);
    return ids;
}

bool sameWinding(const Triangle& a, const Triangle& b) {
    const auto start = std::ranges::find(b, a[0]) - b.begin();
    return a[1] == b[(start + 1) % 3];
}

void requireFinite(Vec3 value) {
    if (!isFinite(value)) throw std::invalid_argument("Vector must have finite components");
}

} // namespace

BodyRange World::addTetBody(std::span<const Vec3> rest, std::span<const Tetrahedron> tets, const Material& material) {
    if (tets.empty()) throw std::invalid_argument("A tetrahedral body needs at least one element");

    struct FaceUse {
        Triangle outward;
        int count;
    };
    std::map<Triangle, FaceUse> faceUses;
    std::vector<double> masses(rest.size());
    std::vector<Element> elements;
    elements.reserve(tets.size());
    for (const auto& tetra : tets) {
        TetElement element(tetra, rest, material);
        for (Index i : tetra) masses[i] += material.density * element.restVolume / 4.0;

        const auto [a, b, c, d] = tetra;
        const bool reversed = dot(rest[b]-rest[a], cross(rest[c]-rest[a], rest[d]-rest[a])) < 0;
        for (Triangle face : std::array{Triangle{b,c,d}, Triangle{a,d,c}, Triangle{a,b,d}, Triangle{a,c,b}}) {
            if (reversed) std::swap(face[1], face[2]);
            auto [it, inserted] = faceUses.try_emplace(sorted(face), FaceUse{face, 1});
            if (!inserted) {
                if (it->second.count == 2 || sameWinding(it->second.outward, face)) {
                    throw std::invalid_argument("Inconsistent or non-manifold tetrahedral face");
                }
                it->second.count = 2;
            }
        }
        elements.emplace_back(std::move(element));
    }
    std::vector<Triangle> boundary;
    for (const auto& [key, entry] : faceUses) {
        if (entry.count == 1) boundary.push_back(entry.outward);
    }
    if (boundary.empty()) throw std::invalid_argument("Tetrahedral mesh has no boundary");
    return appendBody(rest, std::move(elements), boundary, masses);
}

BodyRange World::addCloth(std::span<const Vec3> rest, std::span<const Triangle> triangles,
                         const Material& material, double thickness, double bendingScale) {
    if (triangles.empty() || !std::isfinite(bendingScale) || bendingScale < 0) {
        throw std::invalid_argument("Cloth needs triangles and a nonnegative bending scale");
    }

    struct EdgeUse {
        Index opposite;
        double area;
        bool paired;
    };
    std::map<Edge, EdgeUse> edgeUses;
    std::set<Triangle> faces;
    std::vector<double> masses(rest.size());
    std::vector<Element> elements;
    // Material and thickness are also checked by TriangleElement.
    const double rigidity = bendingScale * material.young * thickness*thickness*thickness /
        (12.0 * (1.0 - material.poisson*material.poisson));

    for (const auto& triangle : triangles) {
        TriangleElement element(triangle, rest, material, thickness);
        if (!faces.insert(sorted(triangle)).second) throw std::invalid_argument("Repeated cloth triangle");
        const double area = element.restArea;
        for (Index i : triangle) masses[i] += material.density * area * thickness / 3.0;
        elements.emplace_back(std::move(element));

        for (std::size_t edge = 0; edge < 3; ++edge) {
            const Edge key = sorted(Edge{triangle[edge], triangle[(edge+1)%3]});
            const Index opposite = triangle[(edge+2)%3];
            auto [it, inserted] = edgeUses.try_emplace(key, EdgeUse{opposite, area, false});
            if (!inserted) {
                if (it->second.paired) throw std::invalid_argument("Non-manifold cloth edge");
                if (rigidity > 0) {
                    elements.emplace_back(HingeElement({key[0], key[1], it->second.opposite, opposite},
                        rest, rigidity, it->second.area + area));
                }
                it->second.paired = true;
            }
        }
    }
    return appendBody(rest, std::move(elements), triangles, masses);
}

BodyRange World::appendBody(std::span<const Vec3> rest, std::vector<Element> elements,
                            std::span<const Triangle> faces, std::span<const double> masses) {
    if (std::ranges::any_of(masses, [](double m) { return !std::isfinite(m) || m <= 0; })) {
        throw std::invalid_argument("Each vertex must have finite positive lumped mass");
    }
    const BodyRange range{positions_.size(), rest.size(), triangles_.size(), faces.size()};
    std::vector<std::vector<Incidence>> incidence(rest.size());
    for (Index e = 0; e < elements.size(); ++e) {
        std::visit([&](auto& element) {
            for (Index slot = 0; slot < element.indices.size(); ++slot) {
                Index& vertex = element.indices[slot];
                incidence[vertex].push_back({elements_.size() + e, slot});
                vertex += range.firstVertex;
            }
        }, elements[e]);
    }

    std::map<Edge, unsigned> edges;
    for (const auto& face : faces) {
        for (std::size_t i = 0; i < 3; ++i) {
            if (++edges[sorted(Edge{face[i], face[(i+1)%3]})] > 2) {
                throw std::invalid_argument("Non-manifold collision surface edge");
            }
        }
    }
    std::vector<std::vector<Index>> neighbors(rest.size());
    for (const auto& [edge, count] : edges) {
        const auto [a, b] = edge;
        neighbors[a].push_back(range.firstVertex + b);
        neighbors[b].push_back(range.firstVertex + a);
    }
    for (auto& list : neighbors) std::ranges::sort(list);

    // Callers can construct a new body from views of the existing world.
    const std::vector<Vec3> newPositions(rest.begin(), rest.end());
    std::vector<Triangle> newFaces(faces.begin(), faces.end());
    for (auto& triangle : newFaces) {
        for (Index& i : triangle) i += range.firstVertex;
    }

    positions_.reserve(positions_.size() + newPositions.size());
    vertices_.reserve(vertices_.size() + rest.size());
    elements_.reserve(elements_.size() + elements.size());
    incidence_.reserve(incidence_.size() + rest.size());
    neighbors_.reserve(neighbors_.size() + rest.size());
    surfaceVertices_.reserve(surfaceVertices_.size() + rest.size());
    triangles_.reserve(triangles_.size() + faces.size());
    edges_.reserve(edges_.size() + edges.size());

    positions_.insert(positions_.end(), newPositions.begin(), newPositions.end());
    for (Index i = 0; i < rest.size(); ++i) {
        vertices_.push_back({masses[i], {}, {}, std::nullopt});
        incidence_.push_back(std::move(incidence[i]));
        if (!neighbors[i].empty()) surfaceVertices_.push_back(range.firstVertex + i);
        neighbors_.push_back(std::move(neighbors[i]));
    }
    for (auto& element : elements) elements_.push_back(std::move(element));
    triangles_.insert(triangles_.end(), newFaces.begin(), newFaces.end());
    for (const auto& [edge, count] : edges) {
        edges_.push_back({range.firstVertex + edge[0], range.firstVertex + edge[1]});
    }
    return range;
}

bool World::surfaceAdjacent(Index a, Index b) const {
    return a == b || std::ranges::binary_search(neighbors_.at(a), b);
}

void World::addPlane(Plane plane) {
    const double norm = length(plane.normal);
    if (!std::isfinite(norm) || norm <= 0 || !std::isfinite(plane.offset / norm)) {
        throw std::invalid_argument("Plane needs a nonzero normal and finite offset");
    }
    planes_.push_back({plane.normal/norm, plane.offset/norm});
}

void World::addSphere(Sphere sphere) {
    requireFinite(sphere.center);
    if (!std::isfinite(sphere.radius) || sphere.radius <= 0) {
        throw std::invalid_argument("Sphere radius must be finite and positive");
    }
    spheres_.push_back(sphere);
}

void World::setPosition(Index i, Vec3 position) {
    requireFinite(position);
    positions_.at(i) = position;
}

void World::setVelocity(Index i, Vec3 velocity) {
    requireFinite(velocity);
    vertices_.at(i).velocity = velocity;
}

void World::setForce(Index i, Vec3 force) {
    requireFinite(force);
    vertices_.at(i).force = force;
}

void World::setPin(Index i, std::optional<Vec3> target) {
    if (target) requireFinite(*target);
    vertices_.at(i).target = target;
}

double World::elasticEnergy() const {
    double energy = 0;
    for (const auto& element : elements_) {
        energy += std::visit([&](const auto& e) { return e.energy(positions_); }, element);
    }
    return energy;
}

double World::minimumJacobian() const {
    double result = std::numeric_limits<double>::infinity();
    for (const auto& element : elements_) {
        if (const auto* tet = std::get_if<TetElement>(&element)) {
            result = std::min(result, determinant(tet->deformation(positions_)));
        }
    }
    return result == std::numeric_limits<double>::infinity() ? 1.0 : result;
}

} // namespace physics
