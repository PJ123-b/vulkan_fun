#include "mesh_geometry.h"

#include <limits>
#include <numbers>
#include <stdexcept>

namespace {

using physics::Index;
using physics::Vec3;
using Float3 = physics::Vector3<float>;

std::uint32_t narrow(Index index) {
    if (index > std::numeric_limits<std::uint32_t>::max()) throw std::length_error("Render mesh is too large");
    return static_cast<std::uint32_t>(index);
}

MeshPoint meshPoint(Vec3 p) {
    const MeshPoint result{{static_cast<float>(p.x), static_cast<float>(p.y), static_cast<float>(p.z), 1}};
    for (float component : result.coord) {
        if (!std::isfinite(component)) throw std::runtime_error("Non-finite render position");
    }
    return result;
}

void addFace(RenderMesh& mesh, physics::Triangle indices, Vec3 color) {
    mesh.faces.push_back({{narrow(indices[0]), narrow(indices[1]), narrow(indices[2]), 0},
        {static_cast<float>(color.x), static_cast<float>(color.y), static_cast<float>(color.z), 1}});
}

void addFloor(RenderMesh& mesh, physics::Plane plane) {
    const Vec3 normal = plane.normal;
    const Vec3 u = physics::normalized(physics::cross(normal, std::abs(normal.y) < 0.95 ? Vec3{0,1,0} : Vec3{0,0,1}));
    const Vec3 v = physics::cross(u, normal);
    const Vec3 center = normal*plane.offset;
    constexpr Index tiles = 10;
    constexpr double tileWidth = 0.48;
    const Index base = mesh.points.size();
    for (Index z = 0; z <= tiles; ++z) {
        for (Index x = 0; x <= tiles; ++x) {
            mesh.points.push_back(meshPoint(center + u*((static_cast<double>(x)-tiles/2.0)*tileWidth) +
                v*((static_cast<double>(z)-tiles/2.0)*tileWidth)));
        }
    }
    for (Index z = 0; z < tiles; ++z) {
        for (Index x = 0; x < tiles; ++x) {
            const Index p = base + z*(tiles+1) + x;
            const Vec3 color = (x+z)%2 == 0 ? Vec3{0.19,0.25,0.32} : Vec3{0.12,0.17,0.23};
            addFace(mesh, {p,p+1,p+tiles+2}, color);
            addFace(mesh, {p,p+tiles+2,p+tiles+1}, color);
        }
    }
}

void addSphere(RenderMesh& mesh, physics::Sphere sphere) {
    constexpr Index longitude = 32;
    constexpr Index latitude = 16;
    const Vec3 color{0.30, 0.44, 0.64};
    const Index base = mesh.points.size();
    constexpr double pi = std::numbers::pi_v<double>;
    for (Index band = 1; band < latitude; ++band) {
        const double phi = pi * (static_cast<double>(band)/latitude - 0.5);
        for (Index j = 0; j < longitude; ++j) {
            const double theta = 2*pi*static_cast<double>(j)/longitude;
            const Vec3 n{std::cos(phi)*std::cos(theta), std::sin(phi), std::cos(phi)*std::sin(theta)};
            mesh.points.push_back(meshPoint(sphere.center+n*sphere.radius));
        }
    }
    const Index south = mesh.points.size();
    mesh.points.push_back(meshPoint(sphere.center-Vec3{0,sphere.radius,0}));
    const Index north = mesh.points.size();
    mesh.points.push_back(meshPoint(sphere.center+Vec3{0,sphere.radius,0}));
    for (Index j = 0; j < longitude; ++j) {
        const Index next = (j+1)%longitude;
        addFace(mesh, {south,base+j,base+next}, color);
        for (Index band = 0; band+2 < latitude; ++band) {
            const Index a = base+band*longitude+j, b = base+band*longitude+next;
            addFace(mesh, {a,a+longitude,b}, color);
            addFace(mesh, {b,a+longitude,b+longitude}, color);
        }
        const Index last = base+(latitude-2)*longitude;
        addFace(mesh, {last+j,north,last+next}, color);
    }
}

Float3 xyz(const MeshPoint& p) { return {p.coord[0], p.coord[1], p.coord[2]}; }

} // namespace

RenderMesh makeRenderMesh(const physics::Scene& scene) {
    RenderMesh mesh;
    mesh.dynamicPoints = scene.world.positions().size();
    mesh.points.resize(mesh.dynamicPoints);
    mesh.update(scene.world.positions());
    for (const auto& body : scene.bodies) {
        for (const auto& face : scene.world.triangles().subspan(body.range.firstTriangle, body.range.triangleCount)) {
            Vec3 color = body.color;
            if (body.cloth && (scene.world.pinned(face[0]) || scene.world.pinned(face[1]) || scene.world.pinned(face[2]))) {
                color = Vec3{0.99,0.87,0.94};
            }
            addFace(mesh, face, color);
        }
    }
    for (auto plane : scene.world.planes()) addFloor(mesh, plane);
    for (auto sphere : scene.world.spheres()) addSphere(mesh, sphere);
    if (mesh.faces.empty()) throw std::invalid_argument("Scene needs at least one rendered face");
    return mesh;
}

void RenderMesh::update(std::span<const Vec3> positions) {
    if (positions.size() != dynamicPoints) throw std::invalid_argument("Render topology has changed");
    for (Index i = 0; i < dynamicPoints; ++i) points[i] = meshPoint(positions[i]);
}

void RenderMesh::expand(std::span<MeshVertex> output) const {
    for (Index i = 0; i < faces.size(); ++i) {
        const auto& f = faces[i];
        const MeshPoint a = points[f.indices[0]], b = points[f.indices[1]], c = points[f.indices[2]];
        const Float3 n = physics::cross(xyz(b)-xyz(a), xyz(c)-xyz(a));
        const float squared = physics::dot(n,n);
        float light = 0.42f;
        if (squared > 1e-20f) {
            const Float3 unit = n*(1.0f/std::sqrt(squared));
            light += 0.58f*std::abs(physics::dot(unit, Float3{0.3244f,0.8695f,0.3721f}));
        }
        const std::array color{light*f.color[0],light*f.color[1],light*f.color[2],1.0f};
        output[3*i] = {a,color};
        output[3*i+1] = {b,color};
        output[3*i+2] = {c,color};
    }
}

MeshCamera makeMeshCamera(std::uint32_t width, std::uint32_t height) {
    const Vec3 target{0,1.0,0};
    const Vec3 forward = physics::normalized(Vec3{-3.7,-2.05,-5.8});
    const Vec3 right = physics::normalized(physics::cross(forward, Vec3{0,1,0}));
    const Vec3 up = physics::cross(right, forward);
    const double aspect = static_cast<double>(width)/height;
    const double halfHeight = 2.15;
    const auto row = [&](Vec3 v, double offset) {
        return std::array{static_cast<float>(v.x),static_cast<float>(v.y),static_cast<float>(v.z),
            static_cast<float>(offset-physics::dot(v,target))};
    };
    return {row(right/(halfHeight*aspect),0),row(up/(-halfHeight),0),row(forward/16.0,0.5)};
}
