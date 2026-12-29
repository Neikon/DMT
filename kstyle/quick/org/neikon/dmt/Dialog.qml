// SPDX-License-Identifier: GPL-2.0-or-later

import org.kde.desktop as Desktop

Desktop.Dialog {
    id: control

    PopupFill {
        popup: control
        fraction: Opacity.window
        backdropBlur: Opacity.popupBackdropBlur
    }
}
