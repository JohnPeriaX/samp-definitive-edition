#pragma once

#include <cstdint>

namespace sampde::radar::detail {

template <typename Icons, typename Remove, typename Make, typename Supported>
void update_icons(Icons& icons, std::uint64_t now, std::uint64_t& next_retry,
                  Remove remove, Make make, Supported supported) {
    for (auto& icon : icons) {
        if (icon.dirty) remove(icon.blip);
    }
    if (now >= next_retry) {
        next_retry = now + 1000;
        for (auto& icon : icons) {
            if (icon.dirty || !icon.want || icon.blip >= 0 || !supported(icon)) continue;
            make(icon);
            if (icon.blip < 0) break;
        }
    }
    for (auto& icon : icons) {
        if (!icon.dirty) continue;
        icon.dirty = false;
        if (icon.want) make(icon);
    }
}

}  // namespace sampde::radar::detail
