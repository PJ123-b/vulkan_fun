#include "physics/scenes.h"

#include <algorithm>
#include <chrono>
#include <iomanip>
#include <iostream>
#include <limits>

int main(int argc, char* argv[]) {
    try {
        using namespace physics;
        using Clock = std::chrono::steady_clock;
        const DemoOptions options = parseDemoOptions(argc, argv);
        if (options.help) {
            std::cout << demoHelp();
            return 0;
        }
        if (options.triangle || options.cpuMesh || options.verifyGpu) {
            throw std::invalid_argument("Viewer options require the vulkan executable");
        }
        auto scene = makeScene(options.scene, options);
        const unsigned frames = options.frames.value_or(120);
        const double h = options.frameTime/options.substeps;
        const double steps = static_cast<double>(frames)*options.substeps;
        double simulatedTime = 0, maxResidual = 0, minJacobian = std::numeric_limits<double>::infinity();
        double lowestY = std::numeric_limits<double>::infinity();
        std::size_t maxContacts = 0, maxCandidates = 0, maxMeshContacts = 0, maxSphereContacts = 0;
        std::size_t regularized = 0, backtracked = 0, stalled = 0;
        StepStats last;
        const auto start = Clock::now();
        for (unsigned frame = 0; frame < frames; ++frame) {
            for (unsigned substep = 0; substep < options.substeps; ++substep) {
                simulatedTime += h;
                scene.applyLoads(simulatedTime, options);
                last = scene.world.step(h, options.solver);
                maxResidual = std::max(maxResidual, last.maxResidual);
                maxContacts = std::max(maxContacts, last.activeContacts);
                maxCandidates = std::max(maxCandidates, last.candidateContacts);
                maxMeshContacts = std::max(maxMeshContacts, last.activeMeshContacts);
                maxSphereContacts = std::max(maxSphereContacts, last.activeSphereContacts);
                minJacobian = std::min(minJacobian, scene.world.minimumJacobian());
                for (auto p : scene.world.positions()) lowestY = std::min(lowestY, p.y);
                regularized += last.regularizedBlocks;
                backtracked += last.backtrackedBlocks;
                stalled += last.stalledBlocks;
            }
        }
        const double elapsed = std::chrono::duration<double, std::milli>(Clock::now()-start).count();
        const auto tetCount = std::ranges::count_if(scene.world.elements(), [](const auto& element) {
            return std::holds_alternative<TetElement>(element);
        });

        std::cout << std::setprecision(9)
                  << "scene=" << sceneName(options.scene) << " vertices=" << scene.world.positions().size()
                  << " tets=" << tetCount << " surface_triangles=" << scene.world.triangles().size()
                  << " frames=" << frames << " substeps=" << options.substeps << " h_s=" << h
                  << " sweep_limit=" << options.solver.iterations << '\n'
                  << "mean_ms_per_substep=" << elapsed/steps << " mean_ms_per_frame=" << elapsed/frames
                  << " max_candidates=" << maxCandidates << " max_active_contacts=" << maxContacts
                  << " peak_mesh_contacts=" << maxMeshContacts << " peak_sphere_contacts=" << maxSphereContacts
                  << " final_residual_N=" << last.maxResidual << " peak_residual_N=" << maxResidual << '\n'
                  << "space_min_y_m=" << lowestY << " min_tet_J=" << minJacobian
                  << " final_elastic_energy_J=" << scene.world.elasticEnergy() << '\n'
                  << "last_initial_objective_J=" << last.initialObjective << " last_final_objective_J=" << last.finalObjective
                  << " regularized_blocks=" << regularized << " backtracked_blocks=" << backtracked
                  << " stalled_blocks=" << stalled << '\n';
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
