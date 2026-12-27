// SPDX-License-Identifier: GPL-2.0-or-later

import QtQuick
import org.kde.kirigami as Kirigami

Binding {
    id: fill
    required property QtObject popup
    property Item surface

    Component.onCompleted: surface = popup?.background ?? null
    required property real fraction

    when: fraction < 1 && surface instanceof Kirigami.ShadowedRectangle
    target: surface
    property: "color"
    value: surface && Qt.alpha(surface.Kirigami.Theme.backgroundColor,
                              surface.Kirigami.Theme.backgroundColor.a * fraction)
}
