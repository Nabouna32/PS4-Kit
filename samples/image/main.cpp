// SPDX-License-Identifier: MIT
#include "probe.h"

int main(int argc, char** argv) {
    return probe_image(argc > 1 ? argv[1] : "/app0/original-8.avif");
}
