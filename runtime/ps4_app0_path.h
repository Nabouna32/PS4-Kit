// SPDX-License-Identifier: MIT
#pragma once

#include <string>
#include <utility>

namespace ps4kit::detail {

inline bool isApp0Path(const char* path) {
    return path && path[0] == '/' && path[1] == 'a' && path[2] == 'p' &&
           path[3] == 'p' && path[4] == '0' && (path[5] == '/' || path[5] == '\0');
}

inline bool isApp0Path(const std::string& path) {
    return isApp0Path(path.c_str());
}

inline bool app0RootFromExecutable(const std::string& executable, std::string& root) {
    constexpr char suffix[] = "/eboot.bin";
    constexpr size_t suffixLength = sizeof(suffix) - 1;
    if (executable.size() <= suffixLength ||
        executable.compare(executable.size() - suffixLength, suffixLength, suffix) != 0)
        return false;
    std::string candidate = executable.substr(0, executable.size() - suffixLength);
    if (candidate.empty() || candidate == "/")
        return false;
    root = std::move(candidate);
    return true;
}

inline bool mapApp0Path(std::string& path, const std::string& root) {
    if (!isApp0Path(path) || root.empty() || root == "/" || root == "/app0")
        return false;
    path = root + path.substr(5);
    return true;
}

}  // namespace ps4kit::detail
