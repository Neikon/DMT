// SPDX-License-Identifier: GPL-2.0-or-later

import QtQuick
import org.kde.desktop as Desktop
import org.kde.kirigami as Kirigami

Desktop.ToolBar {
    id: control

    property Rectangle surface
    Component.onCompleted: surface = background instanceof Rectangle ? background : null

    Binding {
        target: control.surface
        property: "color"
        when: control.surface !== null && Opacity.toolbar < 1
        value: control.surface && Qt.alpha(control.surface.Kirigami.Theme.backgroundColor, Opacity.toolbar)
    }

    Binding {
        target: control.surface?.children.find(child => child instanceof Kirigami.Separator) ?? null
        property: "opacity"
        when: target !== null && Opacity.toolbar < 1
        value: Opacity.toolbar
    }
}
