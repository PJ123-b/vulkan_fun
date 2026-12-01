#pragma once

#include <array>
#include <cmath>
#include <cstddef>

namespace physics {

template<class Scalar>
struct Vector3 {
    Scalar x{}, y{}, z{};

    constexpr Scalar& operator[](std::size_t i) { return i == 0 ? x : (i == 1 ? y : z); }
    constexpr const Scalar& operator[](std::size_t i) const { return i == 0 ? x : (i == 1 ? y : z); }

    constexpr Vector3& operator+=(Vector3 rhs) { return *this = *this + rhs; }
    constexpr Vector3& operator-=(Vector3 rhs) { return *this = *this - rhs; }
    friend constexpr Vector3 operator+(Vector3 a, Vector3 b) { return {a.x+b.x, a.y+b.y, a.z+b.z}; }
    friend constexpr Vector3 operator-(Vector3 a, Vector3 b) { return {a.x-b.x, a.y-b.y, a.z-b.z}; }
    friend constexpr Vector3 operator-(Vector3 a) { return {-a.x, -a.y, -a.z}; }
    friend constexpr Vector3 operator*(Vector3 a, Scalar s) { return {a.x*s, a.y*s, a.z*s}; }
    friend constexpr Vector3 operator*(Scalar s, Vector3 a) { return a*s; }
};

template<class T>
constexpr T dot(Vector3<T> a, Vector3<T> b) { return a.x*b.x + a.y*b.y + a.z*b.z; }

template<class T>
constexpr Vector3<T> cross(Vector3<T> a, Vector3<T> b) {
    return {a.y*b.z - a.z*b.y, a.z*b.x - a.x*b.z, a.x*b.y - a.y*b.x};
}

using Vec3 = Vector3<double>;
using Index = std::size_t;
using Triangle = std::array<Index, 3>;
using Edge = std::array<Index, 2>;
using Tetrahedron = std::array<Index, 4>;

constexpr Vec3 operator/(Vec3 a, double s) { return a * (1.0 / s); }
constexpr double lengthSquared(Vec3 a) { return dot(a, a); }
inline double length(Vec3 a) { return std::sqrt(lengthSquared(a)); }
inline bool isFinite(Vec3 a) { return std::isfinite(a.x) && std::isfinite(a.y) && std::isfinite(a.z); }
inline Vec3 normalized(Vec3 a) { return a / length(a); }

struct Mat3 {
    // Column-major; H[j][i] is the entry in row i, column j.
    std::array<Vec3, 3> columns{};

    constexpr Vec3& operator[](std::size_t i) { return columns[i]; }
    constexpr const Vec3& operator[](std::size_t i) const { return columns[i]; }
    constexpr Mat3& operator+=(Mat3 rhs) { return *this = *this + rhs; }
    friend constexpr Mat3 operator+(Mat3 a, Mat3 b) { return {{a[0]+b[0], a[1]+b[1], a[2]+b[2]}}; }
    friend constexpr Mat3 operator-(Mat3 a, Mat3 b) { return {{a[0]-b[0], a[1]-b[1], a[2]-b[2]}}; }
    friend constexpr Mat3 operator*(Mat3 a, double s) { return {{a[0]*s, a[1]*s, a[2]*s}}; }
    friend constexpr Vec3 operator*(Mat3 a, Vec3 b) { return a[0]*b.x + a[1]*b.y + a[2]*b.z; }

    static constexpr Mat3 diagonal(double s) { return {{Vec3{s,0,0}, Vec3{0,s,0}, Vec3{0,0,s}}}; }
};

constexpr Mat3 outer(Vec3 a, Vec3 b) { return {{a*b.x, a*b.y, a*b.z}}; }
constexpr Mat3 cofactor(Mat3 f) { return {{cross(f[1], f[2]), cross(f[2], f[0]), cross(f[0], f[1])}}; }
constexpr double determinant(Mat3 f) { return dot(f[0], cross(f[1], f[2])); }
constexpr double frobeniusSquared(Mat3 f) {
    return lengthSquared(f[0]) + lengthSquared(f[1]) + lengthSquared(f[2]);
}

struct EnergyBlock {
    double energy{};
    Vec3 gradient{};
    Mat3 hessian{};

    EnergyBlock& operator+=(const EnergyBlock& rhs) {
        energy += rhs.energy;
        gradient += rhs.gradient;
        hessian += rhs.hessian;
        return *this;
    }
};

} // namespace physics
