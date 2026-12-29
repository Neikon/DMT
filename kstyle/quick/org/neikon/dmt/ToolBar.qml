// SPDX-License-Identifier: GPL-2.0-or-later

import QtQuick
import org.kde.desktop as Desktop
import org.kde.kirigami as Kirigami

Desktop.ToolBar {
    id: control

    property Rectangle surface
    readonly property bool dmtPaintsToolbarSurface: surface !== null
    readonly property Window hostWindow: control.Window.window
    readonly property bool windowActive: hostWindow?.active ?? true
    readonly property real surfaceOpacity: !windowActive && Opacity.opaqueInactive ? 1 : Opacity.toolbar

    Kirigami.Theme.colorSet: Kirigami.Theme.Window
    Kirigami.Theme.colorGroup: windowActive || Opacity.matchInactiveTitleBar
        ? Kirigami.Theme.Active : Kirigami.Theme.Inactive
    Component.onCompleted: surface = background instanceof Rectangle ? background : null

    Binding {
        target: control.surface
        property: "color"
        when: control.surface !== null
        value: control.surface
            ? Qt.alpha(control.hostWindow?.dmtWindowSurfaceColor ?? control.surface.Kirigami.Theme.backgroundColor,
                       control.surfaceOpacity) : "transparent"
    }

    Binding {
        target: control.surface?.children.find(child => child instanceof Kirigami.Separator) ?? null
        property: "opacity"
        when: target !== null
        value: Opacity.toolbarSeparator ? control.surfaceOpacity : 0
    }
}
