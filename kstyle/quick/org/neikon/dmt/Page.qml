// SPDX-License-Identifier: GPL-2.0-or-later

import QtQuick
import org.kde.desktop as Desktop
import org.kde.kirigami as Kirigami

Desktop.Page {
    id: page

    background: Rectangle {
        // The window already supplies the translucent fill beneath a standard page.
        readonly property Window hostWindow: page.Window.window
        color: hostWindow && (hostWindow.dmtBackgroundOpacity ?? 1) < 1 && hostWindow.color.a < 1
            ? "transparent" : Kirigami.Theme.backgroundColor
    }
}
