#include "physics/material.h"

#include <stdexcept>

namespace physics {

void Material::validate() const {
    if (!std::isfinite(density) || density <= 0 || !std::isfinite(young) || young <= 0 ||
        !std::isfinite(poisson) || poisson < 0 || poisson >= 0.5 ||
        !std::isfinite(shearModulus() + lameLambda())) {
        throw std::invalid_argument("Material requires density > 0, Young's modulus > 0, and 0 <= Poisson ratio < 0.5");
    }
}

double Material::shearModulus() const { return young / (2.0 * (1.0 + poisson)); }

double Material::lameLambda() const {
    return young * poisson / ((1.0 + poisson) * (1.0 - 2.0 * poisson));
}

StableNeoHookean::StableNeoHookean(const Material& material)
    : mu_(material.shearModulus()), bulkCoefficient_(material.lameLambda() + mu_) {
    material.validate();
}

double StableNeoHookean::energy(Mat3 f) const {
    const double changeJ = determinant(f) - 1.0;
    return 0.5 * mu_ * (frobeniusSquared(f) - 3.0) +
        (0.5 * bulkCoefficient_ * changeJ - mu_) * changeJ;
}

Mat3 StableNeoHookean::stress(Mat3 f) const {
    return f * mu_ + cofactor(f) * (bulkCoefficient_ * (determinant(f) - 1.0) - mu_);
}

EnergyBlock StableNeoHookean::block(Mat3 f, Vec3 g) const {
    const Mat3 cof = cofactor(f);
    const double changeJ = dot(f[0], cof[0]) - 1.0;
    const Vec3 dJ = cof * g;

    // A single vertex perturbs F by dx ⊗ g. J is affine under this rank-one change.
    return {
        0.5 * mu_ * (frobeniusSquared(f) - 3.0) +
            (0.5 * bulkCoefficient_ * changeJ - mu_) * changeJ,
        (f * g) * mu_ + dJ * (bulkCoefficient_ * changeJ - mu_),
        Mat3::diagonal(mu_ * lengthSquared(g)) + outer(dJ, dJ) * bulkCoefficient_
    };
}

namespace {

struct MembraneStrain {
    double e00, e11, e01;
    double trace() const { return e00 + e11; }
    double squaredNorm() const { return e00*e00 + e11*e11 + 2.0*e01*e01; }
};

MembraneStrain strain(Vec3 a, Vec3 b) {
    return {0.5 * (lengthSquared(a) - 1.0), 0.5 * (lengthSquared(b) - 1.0), 0.5 * dot(a, b)};
}

} // namespace

PlaneStressStVK::PlaneStressStVK(const Material& material)
    : mu_(material.shearModulus()), lambda_(material.young * material.poisson / (1.0 - material.poisson*material.poisson)) {
    material.validate();
}

double PlaneStressStVK::energy(Vec3 a, Vec3 b) const {
    const auto e = strain(a, b);
    return mu_ * e.squaredNorm() + 0.5 * lambda_ * e.trace() * e.trace();
}

EnergyBlock PlaneStressStVK::block(Vec3 a, Vec3 b, double u, double v) const {
    const auto e = strain(a, b);
    const double trace = e.trace();
    const double s00 = 2.0*mu_*e.e00 + lambda_*trace;
    const double s11 = 2.0*mu_*e.e11 + lambda_*trace;
    const double s01 = 2.0*mu_*e.e01;
    const Vec3 d00 = a*u;
    const Vec3 d11 = b*v;
    const Vec3 d01 = (a*v + b*u)*0.5;
    const Vec3 dTrace = d00 + d11;
    const double diagonal = s00*u*u + s11*v*v + 2.0*s01*u*v;
    return {
        mu_*e.squaredNorm() + 0.5*lambda_*trace*trace,
        d00*s00 + d11*s11 + d01*(2.0*s01),
        (outer(d00, d00) + outer(d11, d11) + outer(d01, d01)*2.0)*(2.0*mu_) +
            outer(dTrace, dTrace)*lambda_ + Mat3::diagonal(diagonal)
    };
}

} // namespace physics
