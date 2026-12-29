// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <optional>

namespace Darkly
{
inline constexpr int defaultPanelOpacity = 90;
inline constexpr int defaultPopupOpacity = 100;
inline constexpr int defaultControlsOpacity = 100;

struct PlasmaBackgroundOpacities
{
    int panel = defaultPanelOpacity;
    int popup = defaultPopupOpacity;
    int controls = defaultControlsOpacity;
    bool operator==(const PlasmaBackgroundOpacities &) const = default;
};

std::optional<PlasmaBackgroundOpacities> plasmaBackgroundOpacities();
bool applyPlasmaBackgroundOpacities(PlasmaBackgroundOpacities opacities);
void refreshPlasmaPanelStyle();
}
