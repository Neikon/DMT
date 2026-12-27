// SPDX-License-Identifier: GPL-2.0-or-later

import QtQuick
import QtQuick.Templates as T

T.ApplicationWindow {
    id: window

    readonly property real dmtBackgroundOpacity: Opacity.window

    color: {
        const base = palette.window
        return Qt.rgba(base.r, base.g, base.b, Math.min(base.a, dmtBackgroundOpacity))
    }
}
