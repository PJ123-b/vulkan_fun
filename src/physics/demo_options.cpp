#include "physics/scenes.h"

#include <charconv>
#include <stdexcept>
#include <string>

namespace physics {
namespace {

template<class T>
T number(std::string_view name, std::string_view input) {
    T result{};
    const auto [end, error] = std::from_chars(input.data(), input.data()+input.size(), result);
    if (error != std::errc{} || end != input.data()+input.size() || !std::isfinite(static_cast<double>(result))) {
        throw std::invalid_argument("Invalid number for " + std::string(name));
    }
    return result;
}

SceneId parseScene(std::string_view value) {
    for (unsigned i = 1; i <= sceneCount; ++i) {
        const auto scene = static_cast<SceneId>(i);
        if (sceneName(scene) == value) return scene;
    }
    throw std::invalid_argument("Unknown scene " + std::string(value));
}

} // namespace

DemoOptions parseDemoOptions(int argc, char* argv[]) {
    DemoOptions options;
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg = argv[i];
        const auto value = [&]() -> std::string_view {
            if (++i >= argc) throw std::invalid_argument("Missing value for " + std::string(arg));
            return argv[i];
        };
        if (arg == "--scene") options.scene = parseScene(value());
        else if (arg == "--frames") options.frames = number<unsigned>(arg, value());
        else if (arg == "--resolution") options.resolution = number<unsigned>(arg, value());
        else if (arg == "--dt") options.frameTime = number<double>(arg, value());
        else if (arg == "--substeps") options.substeps = number<unsigned>(arg, value());
        else if (arg == "--iterations") options.solver.iterations = number<unsigned>(arg, value());
        else if (arg == "--tolerance") options.solver.forceTolerance = number<double>(arg, value());
        else if (arg == "--gravity") options.solver.gravity.y = -number<double>(arg, value());
        else if (arg == "--young") options.young = number<double>(arg, value());
        else if (arg == "--poisson") options.poisson = number<double>(arg, value());
        else if (arg == "--density") options.density = number<double>(arg, value());
        else if (arg == "--damping") options.solver.damping = number<double>(arg, value());
        else if (arg == "--friction") options.solver.contact.friction = number<double>(arg, value());
        else if (arg == "--thickness") options.solver.contact.thickness = number<double>(arg, value());
        else if (arg == "--contact-stiffness") options.solver.contact.stiffness = number<double>(arg, value());
        else if (arg == "--wind") options.wind = number<double>(arg, value());
        else if (arg == "--moving-pins") options.movingPins = true;
        else if (arg == "--no-mesh-contacts") options.solver.contact.meshContacts = false;
        else if (arg == "--triangle") options.triangle = true;
        else if (arg == "--cpu-mesh") options.cpuMesh = true;
        else if (arg == "--verify-gpu") options.verifyGpu = true;
        else if (arg == "--help" || arg == "-h") options.help = true;
        else throw std::invalid_argument("Unknown option " + std::string(arg));
    }
    if (options.substeps == 0 || options.solver.iterations == 0 || options.frameTime <= 0 ||
        (options.frames && *options.frames == 0) ||
        (options.resolution && (*options.resolution == 0 || *options.resolution > 32))) {
        throw std::invalid_argument("Use positive step sizes/counts and a demo resolution from 1 to 32");
    }
    if (options.verifyGpu && (options.cpuMesh || options.triangle)) {
        throw std::invalid_argument("--verify-gpu requires the Vulkan compute mesh path");
    }
    return options;
}

std::string_view demoHelp() {
    return R"(Simulation options
  --scene cube|cloth|drape|compression|stack|mixed
  --frames N             End after N frames (CPU default: 120)
  --dt SECONDS           Simulated time per frame (default: 1/60)
  --substeps N           Implicit steps per frame (default: 2)
  --iterations N         VBD sweeps per step (default: 12)
  --tolerance N          Optional stopping tolerance in newtons
  --resolution N         Override cells per mesh axis (1-32)
  --gravity MPS2         Gravity along negative y
  --young PA --poisson RATIO --density KGM3
  --damping 1/S --friction COEFFICIENT --thickness M --contact-stiffness N/M
  --wind MPS             Wind velocity along z for cloth
  --moving-pins          Animate the attachments of the cloth scene
  --no-mesh-contacts     Use only plane and sphere contacts
Viewer options
  --triangle             Run the original Vulkan triangle
  --cpu-mesh             Expand render vertices on the CPU
  --verify-gpu           Compare compute output to the CPU expansion
)";
}

} // namespace physics
