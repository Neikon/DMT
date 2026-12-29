// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <KColorUtils>
#include <QColor>

namespace Darkly
{
inline QColor tintSurface(const QColor &base, const QColor &accent)
{
    return base.alpha() == 255 ? KColorUtils::mix(base, accent, 0.035) : base;
}
}
