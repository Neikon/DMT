// SPDX-License-Identifier: GPL-2.0-or-later

import QtQuick
import org.kde.kirigami as Kirigami
import org.neikon.dmt as Dmt
import "../org.kde.desktop" as Desktop

Desktop.AbstractApplicationHeader {
    id: header

    property Rectangle surface
    Component.onCompleted: surface = background instanceof Rectangle ? background : null

    Binding {
        target: header.surface
        property: "color"
        when: header.surface !== null && Dmt.Opacity.toolbar < 1
        value: header.surface && Qt.alpha(header.surface.Kirigami.Theme.backgroundColor, Dmt.Opacity.toolbar)
    }

    Binding {
        target: header.surface?.children.find(child => child instanceof Kirigami.Separator) ?? null
        property: "opacity"
        when: target !== null && Dmt.Opacity.toolbar < 1
        value: Dmt.Opacity.toolbar
    }
}
