#pragma once
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <string>

namespace util {
    inline std::string lowerExt(const std::filesystem::path& p) {
        std::string e = p.extension().string();
        std::transform(e.begin(), e.end(), e.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return e;
    }
    inline bool isImageFile(const std::filesystem::path& p) {
        const std::string e = lowerExt(p);
        return e == ".png" || e == ".jpg" || e == ".jpeg" || e == ".bmp" || e == ".gif";
    }
    inline bool isStillImage(const std::filesystem::path& p) {
        return isImageFile(p) && lowerExt(p) != ".gif";
    }
}
