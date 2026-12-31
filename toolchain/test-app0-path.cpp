// SPDX-License-Identifier: MIT
#include <cstdio>
#include <string>

#include "../runtime/ps4_app0_path.h"

namespace {
int expect(const char* label, std::string path, const std::string& root,
           const char* expected, bool changed) {
    const bool actual = ps4kit::detail::mapApp0Path(path, root);
    if (actual != changed || path != expected) {
        std::fprintf(stderr, "%s: changed=%d path=%s expected_changed=%d expected_path=%s\n",
                     label, actual, path.c_str(), changed, expected);
        return 1;
    }
    return 0;
}
}

int main() {
    const std::string root = "/mnt/sandbox/pfsmnt/TITLE-app0-patch12-union";
    std::string detected;
    if (!ps4kit::detail::app0RootFromExecutable(
            "/mnt/sandbox/pfsmnt/TITLE-app0-patch12-union/eboot.bin", detected) ||
        detected != root ||
        !ps4kit::detail::app0RootFromExecutable("/app0/eboot.bin", detected) ||
        detected != "/app0" ||
        ps4kit::detail::app0RootFromExecutable("/app0/other.bin", detected) ||
        ps4kit::detail::app0RootFromExecutable("/eboot.bin", detected)) {
        std::fprintf(stderr, "process executable path root detection failed\n");
        return 1;
    }
    return expect("root", "/app0", root, root.c_str(), true) |
           expect("resource", "/app0/share/skins2/fonts/FreeSans.ttf", root,
                  "/mnt/sandbox/pfsmnt/TITLE-app0-patch12-union/share/skins2/fonts/FreeSans.ttf", true) |
           expect("same-prefix", "/app0-old/file", root, "/app0-old/file", false) |
           expect("prefix-extension", "/app0x/file", root, "/app0x/file", false) |
           expect("other-root", "/data/VLC/file", root, "/data/VLC/file", false) |
           expect("logical-root", "/app0/share/file", "/app0", "/app0/share/file", false) |
           expect("unknown-root", "/app0/share/file", "", "/app0/share/file", false) |
           expect("system-root", "/app0/share/file", "/", "/app0/share/file", false);
}
