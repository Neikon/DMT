// SPDX-License-Identifier: GPL-2.0-or-later

import org.kde.desktop as Desktop

Desktop.ComboBox {
    id: control

    PopupFill {
        popup: control.popup
        fraction: Opacity.menu
        backdropBlur: Opacity.popupBackdropBlur
    }
}
