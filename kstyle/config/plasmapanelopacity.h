// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <optional>

namespace Darkly
{
inline constexpr int defaultPanelOpacity = 90;
inline constexpr int defaultPopupOpacity = 100;

struct PlasmaBackgroundOpacities
{
    int panel = defaultPanelOpacity;
    int popup = defaultPopupOpacity;
    bool operator==(const PlasmaBackgroundOpacities &) const = default;
};

std::optional<PlasmaBackgroundOpacities> plasmaBackgroundOpacities();
bool applyPlasmaBackgroundOpacities(PlasmaBackgroundOpacities opacities);
void refreshPlasmaPanelStyle();
}
