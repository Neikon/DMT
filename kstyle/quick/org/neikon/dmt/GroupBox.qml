// SPDX-License-Identifier: GPL-2.0-or-later

import QtQuick
import org.kde.desktop as Desktop
import org.kde.kirigami as Kirigami

Desktop.GroupBox {
    id: control

    Binding {
        property Rectangle surface
        Component.onCompleted: surface = control.background instanceof Rectangle ? control.background : null
        target: surface?.border
        property: "color"
        when: surface !== null && Opacity.views < 1
        value: {
            if (!surface) return "transparent"
            const theme = surface.Kirigami.Theme
            const edge = Kirigami.ColorUtils.linearInterpolation(theme.backgroundColor, theme.textColor, theme.frameContrast)
            return Qt.alpha(edge, edge.a * Opacity.views)
        }
    }
}
