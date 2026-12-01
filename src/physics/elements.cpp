#include "physics/elements.h"

#include <algorithm>
#include <stdexcept>

namespace physics {
namespace {

template<std::size_t N>
void validateVertices(const std::array<Index, N>& vertices, std::span<const Vec3> rest) {
    auto sorted = vertices;
    std::ranges::sort(sorted);
    if (sorted.back() >= rest.size() || std::ranges::adjacent_find(sorted) != sorted.end()) {
        throw std::invalid_argument("Element indices must be in range and distinct");
    }
    for (Index vertex : vertices) {
        if (!isFinite(rest[vertex])) throw std::invalid_argument("Non-finite reference vertex");
    }
}

EnergyBlock scale(EnergyBlock block, double measure) {
    return {block.energy*measure, block.gradient*measure, block.hessian*measure};
}

// A scalar carrying its first and second derivatives with respect to one vertex.
struct Jet {
    double value{};
    Vec3 gradient{};
    Mat3 hessian{};

    Jet() = default;
    Jet(double v) : value(v) {}
    Jet(double v, Vec3 g, Mat3 h) : value(v), gradient(g), hessian(h) {}

    friend Jet operator+(const Jet& a, const Jet& b) {
        return {a.value+b.value, a.gradient+b.gradient, a.hessian+b.hessian};
    }
    friend Jet operator-(const Jet& a, const Jet& b) {
        return {a.value-b.value, a.gradient-b.gradient, a.hessian-b.hessian};
    }
    friend Jet operator*(const Jet& a, const Jet& b) {
        return {a.value*b.value, a.gradient*b.value + b.gradient*a.value,
            a.hessian*b.value + b.hessian*a.value + outer(a.gradient, b.gradient) + outer(b.gradient, a.gradient)};
    }
};

double inverseSqrt(double x) { return 1.0 / std::sqrt(x); }

Jet inverseSqrt(const Jet& x) {
    const double y = inverseSqrt(x.value);
    const double derivative = -0.5 * y / x.value;
    const double second = -1.5 * derivative / x.value;
    return {y, x.gradient*derivative, x.hessian*derivative + outer(x.gradient, x.gradient)*second};
}

template<class T>
Vector3<T> regularizedUnit(Vector3<T> v, double epsilon) {
    return v * inverseSqrt(dot(v, v) + T(epsilon*epsilon));
}

template<class T>
std::array<T, 2> hingeAngle(const std::array<Vector3<T>, 4>& p, double edgeEpsilon, double areaEpsilon) {
    const auto edge = p[1] - p[0];
    const auto n0 = regularizedUnit(cross(edge, p[2] - p[0]), areaEpsilon);
    const auto n1 = regularizedUnit(cross(p[3] - p[0], edge), areaEpsilon);
    return {dot(n0, n1), dot(regularizedUnit(edge, edgeEpsilon), cross(n0, n1))};
}

template<class T>
T hingeEnergy(const HingeElement& hinge, const std::array<Vector3<T>, 4>& points) {
    const auto angle = hingeAngle(points, hinge.edgeEpsilon, hinge.areaEpsilon);
    const T dc = angle[0] - T(hinge.restCos);
    const T ds = angle[1] - T(hinge.restSin);
    return (dc*dc + ds*ds) * T(0.5 * hinge.weight);
}

std::array<Vec3, 2> rawNormals(const std::array<Vec3, 4>& p) {
    const Vec3 edge = p[1]-p[0];
    return {cross(edge, p[2]-p[0]), cross(p[3]-p[0], edge)};
}

struct NormalVariation {
    Vec3 unit;
    double invLength;
    Mat3 rawDerivative;
    Mat3 derivative;

    // Hessian of q · n with q held fixed. The raw area normal is affine
    // with respect to the position of a single vertex.
    Mat3 contractedHessian(Vec3 q) const {
        const double projection = dot(q, unit);
        const Mat3 hessian = (outer(unit, unit)*(3.0*projection) -
            outer(q, unit) - outer(unit, q) - Mat3::diagonal(projection)) * (invLength*invLength);
        Mat3 result;
        for (Index i = 0; i < 3; ++i) {
            const Vec3 column = hessian*rawDerivative[i];
            for (Index j = 0; j <= i; ++j) result[i][j] = result[j][i] = dot(rawDerivative[j],column);
        }
        return result;
    }
};

NormalVariation varyNormal(Vec3 raw, Vec3 axis, double epsilon) {
    const double invLength = inverseSqrt(lengthSquared(raw)+epsilon*epsilon);
    const Vec3 n = raw*invLength;
    const Mat3 dRaw{{Vec3{0,axis.z,-axis.y}, Vec3{-axis.z,0,axis.x}, Vec3{axis.y,-axis.x,0}}};
    const Mat3 projection = (Mat3::diagonal(1)-outer(n,n))*invLength;
    return {n, invLength, dRaw, {{projection*dRaw[0],projection*dRaw[1],projection*dRaw[2]}}};
}

EnergyBlock flatHingeBlock(const HingeElement& hinge, const std::array<Vec3,4>& p, Index slot) {
    // For a flat reference the squared chord between the two unit normals
    // is the periodic dihedral energy. Differentiate directly on this path.
    const std::array axes0{p[2]-p[1], p[0]-p[2], p[1]-p[0], Vec3{}};
    const std::array axes1{p[1]-p[3], p[3]-p[0], Vec3{}, p[0]-p[1]};
    const auto normals = rawNormals(p);
    const auto a = varyNormal(normals[0],axes0[slot],hinge.areaEpsilon);
    const auto b = varyNormal(normals[1],axes1[slot],hinge.areaEpsilon);
    const Vec3 delta = a.unit-b.unit;
    const Mat3 jacobian = a.derivative-b.derivative;
    Mat3 hessian = a.contractedHessian(delta)-b.contractedHessian(delta);
    for (Index i = 0; i < 3; ++i) {
        for (Index j = 0; j < 3; ++j) hessian[i][j] += dot(jacobian[i],jacobian[j]);
    }
    const Vec3 gradient{dot(jacobian[0],delta),dot(jacobian[1],delta),dot(jacobian[2],delta)};
    return scale({0.5*lengthSquared(delta),gradient,hessian},hinge.weight);
}

} // namespace

TetElement::TetElement(Tetrahedron vertices, std::span<const Vec3> rest, const Material& parameters)
    : indices(vertices), material(parameters) {
    validateVertices(indices, rest);
    const Vec3 origin = rest[indices[0]];
    const Mat3 dm{{rest[indices[1]]-origin, rest[indices[2]]-origin, rest[indices[3]]-origin}};
    const Mat3 cof = cofactor(dm);
    const double det = dot(dm[0], cof[0]);
    const double scaleLength = std::max({length(dm[0]), length(dm[1]), length(dm[2])});
    if (!std::isfinite(det) || scaleLength == 0 || std::abs(det) <= 1e-10*scaleLength*scaleLength*scaleLength) {
        throw std::invalid_argument("Degenerate reference tetrahedron");
    }
    gradients[1] = cof[0] / det;
    gradients[2] = cof[1] / det;
    gradients[3] = cof[2] / det;
    gradients[0] = -(gradients[1] + gradients[2] + gradients[3]);
    restVolume = std::abs(det) / 6.0;
}

Mat3 TetElement::deformation(std::span<const Vec3> x) const {
    const Vec3 origin = x[indices[0]];
    return outer(x[indices[1]]-origin, gradients[1]) + outer(x[indices[2]]-origin, gradients[2]) +
        outer(x[indices[3]]-origin, gradients[3]);
}

double TetElement::energy(std::span<const Vec3> positions) const {
    return restVolume * material.energy(deformation(positions));
}

EnergyBlock TetElement::block(std::span<const Vec3> positions, std::size_t localVertex) const {
    return scale(material.block(deformation(positions), gradients[localVertex]), restVolume);
}

TriangleElement::TriangleElement(Triangle vertices, std::span<const Vec3> rest, const Material& parameters, double t)
    : indices(vertices), thickness(t), material(parameters) {
    validateVertices(indices, rest);
    const Vec3 u = rest[indices[1]] - rest[indices[0]];
    const Vec3 v = rest[indices[2]] - rest[indices[0]];
    const double base = length(u);
    const double twiceArea = length(cross(u, v));
    const double scaleSquared = std::max(lengthSquared(u), lengthSquared(v));
    if (!std::isfinite(twiceArea) || scaleSquared == 0 || twiceArea <= 1e-10*scaleSquared ||
        !std::isfinite(thickness) || thickness <= 0) {
        throw std::invalid_argument("Invalid reference triangle or cloth thickness");
    }
    // Dm = [base parallel; 0 height] in an orthonormal reference chart.
    const double parallel = dot(u, v) / base;
    const double height = twiceArea / base;
    gradients[1] = {1.0/base, -parallel/twiceArea};
    gradients[2] = {0.0, 1.0/height};
    gradients[0] = {-gradients[1][0], -gradients[1][1]-gradients[2][1]};
    restArea = 0.5 * twiceArea;
}

std::array<Vec3, 2> TriangleElement::deformation(std::span<const Vec3> x) const {
    const Vec3 u = x[indices[1]] - x[indices[0]];
    const Vec3 v = x[indices[2]] - x[indices[0]];
    return {u*gradients[1][0]+v*gradients[2][0], u*gradients[1][1]+v*gradients[2][1]};
}

double TriangleElement::energy(std::span<const Vec3> positions) const {
    const auto f = deformation(positions);
    return restArea * thickness * material.energy(f[0], f[1]);
}

EnergyBlock TriangleElement::block(std::span<const Vec3> positions, std::size_t localVertex) const {
    const auto f = deformation(positions);
    const auto g = gradients[localVertex];
    return scale(material.block(f[0], f[1], g[0], g[1]), restArea * thickness);
}

HingeElement::HingeElement(Tetrahedron vertices, std::span<const Vec3> rest, double bendingRigidity, double adjacentArea)
    : indices(vertices) {
    validateVertices(indices, rest);
    const std::array points{rest[indices[0]], rest[indices[1]], rest[indices[2]], rest[indices[3]]};
    const double edgeSquared = lengthSquared(points[1] - points[0]);
    if (!(edgeSquared > 0) || !std::isfinite(edgeSquared) || !(adjacentArea > 0) ||
        !std::isfinite(adjacentArea) || !(bendingRigidity >= 0) || !std::isfinite(bendingRigidity)) {
        throw std::invalid_argument("Invalid bending hinge");
    }
    // Two adjacent triangles contribute a dual area (A0 + A1)/3.
    weight = 3.0 * bendingRigidity * (edgeSquared / adjacentArea);
    if (!std::isfinite(weight)) throw std::invalid_argument("Non-finite hinge stiffness");
    edgeEpsilon = 1e-8 * std::sqrt(edgeSquared);
    areaEpsilon = 1e-8 * adjacentArea;
    const auto angle = hingeAngle(points, edgeEpsilon, areaEpsilon);
    restCos = angle[0];
    restSin = angle[1];
    flatReference = restCos > 1.0-1e-12 && std::abs(restSin) < 1e-12;
}

double HingeElement::energy(std::span<const Vec3> x) const {
    const std::array points{x[indices[0]], x[indices[1]], x[indices[2]], x[indices[3]]};
    if (flatReference) {
        const auto n = rawNormals(points);
        return 0.5*weight*lengthSquared(regularizedUnit(n[0],areaEpsilon)-regularizedUnit(n[1],areaEpsilon));
    }
    return hingeEnergy(*this, points);
}

EnergyBlock HingeElement::block(std::span<const Vec3> x, std::size_t localVertex) const {
    const std::array positions{x[indices[0]], x[indices[1]], x[indices[2]], x[indices[3]]};
    if (flatReference) return flatHingeBlock(*this, positions, localVertex);
    std::array<Vector3<Jet>, 4> points;
    for (std::size_t i = 0; i < points.size(); ++i) {
        const Vec3 p = positions[i];
        points[i] = {p.x, p.y, p.z};
    }
    points[localVertex].x.gradient.x = 1;
    points[localVertex].y.gradient.y = 1;
    points[localVertex].z.gradient.z = 1;
    const Jet result = hingeEnergy(*this, points);
    return {result.value, result.gradient, result.hessian};
}

} // namespace physics
