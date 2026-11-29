# vulkan_fun

## Build and run in Visual Studio 2026

1. In Visual Studio Installer, import the repository's `.vsconfig` into Visual Studio 2026. It selects the C++ desktop workload, x64 compiler, CMake tools, and Windows SDK. [Import an installation configuration](https://learn.microsoft.com/en-us/visualstudio/install/import-export-installation-configurations)
2. Install the Windows x64 Vulkan SDK (1.4 or newer), including the Khronos validation layer for Debug builds. Use a graphics driver with Vulkan 1.4 support. Restart Visual Studio after installing the SDK so it can pick up `VULKAN_SDK`. [LunarG Vulkan SDK](https://vulkan.lunarg.com/sdk/home)
3. In Visual Studio, choose **File → Open → Folder** and select the cloned repository. Select **Windows x64 Debug** or **Windows x64 Release**. On first configure, CMake downloads GLFW 3.4 from GitHub if it cannot find a local GLFW package. [CMake projects in Visual Studio](https://learn.microsoft.com/en-us/cpp/build/cmake-projects-in-visual-studio)
4. Select **vulkan.exe** as the startup item and press **F5**. The build places `shaders/slang.spv` next to the executable under `out/build/<preset>/`. It recompiles the shader if it finds `slangc` and uses the checked-in SPIR-V otherwise.

### Build from the terminal

Open **x64 Native Tools Command Prompt for VS 2026**, then change to the repository root.

```bat
cmake --preset windows-x64-debug
cmake --build --preset windows-x64-debug
cd out\build\windows-x64-debug
vulkan.exe
```
