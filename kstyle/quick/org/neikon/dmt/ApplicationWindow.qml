// SPDX-License-Identifier: GPL-2.0-or-later

import QtCore
import QtQuick
import QtQuick.Templates as T

T.ApplicationWindow {
    id: window

    readonly property real dmtBackgroundOpacity: {
        const percent = Number(settings.value("QtWindowOpacity", 100))
        return isFinite(percent) ? Math.min(100, Math.max(0, percent)) / 100 : 1
    }

    color: {
        const base = palette.window
        return Qt.rgba(base.r, base.g, base.b, Math.min(base.a, dmtBackgroundOpacity))
    }

    Settings {
        id: settings
        category: "Style"
        location: StandardPaths.writableLocation(StandardPaths.ConfigLocation).toString() + "/dmtrc"
    }
}
