#pragma once

#include "physics/math.h"

namespace physics {

struct Material {
    double density = 500.0; // kg/m^3
    double young = 17000.0; // Pa
    double poisson = 0.32;
    void validate() const;
    double shearModulus() const;
    double lameLambda() const;
};

class StableNeoHookean {
public:
    explicit StableNeoHookean(const Material& material);
    double energy(Mat3 deformation) const;
    Mat3 stress(Mat3 deformation) const;
    EnergyBlock block(Mat3 deformation, Vec3 shapeGradient) const;

private:
    double mu_;
    double bulkCoefficient_;
};

class PlaneStressStVK {
public:
    explicit PlaneStressStVK(const Material& material);
    double energy(Vec3 column0, Vec3 column1) const;
    EnergyBlock block(Vec3 column0, Vec3 column1, double gradient0, double gradient1) const;

private:
    double mu_;
    double lambda_;
};

} // namespace physics
