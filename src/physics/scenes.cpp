#include "physics/scenes.h"

#include <algorithm>
#include <stdexcept>

namespace physics {

ReferenceMesh<Tetrahedron> makeBoxMesh(Vec3 lower, Vec3 size, std::array<Index, 3> cells) {
    if (!isFinite(lower) || !isFinite(size) || size.x <= 0 || size.y <= 0 || size.z <= 0 ||
        std::ranges::any_of(cells, [](Index n) { return n == 0 || n > 128; })) {
        throw std::invalid_argument("Box needs positive sides and 1 to 128 cells per axis");
    }
    ReferenceMesh<Tetrahedron> mesh;
    const auto [nx, ny, nz] = cells;
    const auto id = [=](Index x, Index y, Index z) { return (z*(ny+1)+y)*(nx+1)+x; };
    mesh.points.reserve((nx+1)*(ny+1)*(nz+1));
    mesh.elements.reserve(6*nx*ny*nz);
    for (Index z = 0; z <= nz; ++z) {
        for (Index y = 0; y <= ny; ++y) {
            for (Index x = 0; x <= nx; ++x) {
                mesh.points.push_back(lower + Vec3{size.x*x/nx, size.y*y/ny, size.z*z/nz});
            }
        }
    }
    for (Index z = 0; z < nz; ++z) {
        for (Index y = 0; y < ny; ++y) {
            for (Index x = 0; x < nx; ++x) {
                // Freudenthal split: walk the six axis permutations from 000 to 111.
                std::array<Index, 3> permutation{0, 1, 2};
                do {
                    std::array<Index, 3> p{x,y,z};
                    Tetrahedron t{id(x,y,z)};
                    for (Index i = 0; i < 3; ++i) {
                        ++p[permutation[i]];
                        t[i+1] = id(p[0], p[1], p[2]);
                    }
                    mesh.elements.push_back(t);
                } while (std::next_permutation(permutation.begin(), permutation.end()));
            }
        }
    }
    return mesh;
}

ReferenceMesh<Triangle> makeSheetMesh(Vec3 origin, Vec3 edgeU, Vec3 edgeV, Index nx, Index ny) {
    if (!isFinite(origin) || !isFinite(edgeU) || !isFinite(edgeV) ||
        lengthSquared(cross(edgeU,edgeV)) <= 0 || nx == 0 || ny == 0 || nx > 256 || ny > 256) {
        throw std::invalid_argument("Sheet needs two independent edges and 1 to 256 cells per axis");
    }
    ReferenceMesh<Triangle> mesh;
    const auto id = [=](Index x, Index y) { return y*(nx+1) + x; };
    mesh.points.reserve((nx+1)*(ny+1));
    mesh.elements.reserve(2*nx*ny);
    for (Index y = 0; y <= ny; ++y) {
        for (Index x = 0; x <= nx; ++x) {
            mesh.points.push_back(origin + edgeU*(static_cast<double>(x)/nx) + edgeV*(static_cast<double>(y)/ny));
        }
    }
    for (Index y = 0; y < ny; ++y) {
        for (Index x = 0; x < nx; ++x) {
            const Index a = id(x,y), b = id(x+1,y), c = id(x,y+1), d = id(x+1,y+1);
            if ((x+y)%2 == 0) {
                mesh.elements.push_back({a,b,d});
                mesh.elements.push_back({a,d,c});
            } else {
                mesh.elements.push_back({a,b,c});
                mesh.elements.push_back({b,d,c});
            }
        }
    }
    return mesh;
}

std::string_view sceneName(SceneId id) {
    switch (id) {
        case SceneId::cube: return "cube";
        case SceneId::cloth: return "cloth";
        case SceneId::drape: return "drape";
        case SceneId::compression: return "compression";
        case SceneId::stack: return "stack";
        case SceneId::mixed: return "mixed";
    }
    throw std::invalid_argument("Unknown scene");
}

namespace {

Material configured(Material base, const DemoOptions& options) {
    if (options.young) base.young = *options.young;
    if (options.poisson) base.poisson = *options.poisson;
    if (options.density) base.density = *options.density;
    return base;
}

void addBox(Scene& scene, ReferenceMesh<Tetrahedron> mesh, Vec3 color,
            const Material& material, Vec3 velocity = {}) {
    const auto body = scene.world.addTetBody(mesh.points, mesh.elements, material);
    for (Index i = 0; i < body.vertexCount; ++i) scene.world.setVelocity(body.firstVertex+i, velocity);
    scene.bodies.push_back({body, color, false});
}

BodyRange addSheet(Scene& scene, const ReferenceMesh<Triangle>& mesh, Vec3 color, const Material& material) {
    const auto body = scene.world.addCloth(mesh.points, mesh.elements, material, 0.016);
    scene.bodies.push_back({body, color, true});
    return body;
}

} // namespace

Scene makeScene(SceneId id, const DemoOptions& options) {
    Scene scene;
    scene.world.addPlane({});
    const Material gel = configured({450, 19000, 0.32}, options);
    const Material softGel = configured({440, 11800, 0.29}, options);
    const Material stackingGel = configured({450, 33000, 0.32}, options);
    const Material fabric = configured({260, 52000, 0.27}, options);
    const Index solid = options.resolution.value_or(2);
    const Index cloth = options.resolution.value_or(8);
    const std::array solidCells{solid, solid, solid};

    switch (id) {
        case SceneId::cube:
            addBox(scene, makeBoxMesh({-0.43, 1.23, -0.43}, {0.86, 0.86, 0.86}, solidCells),
                {0.15, 0.72, 0.9}, gel);
            break;
        case SceneId::cloth: {
            const auto mesh = makeSheetMesh({-1.16, 2.34, -0.86}, {2.32,0,0}, {0,-0.12,1.8}, cloth, cloth);
            const auto body = addSheet(scene, mesh, {0.79, 0.38, 0.93}, fabric);
            for (Index i : std::array{Index{0}, cloth}) {
                scene.world.setPin(body.firstVertex+i, mesh.points[i]);
                scene.movingPins.push_back({body.firstVertex+i, mesh.points[i]});
            }
            break;
        }
        case SceneId::drape:
            scene.world.addSphere({{0, 0.77, 0}, 0.67});
            addSheet(scene, makeSheetMesh({-1.24, 1.77, -1.19}, {2.50,0,0}, {0,-0.02,2.45}, cloth+2, cloth+2),
                {1, 0.57, 0.18}, fabric);
            break;
        case SceneId::compression: {
            scene.world.addSphere({{0.48, 0.49, -0.12}, 0.46});
            auto mesh = makeBoxMesh({-0.74, 1.36, -0.58}, {1.18, 0.65, 0.96}, solidCells);
            const Vec3 center{-0.15, 1.68, -0.10};
            for (auto& point : mesh.points) {
                const Vec3 delta = point-center;
                point = center + Vec3{0.94*delta.x-0.341174442*delta.y, 0.341174442*delta.x+0.94*delta.y, delta.z};
            }
            addBox(scene, std::move(mesh), {0.34, 0.87, 0.49}, softGel, {0.85,-1.1,0});
            break;
        }
        case SceneId::stack:
            addBox(scene, makeBoxMesh({-0.49, 0.07, -0.45}, {0.98,0.67,0.9}, solidCells),
                {0.19, 0.64, 0.9}, stackingGel);
            addBox(scene, makeBoxMesh({-0.30, 1.03, -0.38}, {0.78,0.67,0.78}, solidCells),
                {0.94, 0.46, 0.26}, stackingGel, {-0.16,0,0});
            addBox(scene, makeBoxMesh({-0.58, 2.04, -0.33}, {0.68,0.58,0.68}, solidCells),
                {0.76, 0.46, 0.96}, stackingGel, {0.18,0,0});
            break;
        case SceneId::mixed:
            addBox(scene, makeBoxMesh({-0.53, 0.06, -0.48}, {1.06,0.82,0.96}, solidCells),
                {0.17, 0.68, 0.94}, gel);
            addSheet(scene, makeSheetMesh({-1.02, 1.42, -0.9}, {2.11,0,0}, {0,0,1.81}, cloth, cloth),
                {0.97, 0.52, 0.26}, fabric);
            break;
        default:
            throw std::invalid_argument("Unknown demo scene");
    }
    return scene;
}

void Scene::applyLoads(double time, const DemoOptions& options) {
    if (options.movingPins) {
        for (const auto& pin : movingPins) {
            world.setPin(pin.vertex, pin.rest + Vec3{0, 0.22*std::sin(2.2*time), 0.18*std::sin(1.4*time)});
        }
    }
    if (options.wind == 0) return;
    const auto x = world.positions();
    std::vector<Vec3> forces(x.size());
    for (const auto& body : bodies) {
        if (!body.cloth) continue;
        for (const auto& face : world.triangles().subspan(body.range.firstTriangle, body.range.triangleCount)) {
            const auto [a,b,c] = face;
            const Vec3 areaNormal = cross(x[b]-x[a], x[c]-x[a]);
            const double twiceArea = length(areaNormal);
            if (twiceArea == 0) continue;
            const Vec3 normal = areaNormal/twiceArea;
            const Vec3 air = Vec3{0, 0, options.wind} - (world.velocity(a)+world.velocity(b)+world.velocity(c))/3.0;
            const double normalVelocity = dot(normal, air);
            // Pressure drag with air density 1.225 kg/m^3 and unit normal drag coefficient.
            const Vec3 force = normal*(0.25*1.225*twiceArea*normalVelocity*std::abs(normalVelocity)/3.0);
            for (Index vertex : face) forces[vertex] += force;
        }
    }
    for (const auto& body : bodies) {
        if (!body.cloth) continue;
        for (Index i = body.range.firstVertex; i < body.range.firstVertex+body.range.vertexCount; ++i) {
            world.setForce(i, forces[i]);
        }
    }
}

} // namespace physics
