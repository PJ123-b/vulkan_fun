#include "app.h"

int main(int argc, char* argv[]) {
    try {
        const auto options = physics::parseDemoOptions(argc, argv);
        if (options.help) {
            std::cout << physics::demoHelp();
            return EXIT_SUCCESS;
        }
        HelloTriangleApplication app(options);
        app.run();
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
