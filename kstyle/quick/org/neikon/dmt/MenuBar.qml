// SPDX-License-Identifier: GPL-2.0-or-later

import QtQuick
import org.kde.desktop as Desktop
import org.kde.kirigami as Kirigami

Desktop.MenuBar {
    id: control

    readonly property Window hostWindow: control.Window.window
    readonly property bool windowActive: hostWindow?.active ?? true
    readonly property bool dmtPaintsMenuSurface: background === surface

    Kirigami.Theme.colorSet: Kirigami.Theme.Window
    Kirigami.Theme.colorGroup: windowActive || Opacity.matchInactiveTitleBar
        ? Kirigami.Theme.Active : Kirigami.Theme.Inactive

    background: Rectangle {
        id: surface
        color: Qt.alpha(control.hostWindow?.dmtWindowSurfaceColor ?? Kirigami.Theme.backgroundColor,
                        !control.windowActive && Opacity.opaqueInactive ? 1 : Opacity.menuBar)
    }
}
