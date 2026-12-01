#include "collision.h"

#include <algorithm>
#include <limits>
#include <numeric>
#include <optional>

namespace physics {
namespace {

struct FrictionShape {
    double energy, tangentScale, radial;
};

FrictionShape regularizedSlip(double length, double epsilon) {
    // The radial potential has the derivative in Chen et al. (2024), Eq. (15).
    if (length < epsilon) {
        const double t = length / epsilon;
        return {length*t*(1.0-t/3.0), (2.0-t)/epsilon, -t/epsilon};
    }
    return {length - epsilon/3.0, 1.0/length, -1.0/length};
}

Vec3 tangent(Vec3 v, Vec3 n) { return v - n * dot(v, n); }

struct Aabb {
    Vec3 lower, upper;

    void include(Vec3 p) {
        for (Index i = 0; i < 3; ++i) {
            lower[i] = std::min(lower[i], p[i]);
            upper[i] = std::max(upper[i], p[i]);
        }
    }
    void include(Aabb box) { include(box.lower); include(box.upper); }
    Vec3 center() const { return lower*0.5 + upper*0.5; }
    Aabb expanded(double distance) const {
        const Vec3 margin{distance, distance, distance};
        return {lower-margin, upper+margin};
    }
    bool overlaps(const Aabb& other) const {
        for (Index i = 0; i < 3; ++i) {
            if (upper[i] < other.lower[i] || other.upper[i] < lower[i]) return false;
        }
        return true;
    }
};

struct Motion {
    std::span<const Vec3> start, end;
    Vec3 velocity(Index i) const { return end[i] - start[i]; }
    Vec3 point(Index i, double t) const { return start[i] + (end[i] - start[i])*t; }

    template<std::size_t N>
    Aabb bounds(const std::array<Index, N>& vertices) const {
        Aabb box{start[vertices[0]], start[vertices[0]]};
        for (Index i : vertices) {
            box.include(start[i]);
            box.include(end[i]);
        }
        return box;
    }
};

class AabbTree {
public:
    explicit AabbTree(std::vector<Aabb> boxes) : boxes_(std::move(boxes)), ids_(boxes_.size()) {
        std::iota(ids_.begin(), ids_.end(), Index{0});
        if (!ids_.empty()) {
            nodes_.reserve(ids_.size());
            build(0, ids_.size());
        }
    }

    template<class Visit>
    void query(const Aabb& box, const Visit& visit) const {
        if (!nodes_.empty()) queryNode(0, box, visit);
    }

private:
    struct Node {
        Aabb box;
        Index begin, end;
        Index left{}, right{};
    };

    Index build(Index begin, Index end) {
        Aabb box = boxes_[ids_[begin]];
        Aabb centers{box.center(), box.center()};
        for (Index i = begin + 1; i < end; ++i) {
            box.include(boxes_[ids_[i]]);
            centers.include(boxes_[ids_[i]].center());
        }
        const Index slot = nodes_.size();
        nodes_.push_back({box, begin, end});
        if (end - begin > 4) {
            const Vec3 extents = centers.upper - centers.lower;
            Index axis = extents.x > extents.y ? 0 : 1;
            if (extents.z > extents[axis]) axis = 2;
            const Index middle = begin + (end - begin)/2;
            std::nth_element(ids_.begin() + begin, ids_.begin() + middle, ids_.begin() + end,
                [&](Index a, Index b) {
                    const double x = boxes_[a].center()[axis];
                    const double y = boxes_[b].center()[axis];
                    return x == y ? a < b : x < y;
                });
            const Index left = build(begin, middle);
            const Index right = build(middle, end);
            nodes_[slot].left = left;
            nodes_[slot].right = right;
        }
        return slot;
    }

    template<class Visit>
    void queryNode(Index i, const Aabb& box, const Visit& visit) const {
        const Node& node = nodes_[i];
        if (!node.box.overlaps(box)) return;
        if (node.left) {
            queryNode(node.left, box, visit);
            queryNode(node.right, box, visit);
            return;
        }
        for (Index j = node.begin; j < node.end; ++j) {
            const Index id = ids_[j];
            if (boxes_[id].overlaps(box)) visit(id);
        }
    }

    std::vector<Aabb> boxes_;
    std::vector<Index> ids_;
    std::vector<Node> nodes_;
};

struct Witness {
    std::array<double, 4> weights;
    Vec3 separation;
    Vec3 fallbackNormal;
};

double closestSegmentParameter(Vec3 point, Vec3 start, Vec3 end) {
    const Vec3 axis = end - start;
    const double squared = lengthSquared(axis);
    return squared > 0 ? std::clamp(dot(point-start, axis)/squared, 0.0, 1.0) : 0.0;
}

Witness vertexFace(Vec3 p, const std::array<Vec3, 3>& face) {
    const Vec3 a = face[1] - face[0], b = face[2] - face[0], v = p - face[0];
    const Vec3 n = cross(a, b);
    const double squared = lengthSquared(n);
    if (squared > 1e-24 * lengthSquared(a) * lengthSquared(b)) {
        const double u = dot(cross(v, b), n) / squared;
        const double w = dot(cross(a, v), n) / squared;
        if (u >= 0 && w >= 0 && u+w <= 1) {
            return {{1, u+w-1, -u, -w}, v-a*u-b*w, n};
        }
    }
    // Outside the projected face (or on a collapsed face), minimize along the edges.
    Witness nearest{};
    double best = std::numeric_limits<double>::infinity();
    for (Index i = 0; i < 3; ++i) {
        const Index j = (i+1)%3;
        const double t = closestSegmentParameter(p, face[i], face[j]);
        const Vec3 d = (p-face[i]) - (face[j]-face[i])*t;
        if (const double squaredDistance = lengthSquared(d); squaredDistance < best) {
            best = squaredDistance;
            nearest = {{1, 0, 0, 0}, d, n};
            nearest.weights[i+1] = t-1;
            nearest.weights[j+1] = -t;
        }
    }
    return nearest;
}

Witness edgePair(Vec3 a, Vec3 b, Vec3 c, Vec3 d) {
    const Vec3 u = b-a, v = d-c, w = a-c;
    const double uu = lengthSquared(u), vv = lengthSquared(v), uv = dot(u,v);
    const double uw = dot(u,w), vw = dot(v,w);
    double s = 0, t = 0;
    if (uu > 0 && vv > 0) {
        const double denominator = lengthSquared(cross(u,v));
        if (denominator > 1e-14*uu*vv) s = std::clamp((uv*vw - uw*vv)/denominator, 0.0, 1.0);
        t = (uv*s + vw) / vv;
        if (t < 0 || t > 1) {
            t = std::clamp(t, 0.0, 1.0);
            s = std::clamp((uv*t - uw)/uu, 0.0, 1.0);
        }
    } else if (uu > 0) {
        s = std::clamp(-uw/uu, 0.0, 1.0);
    } else if (vv > 0) {
        t = std::clamp(vw/vv, 0.0, 1.0);
    }
    return {{1-s, s, t-1, -t}, w+u*s-v*t, cross(u,v)};
}

// A minimum-distance function is Lipschitz in time with this relative-speed bound.
// Advance without stepping past the first possible approach to the contact thickness.
template<class Sample>
std::optional<Witness> sweptWitness(double thickness, double speed, const Sample& sample) {
    const double tolerance = std::max(1e-10, 1e-5*thickness);
    double t = 0;
    Witness witness{};
    for (int iteration = 0; iteration < 32; ++iteration) {
        witness = sample(t);
        const double distance = length(witness.separation);
        if (distance <= thickness + tolerance) return witness;
        if (speed == 0 || distance - thickness > (1-t)*speed + tolerance) return std::nullopt;
        const double next = std::min(1.0, t + (distance-thickness)/speed);
        if (next <= t || t == 1.0) return std::nullopt;
        t = next;
    }
    // Near-grazing sweeps can converge slowly. Keep the conservative candidate.
    return witness;
}

Vec3 chooseNormal(const Witness& witness, Vec3 relativeVelocity) {
    if (lengthSquared(witness.separation) > 1e-30) return normalized(witness.separation);
    if (lengthSquared(witness.fallbackNormal) > 1e-30) {
        const Vec3 n = normalized(witness.fallbackNormal);
        return dot(n, relativeVelocity) > 0 ? -n : n;
    }
    return lengthSquared(relativeVelocity) > 1e-30 ? -normalized(relativeVelocity) : Vec3{0, 1, 0};
}

void appendContact(std::vector<Contact>& contacts, ContactKey key, std::array<Index, 4> indices,
                   const Witness& witness, const Motion& motion, const ContactSettings& settings, double h) {
    Vec3 relativeVelocity{};
    for (Index i = 0; i < 4; ++i) relativeVelocity += motion.velocity(indices[i])*witness.weights[i];
    Contact contact{key, indices, witness.weights, 4, chooseNormal(witness, relativeVelocity),
        settings.thickness, settings.stiffness, h*settings.frictionVelocity, {}};
    contact.oldRelative = contact.relative(motion.start);
    contacts.push_back(contact);
}

void addVertexFaceContacts(std::vector<Contact>& contacts, const World& world, const Motion& motion,
                           const ContactSettings& settings, double h) {
    const auto faces = world.triangles();
    std::vector<Aabb> boxes;
    boxes.reserve(faces.size());
    for (const auto& face : faces) boxes.push_back(motion.bounds(face));

    const AabbTree tree(std::move(boxes));
    for (Index vertex : world.surfaceVertices()) {
        tree.query(motion.bounds(std::array{vertex}).expanded(settings.thickness), [&](Index i) {
            const auto& face = faces[i];
            for (Index corner : face) {
                if (world.surfaceAdjacent(vertex, corner)) return;
            }
            const Vec3 velocity = motion.velocity(vertex);
            double speed = 0;
            for (Index corner : face) speed = std::max(speed, length(velocity - motion.velocity(corner)));
            const auto witness = sweptWitness(settings.thickness, speed, [&](double t) {
                return vertexFace(motion.point(vertex,t),
                    {motion.point(face[0],t), motion.point(face[1],t), motion.point(face[2],t)});
            });
            if (witness) {
                appendContact(contacts, {ContactKind::vertexTriangle, vertex, i}, {vertex, face[0], face[1], face[2]},
                    *witness, motion, settings, h);
            }
        });
    }
}

void addEdgeContacts(std::vector<Contact>& contacts, const World& world, const Motion& motion,
                     const ContactSettings& settings, double h) {
    const auto edges = world.surfaceEdges();
    std::vector<Aabb> boxes;
    boxes.reserve(edges.size());
    for (const auto& edge : edges) boxes.push_back(motion.bounds(edge));

    const AabbTree tree(std::move(boxes));
    for (Index i = 0; i < edges.size(); ++i) {
        const Edge& edge = edges[i];
        tree.query(motion.bounds(edge).expanded(settings.thickness), [&](Index j) {
            if (j <= i) return;
            const Edge& other = edges[j];
            double speed = 0;
            for (Index a : edge) {
                for (Index b : other) {
                    if (world.surfaceAdjacent(a, b)) return;
                    speed = std::max(speed, length(motion.velocity(a) - motion.velocity(b)));
                }
            }
            const auto witness = sweptWitness(settings.thickness, speed, [&](double t) {
                return edgePair(motion.point(edge[0],t), motion.point(edge[1],t),
                    motion.point(other[0],t), motion.point(other[1],t));
            });
            // Endpoint pairs are handled by vertex-face contacts.
            constexpr double interior = 1e-7;
            if (witness && witness->weights[0] > interior && witness->weights[1] > interior &&
                witness->weights[2] < -interior && witness->weights[3] < -interior) {
                appendContact(contacts, {ContactKind::edgeEdge, i, j}, {edge[0], edge[1], other[0], other[1]},
                    *witness, motion, settings, h);
            }
        });
    }
}

} // namespace

Vec3 Contact::relative(std::span<const Vec3> x) const {
    Vec3 result{};
    for (Index i = 0; i < count; ++i) result += x[indices[i]]*weights[i];
    return result;
}

double Contact::gap(std::span<const Vec3> x) const { return dot(normal, relative(x)) - offset; }

void Contact::lagFriction(std::span<const Vec3> x, double friction) {
    frictionLoad = friction * stiffness * std::max(0.0, -gap(x));
}

double Contact::energy(std::span<const Vec3> x) const {
    const Vec3 r = relative(x);
    const double negativeGap = std::min(0.0, dot(normal, r) - offset);
    double energy = 0.5 * stiffness * negativeGap * negativeGap;
    if (frictionLoad > 0) {
        energy += frictionLoad * regularizedSlip(length(tangent(r-oldRelative, normal)), slipLength).energy;
    }
    return energy;
}

EnergyBlock Contact::block(std::span<const Vec3> x, Index localVertex) const {
    const double w = weights[localVertex];
    const Vec3 r = relative(x);
    const double g = dot(normal, r) - offset;
    const Mat3 normalProjection = outer(normal, normal);
    EnergyBlock result{};
    if (g < 0) {
        result = {0.5*stiffness*g*g, normal*(stiffness*g*w), normalProjection*(stiffness*w*w)};
    }
    if (frictionLoad > 0) {
        const Vec3 t = tangent(r-oldRelative, normal);
        const double s = length(t);
        const auto shape = regularizedSlip(s, slipLength);
        const Mat3 tangentProjection = Mat3::diagonal(1) - normalProjection;
        Mat3 hessian = tangentProjection * shape.tangentScale;
        if (s > 0) hessian += outer(t/s, t/s) * shape.radial;
        result += {frictionLoad*shape.energy, t*(frictionLoad*w*shape.tangentScale), hessian*(frictionLoad*w*w)};
    }
    return result;
}

std::vector<Contact> detectContacts(const World& world, std::span<const Vec3> start,
                                    std::span<const Vec3> end, const ContactSettings& settings, double h) {
    std::vector<Contact> contacts;
    if (settings.stiffness == 0) return contacts;
    const Motion motion{start,end};
    for (Index vertex : world.surfaceVertices()) {
        for (Index i = 0; i < world.planes().size(); ++i) {
            const Plane plane = world.planes()[i];
            contacts.push_back({{ContactKind::plane, vertex, i}, {vertex}, {1}, 1, plane.normal,
                plane.offset + settings.thickness, settings.stiffness, h*settings.frictionVelocity, start[vertex]});
        }
        for (Index i = 0; i < world.spheres().size(); ++i) {
            const Sphere sphere = world.spheres()[i];
            const double radius = sphere.radius + settings.thickness;
            const auto witness = sweptWitness(radius, length(motion.velocity(vertex)), [&](double t) {
                return Witness{{1}, motion.point(vertex,t)-sphere.center, {}};
            });
            if (witness) {
                const Vec3 n = chooseNormal(*witness, motion.velocity(vertex));
                contacts.push_back({{ContactKind::sphere, vertex, i}, {vertex}, {1}, 1, n,
                    dot(n,sphere.center)+radius, settings.stiffness, h*settings.frictionVelocity, start[vertex]});
            }
        }
    }
    if (settings.meshContacts) {
        addVertexFaceContacts(contacts, world, motion, settings, h);
        addEdgeContacts(contacts, world, motion, settings, h);
    }
    return contacts;
}

} // namespace physics
