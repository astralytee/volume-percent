#pragma once

#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <string_view>

namespace nvc {

inline constexpr std::string_view kVolumeInputFilter = "0123456789-";

inline int percentFromVolume(float volume) noexcept {
    if (!std::isfinite(volume)) {
        return 0;
    }
    float clamped = std::clamp(volume, 0.0f, 1.0f);
    return std::clamp(static_cast<int>(std::lround(clamped * 100.0f)), 0, 100);
}

inline float volumeFromPercent(int percent) noexcept {
    return static_cast<float>(std::clamp(percent, 0, 100)) / 100.0f;
}

inline std::optional<int> parseAndClampVolumeInput(std::string_view text) noexcept {
    if (text.empty()) {
        return std::nullopt;
    }

    bool negative = false;
    if (text.front() == '-') {
        negative = true;
        text.remove_prefix(1);
        if (text.empty()) {
            return std::nullopt;
        }
    }

    int acc = 0;
    for (char c : text) {
        if (c < '0' || c > '9') {
            return std::nullopt;
        }
        acc = std::min(1000, acc * 10 + (c - '0'));
    }

    if (negative && acc > 0) {
        return 0;
    }
    return std::clamp(acc, 0, 100);
}

inline std::string formatVolumePercent(std::string_view label, int percent) {
    int clamped = std::clamp(percent, 0, 100);
    std::string out;
    out.reserve(label.size() + 8);
    out.append(label);
    out.append(": ");
    out.append(std::to_string(clamped));
    out.push_back('%');
    return out;
}

} // namespace nvc
