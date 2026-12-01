#include "physics/world.h"

#include "collision.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <set>
#include <stdexcept>

namespace physics {
namespace {

void validateStep(double h, const SolverSettings& settings) {
    const auto nonnegative = [](double value) { return std::isfinite(value) && value >= 0; };
    const ContactSettings& contact = settings.contact;
    if (!std::isfinite(h) || h <= 0 || !std::isfinite(1.0/(h*h)) || 1.0/(h*h) == 0 ||
        !isFinite(settings.gravity) || !nonnegative(settings.damping) || settings.iterations == 0 ||
        !nonnegative(settings.forceTolerance) || !nonnegative(contact.thickness) ||
        !nonnegative(contact.stiffness) || !nonnegative(contact.friction) ||
        !std::isfinite(h*contact.frictionVelocity) || h*contact.frictionVelocity <= 0) {
        throw std::invalid_argument("Invalid VBD step, damping, iteration count, or contact parameters");
    }
}

struct Inertia {
    Vec3 oldPosition, predicted;
    double stiffness, drag;

    double energy(Vec3 x) const {
        return 0.5*stiffness*lengthSquared(x - predicted) + 0.5*drag*lengthSquared(x - oldPosition);
    }
    EnergyBlock block(Vec3 x) const {
        return {energy(x), (x-predicted)*stiffness + (x-oldPosition)*drag, Mat3::diagonal(stiffness+drag)};
    }
};

std::optional<Vec3> choleskySolve(Mat3 a, Vec3 b, double minimumPivot) {
    if (a[0].x <= minimumPivot) return std::nullopt;
    const double l00 = std::sqrt(a[0].x);
    const double l10 = a[0].y/l00, l20 = a[0].z/l00;
    const double pivot1 = a[1].y - l10*l10;
    if (pivot1 <= minimumPivot) return std::nullopt;
    const double l11 = std::sqrt(pivot1);
    const double l21 = (a[1].z - l20*l10)/l11;
    const double pivot2 = a[2].z - l20*l20 - l21*l21;
    if (pivot2 <= minimumPivot) return std::nullopt;
    const double l22 = std::sqrt(pivot2);

    const double y0 = b.x/l00;
    const double y1 = (b.y - l10*y0)/l11;
    const double y2 = (b.z - l20*y0 - l21*y1)/l22;
    const double x2 = y2/l22;
    const double x1 = (y1 - l21*x2)/l11;
    const Vec3 result{(y0 - l10*x1 - l20*x2)/l00, x1, x2};
    if (!isFinite(result) || dot(result,b) <= 0) return std::nullopt;
    return result;
}

Vec3 descentDirection(const EnergyBlock& block, StepStats& stats) {
    double scale = 0.0;
    double lowerBound = std::numeric_limits<double>::infinity();
    for (Index i = 0; i < 3; ++i) {
        const Vec3 column = block.hessian[i];
        if (!isFinite(column)) throw std::runtime_error("Non-finite VBD Hessian");
        const double radius = std::abs(column[(i+1)%3]) + std::abs(column[(i+2)%3]);
        lowerBound = std::min(lowerBound, column[i] - radius);
        scale = std::max(scale, std::abs(column[i]) + radius);
    }
    if (!std::isfinite(scale) || scale <= 0) throw std::runtime_error("Invalid VBD Hessian scale");
    const Vec3 rhs = -block.gradient;
    if (auto direction = choleskySolve(block.hessian, rhs, 1e-12*scale)) return *direction;

    // Membrane/hinge Hessians can be indefinite away from equilibrium.
    ++stats.regularizedBlocks;
    const double shift = std::max(0.0, -lowerBound) + 1e-5*scale;
    if (auto direction = choleskySolve(block.hessian + Mat3::diagonal(shift), rhs, 1e-12*scale)) return *direction;
    return rhs / scale;
}

struct ContactIncidence {
    Index contact, slot;
};

class StepContacts {
public:
    explicit StepContacts(Index vertices) : adjacent(vertices) {}

    void add(std::vector<Contact> additions) {
        for (const auto& contact : additions) {
            if (!keys_.insert(contact.key).second) continue;
            for (Index i = 0; i < contact.count; ++i) {
                if (contact.weights[i] != 0) adjacent[contact.indices[i]].push_back({terms.size(), i});
            }
            terms.push_back(contact);
        }
    }

    std::vector<Contact> terms;
    std::vector<std::vector<ContactIncidence>> adjacent;

private:
    std::set<ContactKey> keys_;
};

} // namespace

StepStats World::step(double h, const SolverSettings& settings) {
    validateStep(h, settings);
    const auto& previous = positions_;
    std::vector<Vec3> predicted(previous.size()), x(previous.size());
    std::vector<Inertia> inertia(previous.size());
    for (Index i = 0; i < previous.size(); ++i) {
        const auto& vertex = vertices_[i];
        if (vertex.target) {
            predicted[i] = x[i] = *vertex.target;
            inertia[i] = {previous[i], *vertex.target, 0, 0};
            continue;
        }
        const Vec3 acceleration = settings.gravity + vertex.force / vertex.mass;
        const Vec3 offset = (vertex.velocity + acceleration*h)*h;
        predicted[i] = previous[i] + offset;
        x[i] = previous[i] + offset/(1.0 + settings.damping*h);
        inertia[i] = {previous[i], predicted[i], vertex.mass/(h*h), vertex.mass*settings.damping/h};
        if (!isFinite(predicted[i]) || !isFinite(x[i]) || !std::isfinite(inertia[i].stiffness + inertia[i].drag)) {
            throw std::runtime_error("Non-finite inertial prediction");
        }
    }

    StepContacts contacts(previous.size());
    contacts.add(detectContacts(*this, previous, x, settings.contact, h));
    // Use the motion predictor on free vertices and the old position for predicted impacts.
    const std::vector<Vec3> freePrediction = x;
    for (const auto& contact : contacts.terms) {
        if (contact.gap(freePrediction) < 0) {
            for (Index j = 0; j < contact.count; ++j) {
                const Index i = contact.indices[j];
                if (contact.weights[j] != 0 && !vertices_[i].target) x[i] = previous[i];
            }
        }
    }
    const std::vector<Vec3> initial = x;

    const auto elementEnergy = [](const Element& element, std::span<const Vec3> points) {
        return std::visit([&](const auto& term) { return term.energy(points); }, element);
    };
    const auto localEnergy = [&](Index i) {
        double result = inertia[i].energy(x[i]);
        for (const auto& entry : incidence_[i]) result += elementEnergy(elements_[entry.element], x);
        for (const auto& entry : contacts.adjacent[i]) result += contacts.terms[entry.contact].energy(x);
        return result;
    };
    const auto localBlock = [&](Index i) {
        EnergyBlock result = inertia[i].block(x[i]);
        for (const auto& entry : incidence_[i]) {
            result += std::visit([&](const auto& e) { return e.block(x, entry.localVertex); }, elements_[entry.element]);
        }
        for (const auto& entry : contacts.adjacent[i]) result += contacts.terms[entry.contact].block(x, entry.slot);
        if (!std::isfinite(result.energy) || !isFinite(result.gradient)) {
            throw std::runtime_error("Non-finite local VBD objective");
        }
        return result;
    };
    const auto residual = [&] {
        double result = 0;
        for (Index i = 0; i < x.size(); ++i) {
            if (!vertices_[i].target) result = std::max(result, length(localBlock(i).gradient));
        }
        return result;
    };
    const auto objective = [&](std::span<const Vec3> points) {
        double result = 0;
        for (Index i = 0; i < points.size(); ++i) result += inertia[i].energy(points[i]);
        for (const auto& element : elements_) result += elementEnergy(element, points);
        for (const auto& contact : contacts.terms) result += contact.energy(points);
        return result;
    };

    StepStats stats{};
    const unsigned refresh = settings.iterations / 2;
    for (unsigned sweep = 0; sweep < settings.iterations; ++sweep) {
        if (sweep > 0 && sweep == refresh) contacts.add(detectContacts(*this, previous, x, settings.contact, h));
        for (auto& contact : contacts.terms) contact.lagFriction(x, settings.contact.friction);

        for (Index i = 0; i < x.size(); ++i) {
            if (vertices_[i].target) continue;
            const EnergyBlock block = localBlock(i);
            if (lengthSquared(block.gradient) == 0) continue;
            const Vec3 direction = descentDirection(block, stats);
            const double slope = dot(block.gradient, direction);
            if (!std::isfinite(slope)) throw std::runtime_error("Non-finite VBD step direction");
            // Avoid backtracking when the predicted decrease is below energy resolution.
            const double rounding = 8*std::numeric_limits<double>::epsilon() * std::max(1e-6,std::abs(block.energy));
            if (-slope <= rounding) continue;
            const Vec3 old = x[i];
            bool accepted = false;
            double alpha = 1.0;
            for (int trial = 0; trial < 20; ++trial) {
                x[i] = old + direction*alpha;
                if (isFinite(x[i]) && localEnergy(i) <= block.energy + 1e-4*alpha*slope) {
                    stats.backtrackedBlocks += trial > 0;
                    accepted = true;
                    break;
                }
                alpha *= 0.5;
            }
            if (!accepted) {
                x[i] = old;
                ++stats.stalledBlocks;
            }
        }
        ++stats.sweeps;
        if (settings.forceTolerance > 0 && sweep >= refresh && residual() <= settings.forceTolerance) break;
    }

    stats.maxResidual = residual();
    stats.initialObjective = objective(initial);
    stats.finalObjective = objective(x);
    stats.candidateContacts = contacts.terms.size();
    for (const auto& contact : contacts.terms) {
        if (contact.gap(x) >= 0) continue;
        ++stats.activeContacts;
        stats.activeMeshContacts += contact.key.kind == ContactKind::vertexTriangle || contact.key.kind == ContactKind::edgeEdge;
        stats.activeSphereContacts += contact.key.kind == ContactKind::sphere;
    }
    if (!std::isfinite(stats.maxResidual) || !std::isfinite(stats.initialObjective) || !std::isfinite(stats.finalObjective)) {
        throw std::runtime_error("Non-finite residual or energy after VBD step");
    }
    for (Index i = 0; i < x.size(); ++i) {
        if (!isFinite((x[i]-previous[i])/h)) throw std::runtime_error("Non-finite velocity after VBD step");
    }
    for (Index i = 0; i < x.size(); ++i) vertices_[i].velocity = (x[i]-previous[i])/h;
    positions_.swap(x);
    return stats;
}

} // namespace physics
