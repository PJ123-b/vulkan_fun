#pragma once

#include "physics/world.h"

#include <string_view>

namespace physics {

template<class Connectivity>
struct ReferenceMesh {
    std::vector<Vec3> points;
    std::vector<Connectivity> elements;
};

ReferenceMesh<Tetrahedron> makeBoxMesh(Vec3 lower, Vec3 size, std::array<Index, 3> cells);
ReferenceMesh<Triangle> makeSheetMesh(Vec3 origin, Vec3 edgeU, Vec3 edgeV, Index cellsU, Index cellsV);

enum class SceneId { cube = 1, cloth, drape, compression, stack, mixed };
constexpr unsigned sceneCount = 6;
std::string_view sceneName(SceneId id);

struct DemoOptions {
    SceneId scene = SceneId::cube;
    SolverSettings solver;
    double frameTime = 1.0/60.0;
    unsigned substeps = 2;
    std::optional<unsigned> frames;
    std::optional<unsigned> resolution;
    std::optional<double> young, poisson, density;
    double wind{};
    bool movingPins{}, triangle{}, cpuMesh{}, verifyGpu{}, help{};
};

DemoOptions parseDemoOptions(int argc, char* argv[]);
std::string_view demoHelp();

struct ColoredBody {
    BodyRange range;
    Vec3 color;
    bool cloth;
};

struct MovingPin {
    Index vertex;
    Vec3 rest;
};

struct Scene {
    World world;
    std::vector<ColoredBody> bodies;
    std::vector<MovingPin> movingPins;

    void applyLoads(double time, const DemoOptions& options);
};

Scene makeScene(SceneId id, const DemoOptions& options);

} // namespace physics
