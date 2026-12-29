// SPDX-License-Identifier: GPL-2.0-or-later

import QtQuick
import org.kde.desktop as Desktop
import org.kde.kirigami as Kirigami

Desktop.Page {
    id: page

    background: Rectangle {
        // A DMT window supplies the same fill beneath all of its standard pages.
        readonly property Window hostWindow: page.Window.window
        color: typeof hostWindow?.dmtBackgroundOpacity === "number"
            ? "transparent" : Kirigami.Theme.backgroundColor
    }
}
