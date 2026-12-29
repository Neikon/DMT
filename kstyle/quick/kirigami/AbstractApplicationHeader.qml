// SPDX-License-Identifier: GPL-2.0-or-later

import QtQuick
import org.kde.kirigami as Kirigami
import org.neikon.dmt as Dmt
import "../org.kde.desktop" as Desktop

Desktop.AbstractApplicationHeader {
    id: header

    property Rectangle surface
    readonly property Window hostWindow: header.Window.window
    readonly property bool windowActive: hostWindow?.active ?? true
    readonly property real surfaceOpacity: !windowActive && Dmt.Opacity.opaqueInactive ? 1 : Dmt.Opacity.toolbar

    Kirigami.Theme.colorSet: Kirigami.Theme.Window
    Kirigami.Theme.colorGroup: windowActive || Dmt.Opacity.matchInactiveTitleBar
        ? Kirigami.Theme.Active : Kirigami.Theme.Inactive
    Component.onCompleted: surface = background instanceof Rectangle ? background : null

    Binding {
        target: header.surface
        property: "color"
        when: header.surface !== null
        value: header.surface
            ? Qt.alpha(header.hostWindow?.dmtWindowSurfaceColor ?? header.surface.Kirigami.Theme.backgroundColor,
                       header.surfaceOpacity) : "transparent"
    }

    Binding {
        target: header.surface?.children.find(child => child instanceof Kirigami.Separator) ?? null
        property: "opacity"
        when: target !== null
        value: Dmt.Opacity.toolbarSeparator ? header.surfaceOpacity : 0
    }
}
