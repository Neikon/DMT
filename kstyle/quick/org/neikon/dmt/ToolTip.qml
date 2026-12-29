// SPDX-License-Identifier: GPL-2.0-or-later

import org.kde.desktop as Desktop

Desktop.ToolTip {
    id: control

    PopupFill {
        popup: control
        fraction: Opacity.menu
    }
}
