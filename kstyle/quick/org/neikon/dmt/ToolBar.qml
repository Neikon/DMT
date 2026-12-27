// SPDX-License-Identifier: GPL-2.0-or-later

import QtQuick
import org.kde.desktop as Desktop
import org.kde.kirigami as Kirigami

Desktop.ToolBar {
    id: control

    Binding {
        property Rectangle surface
        Component.onCompleted: surface = control.background instanceof Rectangle ? control.background : null
        target: surface
        property: "color"
        when: surface !== null && Opacity.toolbar < 1
        value: surface && Qt.alpha(surface.Kirigami.Theme.backgroundColor, Opacity.toolbar)
    }
}
