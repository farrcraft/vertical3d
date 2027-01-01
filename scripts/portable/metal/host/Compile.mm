/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

// Compiles one Metal text on the device's own compiler and prints its errors. The script uses it
// where the command-line compiler is not installed.

#include <scripts/portable/metal/host/Device.h>

#include <cstdio>
#include <cstring>

int main(int argc, char ** argv) {
    @autoreleasepool {
        if (argc < 4) {
            std::printf("usage: compile <text> <language> <precise|fast>\n");
            return 2;
        }
        const v3d::trial::Device device = v3d::trial::Device::open();
        if (!device.good()) {
            return 1;
        }
        return device.library({ argv[1], argv[2], std::strcmp(argv[3], "fast") == 0 }) == nil ? 1 : 0;
    }
}
