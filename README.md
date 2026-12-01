# vulkan_fun

A C++20 finite element simulator with an interactive Vulkan viewer. The CPU solver uses implicit Euler and Vertex Block Descent for elastic solids, cloth, and compliant frictional contact. Vulkan compute can expand simulated surfaces directly into the vertex buffers used for drawing. [Method and verification](docs/PHYSICS_ENGINE.md)

## Build in Visual Studio 2026

1. Import `.vsconfig` into Visual Studio Installer for the C++ desktop workload and CMake tools. Install the Windows x64 Vulkan SDK 1.4 or newer and a Vulkan 1.4 graphics driver. Include the Khronos validation layer for Debug verification, then restart Visual Studio. [Visual Studio configuration](https://learn.microsoft.com/en-us/visualstudio/install/import-export-installation-configurations) · [Vulkan SDK](https://vulkan.lunarg.com/sdk/home)
2. Choose **File → Open → Folder**, open the repository, and select **Windows x64 Release** for interactive simulation or **Windows x64 Debug** for validation. CMake uses a compatible local GLFW package if present and can download the pinned GLFW 3.4 release at configure time. Existing x64 installations under `External_Libraries/GLFW` and `External_Libraries/Vulkan` are also supported.
3. Select **vulkan.exe** and press **F5**. Start with the cube, then select another scene with **1–6**. **Space** pauses, **R** resets, and **Esc** closes the viewer.

CMake stages shaders beside the executable. It builds them from Slang when `slangc` is available and otherwise stages the checked-in SPIR-V. In a terminal, launch the viewer from the build directory.

```bat
cmake --preset windows-x64-release
cmake --build --preset windows-x64-release
ctest --test-dir out/build/windows-x64-release --output-on-failure
cd out\build\windows-x64-release
vulkan.exe --scene drape
```

The older `vulkan.vcxproj` uses the v143 toolset and takes library paths from `GLFW_ROOT` and `VULKAN_SDK`, with `External_Libraries` as a fallback. The CMake presets configure the viewer, the headless executable, and the tests together.

## Scenes

| Key | `--scene` | What runs |
| --- | --- | --- |
| 1 | `cube` | Tetrahedral cube falling onto a plane |
| 2 | `cloth` | Cloth suspended by two pins |
| 3 | `drape` | Cloth landing on and draping around a sphere |
| 4 | `compression` | Soft block deforming against a sphere and floor |
| 5 | `stack` | Three deformable solids colliding and stacking |
| 6 | `mixed` | Cloth falling onto a deformable block |

`vulkan --scene cloth --moving-pins --wind 1.2` animates the pinned corners and applies wind. `--help` lists timestep, solver, material, and contact parameters. `--cpu-mesh` uses CPU mesh expansion, `--verify-gpu --frames 60` checks the compute output against it, and `--triangle` opens the original Vulkan triangle.

## Run the simulator without Vulkan

Use CMake 3.30.4+, Ninja, and a C++20 compiler.

```sh
cmake -S . -B out/cpu -G Ninja -DCMAKE_BUILD_TYPE=Release -DVULKAN_FUN_BUILD_VIEWER=OFF
cmake --build out/cpu
ctest --test-dir out/cpu --output-on-failure
./out/cpu/fem_demo --scene stack --frames 180 --substeps 2 --iterations 12
```

On Windows, run `out\cpu\fem_demo.exe` from the x64 Developer Command Prompt. The headless executable reports solver residuals, contact counts, minimum tetrahedral Jacobian, and wall-clock timing. [Method, shader verification, and measured results](docs/PHYSICS_ENGINE.md)
