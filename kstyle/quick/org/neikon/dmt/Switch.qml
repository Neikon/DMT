// SPDX-License-Identifier: GPL-2.0-or-later

import QtQuick
import org.kde.desktop as Desktop

Desktop.Switch {
    id: control

    Binding {
        property Item surface
        Component.onCompleted: surface = control.indicator
        target: surface
        property: "opacity"
        when: surface !== null && Opacity.buttons < 1
        // Keep the switch position visible at the minimum background opacity.
        value: 0.35 + 0.65 * Opacity.buttons
    }
}
