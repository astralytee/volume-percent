#include "VolumeValueLogic.hpp"

#include <cassert>
#include <iostream>
#include <limits>
#include <string>

int main() {
    using namespace nvc;

    // 1. Boundaries: 0% and 100%
    assert(percentFromVolume(0.0f) == 0);
    assert(percentFromVolume(1.0f) == 100);
    assert(percentFromVolume(-0.5f) == 0);
    assert(percentFromVolume(1.5f) == 100);
    assert(percentFromVolume(std::numeric_limits<float>::quiet_NaN()) == 0);
    assert(percentFromVolume(std::numeric_limits<float>::infinity()) == 0);

    // 2. Round-trip 0..100
    for (int p = 0; p <= 100; ++p) {
        float v = volumeFromPercent(p);
        assert(percentFromVolume(v) == p);
    }

    // 3. Valid 1-, 2-, and 3-digit inputs
    assert(parseAndClampVolumeInput("0") == 0);
    assert(parseAndClampVolumeInput("5") == 5);
    assert(parseAndClampVolumeInput("75") == 75);
    assert(parseAndClampVolumeInput("100") == 100);
    assert(parseAndClampVolumeInput("007") == 7);
    assert(parseAndClampVolumeInput("000") == 0);

    // 4. Out-of-range clamping
    assert(parseAndClampVolumeInput("-1") == 0);
    assert(parseAndClampVolumeInput("-100") == 0);
    assert(parseAndClampVolumeInput("-0") == 0);
    assert(parseAndClampVolumeInput("101") == 100);
    assert(parseAndClampVolumeInput("150") == 100);
    assert(parseAndClampVolumeInput("999") == 100);
    assert(parseAndClampVolumeInput("999999999999") == 100);

    // 5. Invalid inputs rejected
    assert(!parseAndClampVolumeInput("").has_value());
    assert(!parseAndClampVolumeInput("-").has_value());
    assert(!parseAndClampVolumeInput("--").has_value());
    assert(!parseAndClampVolumeInput("5-0").has_value());
    assert(!parseAndClampVolumeInput("abc").has_value());
    assert(!parseAndClampVolumeInput("75%").has_value());
    assert(!parseAndClampVolumeInput("12.5").has_value());
    assert(!parseAndClampVolumeInput(" 50").has_value());
    assert(!parseAndClampVolumeInput("+50").has_value());

    // 6. Filter string sanity
    for (char c = '0'; c <= '9'; ++c) {
        assert(kVolumeInputFilter.find(c) != std::string_view::npos);
    }
    assert(kVolumeInputFilter.find('-') != std::string_view::npos);
    assert(kVolumeInputFilter.find('a') == std::string_view::npos);
    assert(kVolumeInputFilter.find('%') == std::string_view::npos);
    assert(kVolumeInputFilter.find('.') == std::string_view::npos);

    // 7. Formatting
    assert(formatVolumePercent("Music", 0) == "Music: 0%");
    assert(formatVolumePercent("Music", 75) == "Music: 75%");
    assert(formatVolumePercent("SFX", 100) == "SFX: 100%");
    assert(formatVolumePercent("SFX", 150) == "SFX: 100%");
    assert(formatVolumePercent("Music", -5) == "Music: 0%");

    std::cout << "All VolumeValueLogic unit tests passed!\n";
    return 0;
}
