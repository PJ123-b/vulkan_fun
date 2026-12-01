#include "physics/scenes.h"
#include "collision.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>

namespace {

using namespace physics;

void check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

void near(double value, double expected, double tolerance, const char* message) {
    if (!std::isfinite(value) || std::abs(value-expected) > tolerance) {
        throw std::runtime_error(std::string(message) + " (actual " + std::to_string(value) +
            ", expected " + std::to_string(expected) + ")");
    }
}

const std::array unitTet{Vec3{0,0,0}, Vec3{1,0,0}, Vec3{0,1,0}, Vec3{0,0,1}};
const Material material{400, 15000, 0.32};

double totalMass(const World& world) {
    double mass = 0;
    for (Index i = 0; i < world.positions().size(); ++i) mass += world.mass(i);
    return mass;
}

SolverSettings noContact() {
    SolverSettings settings;
    settings.contact.stiffness = 0;
    settings.damping = 0;
    settings.gravity = {};
    return settings;
}

struct Errors {
    double gradient{}, hessian{}, symmetry{};
};

template<class Term>
Errors differentiate(const Term& e, std::vector<Vec3> x, std::span<const Index> indices) {
    Errors errors;
    constexpr double h = 2e-6;
    for (Index slot = 0; slot < indices.size(); ++slot) {
        const Index i = indices[slot];
        const auto block = e.block(x, slot);
        near(block.energy, e.energy(x), 1e-9, "Energy with and without derivatives must agree");
        for (Index j = 0; j < 3; ++j) {
            const double original = x[i][j];
            x[i][j] = original + h;
            const auto plus = e.block(x, slot);
            x[i][j] = original - h;
            const auto minus = e.block(x, slot);
            x[i][j] = original;
            const double fd = (plus.energy-minus.energy)/(2*h);
            const double g = block.gradient[j];
            errors.gradient = std::max(errors.gradient, std::abs(fd-g)/std::max({1.0, std::abs(fd), std::abs(g)}));
            for (Index k = 0; k < 3; ++k) {
                const double difference = (plus.gradient[k]-minus.gradient[k])/(2*h);
                const double a = block.hessian[j][k];
                errors.hessian = std::max(errors.hessian, std::abs(difference-a)/std::max({1.0, std::abs(a), std::abs(difference)}));
                errors.symmetry = std::max(errors.symmetry, std::abs(a-block.hessian[k][j]));
            }
        }
    }
    return errors;
}

void verifyErrors(const char* name, Errors errors) {
    std::cout << "  " << name << " gradient=" << errors.gradient << " Hessian=" << errors.hessian
              << " symmetry=" << errors.symmetry << '\n';
    check(errors.gradient < 5e-7 && errors.hessian < 5e-7 && errors.symmetry < 2e-9, "Finite-difference derivative check");
}

void elementDerivatives() {
    const TetElement tet({0,1,2,3}, unitTet, material);
    near(tet.restVolume, 1.0/6, 1e-15, "Unit tet volume");
    near(tet.energy(unitTet), 0, 1e-12, "Reference elastic energy");
    for (Index i = 0; i < 4; ++i) near(length(tet.block(unitTet,i).gradient), 0, 1e-12, "Reference force");

    const auto rigid = [](Vec3 p) { return Vec3{3-p.y, 1+p.x, p.z-4}; };
    std::array<Vec3,4> rotated;
    std::ranges::transform(unitTet, rotated.begin(), rigid);
    near(tet.energy(rotated), 0, 1e-12, "Tet rigid-motion invariance");
    for (Index i = 0; i < 4; ++i) near(length(tet.block(rotated,i).gradient), 0, 1e-12, "Rotated reference force");

    const Mat3 affine{{Vec3{1.14,0.13,0.07}, Vec3{0.11,0.93,0.04}, Vec3{0.05,-0.08,1.04}}};
    std::vector<Vec3> deformed;
    for (auto p : unitTet) deformed.push_back(affine*p + Vec3{0.24,-0.3,0.34});
    near(frobeniusSquared(tet.deformation(deformed)-affine), 0, 1e-28, "Affine tet deformation gradient");
    for (Index i = 0; i < 4; ++i) {
        near(length(tet.block(deformed,i).gradient -
            (tet.material.stress(affine)*tet.gradients[i])*tet.restVolume), 0, 1e-10, "Piola stress contraction");
    }
    verifyErrors("tet", differentiate(tet, deformed, tet.indices));
    std::swap(deformed[0], deformed[1]);
    check(determinant(tet.deformation(deformed)) < 0, "Inverted tet fixture");
    verifyErrors("inverted tet", differentiate(tet, deformed, tet.indices));

    const std::array cloth{Vec3{0,0,0}, Vec3{1,0,0}, Vec3{0.22,1,0}, Vec3{0.7,-1,0.21}};
    const TriangleElement membrane({0,1,2}, cloth, material, 0.016);
    const HingeElement hinge({0,1,2,3}, cloth, 0.19, 1.01);
    near(membrane.restArea, 0.5, 1e-15, "Triangle rest area");
    near(length(membrane.block(cloth,1).gradient), 0, 1e-12, "Reference membrane force");
    near(length(hinge.block(cloth,3).gradient), 0, 1e-12, "Reference hinge force");
    std::ranges::transform(cloth, rotated.begin(), rigid);
    near(membrane.energy(rotated), 0, 1e-12, "Membrane rigid-motion invariance");
    near(hinge.energy(rotated), 0, 1e-12, "Curved hinge rigid-motion invariance");
    deformed = {{0.1, 0.08, -0.12}, {1.22, 0.13, 0.08}, {0.56, 0.87, 0.2}, {0.67,-0.83,0.68}};
    verifyErrors("membrane", differentiate(membrane, deformed, membrane.indices));
    verifyErrors("curved hinge", differentiate(hinge, deformed, hinge.indices));
    auto flat = cloth;
    flat[3].z = 0;
    const HingeElement flatHinge({0,1,2,3}, flat, 0.19, 1.01);
    check(flatHinge.flatReference, "Flat hinge fixture uses the fast derivative path");
    verifyErrors("flat hinge", differentiate(flatHinge, deformed, flatHinge.indices));
    const std::vector<Vec3> collapsed(4);
    check(std::isfinite(hinge.energy(collapsed)) && isFinite(hinge.block(collapsed,2).gradient), "Collapsed hinge is regularized");

    const Contact contact{{ContactKind::vertexTriangle,0,0}, {0,1,2,3}, {1,-0.2,-0.3,-0.5}, 4,
        {0,1,0}, 0.1, 830, 0.04, {}, 4.2};
    std::vector<Vec3> sample{{0.014,0.06,0.011}, {}, {}, {}};
    verifyErrors("contact with quiet slip", differentiate(contact, sample, contact.indices));
    sample.front().x = 0.12;
    verifyErrors("contact with sliding", differentiate(contact, sample, contact.indices));
}

void patchAndMass() {
    World world;
    const Vec3 boxSize{1.2, 0.8, 1.5};
    const auto box = makeBoxMesh({0,0,0}, boxSize, {2,2,2});
    const auto volume = boxSize.x*boxSize.y*boxSize.z;
    world.addTetBody(box.points, box.elements, material);
    near(totalMass(world), volume*material.density, 1e-11, "Lumped tetrahedral mass");
    check(world.triangles().size() == 48 && world.surfaceVertices().size() == 26, "Only boundary faces enter collision and rendering");
    const Mat3 a{{Vec3{1.13,0.11,0.02}, Vec3{0.16,0.94,0.02}, Vec3{0.01,0.08,0.97}}};
    for (Index i = 0; i < box.points.size(); ++i) world.setPosition(i, a*box.points[i] + Vec3{1,2,3});
    Vec3 internalForce{};
    double sumVolume = 0;
    for (const auto& element : world.elements()) {
        const auto& tet = std::get<TetElement>(element);
        near(frobeniusSquared(tet.deformation(world.positions())-a), 0, 1e-26, "Tet affine patch gradient");
        sumVolume += tet.restVolume;
        const auto middle = std::ranges::find(tet.indices, Index{13});
        if (middle != tet.indices.end()) internalForce -= tet.block(world.positions(), middle-tet.indices.begin()).gradient;
    }
    near(sumVolume, volume, 1e-13, "Sum of reference volumes");
    near(world.elasticEnergy(), volume*StableNeoHookean(material).energy(a), 1e-9, "Tet constant strain patch energy");
    near(length(internalForce), 0, 1e-10, "Tet interior patch force");

    World sheet;
    const auto grid = makeSheetMesh({}, {2,0,0}, {0,1,0}, 2, 2);
    sheet.addCloth(grid.points, grid.elements, material, 0.019);
    near(totalMass(sheet), 2*0.019*material.density, 1e-12, "Lumped membrane mass");
    for (Index i = 0; i < grid.points.size(); ++i) sheet.setPosition(i, a*grid.points[i]);
    Vec3 sheetForce{};
    for (const auto& element : sheet.elements()) {
        std::visit([&](const auto& term) {
            const auto middle = std::ranges::find(term.indices, Index{4});
            if (middle != term.indices.end()) sheetForce -= term.block(sheet.positions(), middle-term.indices.begin()).gradient;
        }, element);
    }
    near(sheet.elasticEnergy(), 2*0.019*PlaneStressStVK(material).energy(a[0],a[1]), 1e-9, "Membrane constant strain patch energy");
    near(length(sheetForce), 0, 1e-10, "Membrane interior patch force");
    std::cout << "  patch residuals_N=" << length(internalForce) << ',' << length(sheetForce) << '\n';
}

void freeFall() {
    for (double h : {0.005, 0.02}) {
        World world;
        world.addTetBody(unitTet, std::array<Tetrahedron, 1>{Tetrahedron{0,1,2,3}}, material);
        auto settings = noContact();
        settings.gravity.y = -9.81;
        constexpr int steps = 32;
        for (int step = 0; step < steps; ++step) world.step(h, settings);
        const double expected = settings.gravity.y*h*h*steps*(steps+1)/2.0;
        double worst = 0;
        for (Index i = 0; i < unitTet.size(); ++i) {
            worst = std::max(worst, length(world.positions()[i]-unitTet[i]-Vec3{0,expected,0}));
            near(world.velocity(i).y, settings.gravity.y*h*steps, 1e-9, "Discrete free-fall velocity");
        }
        check(worst < 1e-10, "Free fall matches implicit Euler trajectory");
        std::cout << "  h_s=" << h << " displacement_error_m=" << worst << '\n';
    }
}

void uniaxialTraction() {
    World world;
    const auto mesh = makeBoxMesh({}, {1,1,1}, {2,2,2});
    world.addTetBody(mesh.points, mesh.elements, material);
    const double axial = 1.12;
    const double mu = material.shearModulus();
    const double coeff = material.lameLambda()+mu;
    const double lateral = std::sqrt((1+(mu/coeff)*(1-1/axial))/axial);
    const double traction = mu*(axial-lateral*lateral/axial);
    const Mat3 deformation{{Vec3{axial,0,0}, Vec3{0,lateral,0}, Vec3{0,0,lateral}}};
    const auto stress = StableNeoHookean(material).stress(deformation);
    near(stress[1].y, 0, 1e-10, "Zero transverse traction");
    near(stress[0].x, traction, 1e-10, "Axial traction");
    for (Index i = 0; i < mesh.points.size(); ++i) world.setPosition(i, deformation*mesh.points[i]);
    std::vector<Vec3> loads(mesh.points.size());
    for (const auto& face : world.triangles()) {
        const auto [a,b,c] = face;
        const double areaNormalX = cross(mesh.points[b]-mesh.points[a],mesh.points[c]-mesh.points[a]).x*0.5;
        for (Index i : face) loads[i].x += traction*areaNormalX/3.0;
    }
    for (Index i = 0; i < loads.size(); ++i) world.setForce(i, loads[i]);
    auto settings = noContact();
    settings.iterations = 180;
    const auto report = world.step(0.02, settings);
    double error = 0;
    for (Index i = 0; i < loads.size(); ++i) {
        error = std::max(error, length(world.positions()[i] - deformation*mesh.points[i]));
    }
    std::cout << "  traction_Pa=" << traction << " displacement_error_m=" << error
              << " residual_N=" << report.maxResidual << '\n';
    check(error < 1e-7 && report.maxResidual < 1e-3, "Uniform extension is in discrete traction equilibrium");
}

void convergenceAndInversion() {
    World world;
    Material stiff = material;
    stiff.young = 240000;
    const auto mesh = makeBoxMesh({}, {1,1,1}, {2,2,2});
    world.addTetBody(mesh.points, mesh.elements, stiff);
    for (Index i = 0; i < mesh.points.size(); ++i) {
        if (mesh.points[i].y == 0) world.setPin(i, mesh.points[i]);
        else world.setPosition(i, mesh.points[i]+Vec3{0.23*mesh.points[i].y, -0.12*mesh.points[i].y, 0});
    }
    World copy = world;
    auto settings = noContact();
    settings.iterations = 2;
    const auto low = copy.step(0.03, settings);
    settings.iterations = 70;
    const auto high = world.step(0.03, settings);
    check(high.maxResidual < 0.1*low.maxResidual, "More VBD sweeps reduce force residual on a stiff block");
    check(high.finalObjective <= low.finalObjective && high.finalObjective < high.initialObjective, "Variational descent at a fixed timestep");
    std::cout << "  residual_2_N=" << low.maxResidual << " residual_70_N=" << high.maxResidual
              << " objective_2_J=" << low.finalObjective << " objective_70_J=" << high.finalObjective << '\n';

    World inverted;
    const auto cell = std::array<Tetrahedron, 1>{Tetrahedron{0,1,2,3}};
    inverted.addTetBody(unitTet, cell, material);
    for (Index i = 0; i < 3; ++i) inverted.setPin(i, unitTet[i]);
    inverted.setPosition(3, {0,0,-0.66});
    auto recovery = noContact();
    recovery.damping = 5;
    const double initialJ = inverted.minimumJacobian();
    for (int i = 0; i < 140; ++i) inverted.step(0.01, recovery);
    const double finalJ = inverted.minimumJacobian();
    check(initialJ < 0 && finalJ > 0.9 && finalJ < 1.1, "Pinned inverted tetrahedron recovers in this fixture");
    std::cout << "  inverted_fixture_J=" << initialJ << " -> " << finalJ << '\n';
}

void cantilever() {
    const double force = 0.6, young = 20000, lengthX = 1.0, width = 0.25, height = 0.20;
    const double ei = young*width*height*height*height/12.0;
    const double beamTip = force*lengthX*lengthX*lengthX/(3*ei);
    const auto measure = [&](Index axial, Index transverse) {
        World world;
        const auto mesh = makeBoxMesh({0,-height/2,-width/2}, {lengthX,height,width}, {axial,transverse,transverse});
        world.addTetBody(mesh.points, mesh.elements, {100,young,0.27});
        std::vector<Index> tip;
        for (Index i = 0; i < mesh.points.size(); ++i) {
            if (mesh.points[i].x == 0) world.setPin(i, mesh.points[i]);
            if (mesh.points[i].x == lengthX) tip.push_back(i);
        }
        for (Index i : tip) world.setForce(i, {0,-force/tip.size(),0});
        auto settings = noContact();
        settings.damping = 8;
        settings.iterations = 28;
        for (int step = 0; step < 160; ++step) world.step(0.017, settings);
        double result = 0;
        for (Index i : tip) result -= (world.positions()[i].y - mesh.points[i].y)/tip.size();
        return result;
    };
    const double coarse = measure(4,2), fine = measure(10,3);
    std::cout << "  beam_tip_m=" << beamTip << " coarse_tip_m=" << coarse << " fine_tip_m=" << fine << '\n';
    check(coarse > 0 && fine > coarse && std::abs(fine-beamTip) < 0.45*beamTip, "Cantilever refinement approaches beam prediction");
}

void clothAndMovingPins() {
    DemoOptions options;
    options.resolution = 5;
    options.solver.contact.meshContacts = true;
    auto cloth = makeScene(SceneId::cloth, options);
    const Index middle = 3*6+3;
    const double initialY = cloth.world.positions()[middle].y;
    for (int i = 0; i < 64; ++i) cloth.world.step(1.0/100, options.solver);
    const double sag = initialY - cloth.world.positions()[middle].y;
    check(sag > 0.4, "Suspended membrane sags under gravity");
    for (const auto& pin : cloth.movingPins) near(length(cloth.world.positions()[pin.vertex]-pin.rest), 0, 0, "Pinned vertex");
    options.movingPins = true;
    options.wind = 1.2;
    const double time = 0.65;
    const auto p = cloth.movingPins.front();
    const Vec3 expected = p.rest + Vec3{0, 0.22*std::sin(2.2*time), 0.18*std::sin(1.4*time)};
    cloth.applyLoads(time, options);
    cloth.world.step(0.01, options.solver);
    near(length(cloth.world.positions()[p.vertex]-expected), 0, 1e-15, "Moving attachment follows target");
    std::cout << "  cloth_sag_m=" << sag << '\n';
}

void planeAndFriction() {
    World scene;
    const auto mesh = makeBoxMesh({0,0.044,0}, {0.36,0.27,0.34}, {1,1,1});
    scene.addTetBody(mesh.points, mesh.elements, material);
    scene.addPlane({{0,2,0},0});
    for (Index i = 0; i < mesh.points.size(); ++i) scene.setVelocity(i, {2,0,0});
    auto other = scene;
    SolverSettings settings;
    settings.damping = 0;
    settings.contact.meshContacts = false;
    settings.contact.stiffness = 90000;
    settings.contact.friction = 0.65;
    settings.iterations = 30;
    std::size_t contacts = 0;
    double minY = 1;
    for (int i = 0; i < 100; ++i) {
        const auto stats = scene.step(0.008, settings);
        contacts = std::max(contacts,stats.activeContacts);
        for (auto p : scene.positions()) minY = std::min(minY,p.y);
    }
    settings.contact.friction = 0;
    for (int i = 0; i < 100; ++i) other.step(0.008, settings);
    const auto averageSpeed = [](const World& world) {
        double speed = 0;
        for (Index i = 0; i < world.positions().size(); ++i) speed += world.mass(i)*world.velocity(i).x;
        return speed/totalMass(world);
    };
    const double slip = averageSpeed(scene), frictionless = averageSpeed(other);
    check(contacts > 0 && minY > 0.015, "Finite plane penetration is within the contact offset in this fixture");
    check(std::abs(slip) < 0.2, "Friction arrests horizontal slip");
    std::cout << "  min_vertex_y_m=" << minY << " vx_friction=" << slip << " vx_frictionless=" << frictionless << '\n';
    near(frictionless, 2, 1e-5, "Frictionless horizontal momentum");
}

void sweptAndSelfContacts() {
    const auto triangle = std::array<Triangle, 1>{Triangle{0,1,2}};
    {
        World world;
        const std::array face{Vec3{-1,0,-1}, Vec3{1,0,-1}, Vec3{0,0,1}};
        const std::array nearCorner{Vec3{0,1,0}, Vec3{3,1,0}, Vec3{3,1,1}};
        world.addCloth(face, triangle, material, 0.01);
        const auto moving = world.addCloth(nearCorner, triangle, material, 0.01);
        std::vector<Vec3> end(world.positions().begin(), world.positions().end());
        for (Index i = moving.firstVertex; i < end.size(); ++i) end[i].y = -1;
        const auto contacts = detectContacts(world, world.positions(), end, {}, 1.0/60);
        const auto crossing = std::ranges::find_if(contacts, [&](const Contact& c) {
            return c.key == ContactKey{ContactKind::vertexTriangle,moving.firstVertex,0};
        });
        check(crossing != contacts.end() && crossing->gap(world.positions()) > 0 && crossing->gap(end) < 0,
            "Swept vertex-face contact catches a through-crossing missed by endpoint distance");
    }
    {
        World world;
        const std::array a{Vec3{-1,0,0}, Vec3{1,0,0}, Vec3{-1,0,-1}};
        const std::array b{Vec3{0,1,-1}, Vec3{0,1,1}, Vec3{1,1,1}};
        world.addCloth(a, triangle, material, 0.01);
        world.addCloth(b, triangle, material, 0.01);
        std::vector<Vec3> end(world.positions().begin(), world.positions().end());
        for (Index i = 3; i < end.size(); ++i) end[i].y = -1;
        const auto contacts = detectContacts(world, world.positions(), end, {}, 0.01);
        const auto crossing = std::ranges::find_if(contacts, [](const Contact& c) {
            return c.key.kind == ContactKind::edgeEdge && c.indices == Tetrahedron{0,1,3,4};
        });
        check(crossing != contacts.end() && crossing->gap(end) < 0, "Swept interior edge crossing");
    }
    {
        World world;
        const auto strip = makeSheetMesh({}, {4,0,0}, {0,0,1}, 4,1);
        world.addCloth(strip.points, strip.elements, material, 0.01);
        check(detectContacts(world, world.positions(), world.positions(), {}, 0.01).empty(), "Exclude local adjacency");
        for (Index i : {Index{3}, Index{4}, Index{8}, Index{9}}) {
            world.setPosition(i, strip.points[i] + Vec3{-3.12,0.018,0.03});
        }
        const auto self = detectContacts(world, world.positions(), world.positions(), {}, 0.01);
        check(!self.empty(), "Detect nonlocal self-contact in a single cloth");
    }
    {
        World world;
        const std::array a{Vec3{0,2,0}, Vec3{1,2,0}, Vec3{0,2,1}};
        world.addCloth(a, triangle, material, 0.01);
        world.addSphere({{}, 0.5});
        std::vector<Vec3> end{{0,-2,0}, {1,-2,0}, {0,-2,1}};
        const auto hits = detectContacts(world, world.positions(), end, {}, 0.01);
        check(hits.size() == 1 && hits[0].key.kind == ContactKind::sphere && hits[0].gap(end) < 0,
            "Swept sphere contact catches fast motion across its interior");
    }
}

void scenesStayFinite() {
    for (SceneId id : {SceneId::cube, SceneId::drape, SceneId::compression, SceneId::stack, SceneId::mixed}) {
        DemoOptions options;
        options.resolution = id == SceneId::drape || id == SceneId::mixed ? 6 : 2;
        auto scene = makeScene(id, options);
        double minJ = 1;
        double minY = 100;
        std::size_t active = 0;
        std::size_t meshContacts = 0, sphereContacts = 0;
        for (int step = 0; step < 150; ++step) {
            const auto stats = scene.world.step(1.0/120, options.solver);
            minJ = std::min(minJ,scene.world.minimumJacobian());
            active = std::max(active,stats.activeContacts);
            meshContacts = std::max(meshContacts, stats.activeMeshContacts);
            sphereContacts = std::max(sphereContacts, stats.activeSphereContacts);
            for (auto p : scene.world.positions()) {
                minY = std::min(minY,p.y);
                check(isFinite(p) && length(p) < 10, "Demo vertices remain finite and near the scene");
            }
        }
        std::cout << "  " << sceneName(id) << " max_active=" << active << " minJ=" << minJ << " minY=" << minY << '\n';
        check(active > 0 && minJ > 0 && minY > -0.12, "Demo reaches contact and remains within expected bounds");
        if (id == SceneId::stack || id == SceneId::mixed) check(meshContacts > 0, "Deformable bodies produce active mesh contacts");
        if (id == SceneId::drape || id == SceneId::compression) check(sphereContacts > 0, "Moving vertices contact the sphere");
    }
}

void twoBodyMomentum() {
    World world;
    const auto left = makeBoxMesh({-0.5,-0.2,-0.2}, {0.35,0.4,0.39}, {1,1,1});
    const auto right = makeBoxMesh({0.15,-0.2,-0.18}, {0.35,0.4,0.39}, {1,1,1});
    const auto leftBody = world.addTetBody(left.points, left.elements, material);
    const auto rightBody = world.addTetBody(right.points, right.elements, material);
    for (Index i = 0; i < leftBody.vertexCount; ++i) world.setVelocity(leftBody.firstVertex+i, {1.2,0,0});
    for (Index i = 0; i < rightBody.vertexCount; ++i) world.setVelocity(rightBody.firstVertex+i, {-1.2,0,0});
    SolverSettings settings;
    settings.gravity = {};
    settings.damping = 0;
    settings.contact.friction = 0;
    settings.contact.stiffness = 45000;
    settings.iterations = 60;
    std::size_t contacts = 0;
    double maxDrift = 0;
    Vec3 leftMomentum;
    for (int i = 0; i < 60; ++i) {
        const auto stats = world.step(0.005, settings);
        contacts = std::max(contacts, stats.activeMeshContacts);
        Vec3 total{};
        leftMomentum = {};
        for (Index v = 0; v < world.positions().size(); ++v) {
            const Vec3 term = world.velocity(v)*world.mass(v);
            total += term;
            if (v < rightBody.firstVertex) leftMomentum += term;
        }
        maxDrift = std::max(maxDrift,length(total));
    }
    std::cout << "  peak_mesh_contacts=" << contacts << " peak_momentum_drift_kg_m_s=" << maxDrift
              << " final_left_momentum_x=" << leftMomentum.x << '\n';
    check(contacts > 0 && leftMomentum.x < 0, "Two moving deformables recoil after contact");
    check(maxDrift < 1e-2, "Pair contact preserves total linear momentum within iterative solve tolerance");
}

void sustainedContact() {
    DemoOptions options;
    auto scene = makeScene(SceneId::cube, options);
    for (int i = 0; i < 1200; ++i) {
        const auto stats = scene.world.step(1.0/120, options.solver);
        check(std::isfinite(stats.maxResidual) && scene.world.minimumJacobian() > 0, "Cube remains finite over ten seconds");
    }
    double maxSpeed = 0, minY = 100;
    for (Index i = 0; i < scene.world.positions().size(); ++i) {
        maxSpeed = std::max(maxSpeed,length(scene.world.velocity(i)));
        minY = std::min(minY,scene.world.positions()[i].y);
    }
    std::cout << "  settled_max_speed_m_s=" << maxSpeed << " settled_min_y_m=" << minY << '\n';
    check(maxSpeed < 0.1 && minY > 0, "Cube settles on the compliant plane");
}

void validation() {
    World world;
    const auto cells = std::array<Tetrahedron, 1>{Tetrahedron{0,1,2,3}};
    auto flat = unitTet;
    flat[3] = {0.25,0.25,0};
    bool invalid = false;
    try {
        world.addTetBody(flat, cells, material);
    } catch (const std::invalid_argument&) {
        invalid = true;
    }
    check(invalid && world.positions().empty(), "Degenerate rest geometry is rejected without changing the world");
    world.addTetBody(unitTet, cells, material);
    invalid = false;
    try {
        world.step(0);
    } catch (const std::invalid_argument&) {
        invalid = true;
    }
    check(invalid && length(world.positions()[1]-unitTet[1]) == 0, "Invalid timestep leaves the world unchanged");
    invalid = false;
    try {
        world.setForce(1, {std::numeric_limits<double>::quiet_NaN(),0,0});
    } catch (const std::invalid_argument&) {
        invalid = true;
    }
    check(invalid, "NaN force is rejected");
    invalid = false;
    try {
        world.setVelocity(1, {0,std::numeric_limits<double>::infinity(),0});
    } catch (const std::invalid_argument&) {
        invalid = true;
    }
    check(invalid, "Infinite velocity is rejected");
}

} // namespace

int main() {
    const std::pair<const char*, void(*)()> tests[] = {
        {"element and contact derivatives", elementDerivatives}, {"constant strain and mass", patchAndMass},
        {"free fall", freeFall}, {"uniaxial extension", uniaxialTraction},
        {"convergence and inversion", convergenceAndInversion}, {"cantilever", cantilever},
        {"cloth and moving pins", clothAndMovingPins}, {"plane and friction", planeAndFriction},
        {"swept and self-contact", sweptAndSelfContacts}, {"multi-scene stability", scenesStayFinite},
        {"two-body momentum", twoBodyMomentum}, {"sustained contact", sustainedContact},
        {"input validation", validation}
    };
    int failures = 0;
    std::cout << std::setprecision(8);
    for (const auto& [name, run] : tests) {
        try {
            std::cout << name << '\n';
            run();
        } catch (const std::exception& error) {
            std::cerr << "FAIL " << name << ": " << error.what() << '\n';
            ++failures;
        }
    }
    std::cout << std::size(tests)-failures << '/' << std::size(tests) << " verification groups passed\n";
    return failures != 0;
}
