#include "generator.h"

#include "falling/debug/logger.h"

#include <exception>
#include <iostream>

using namespace falling;

int main(int argc, char** argv) {
    if (argc != 3) {
        std::cerr << "Usage: " << argv[0] << " <asset_dir> <output_dir>\n";
        return 1;
    }

    try {
        AssetHeaderGenerator::Generate(argv[1], argv[2]);
    } catch (const std::exception& e) {
        Logger::Error("asset_header_generator", e.what());
        return 1;
    }
    return 0;
}
