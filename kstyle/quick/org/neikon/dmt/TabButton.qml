// SPDX-License-Identifier: GPL-2.0-or-later

import QtQuick.Controls as QQC
import org.kde.desktop as Desktop

Desktop.TabButton {
    readonly property bool dmtFrameOwnsTabShape: QQC.TabBar.tabBar?.dmtDrawsConnectedFrame ?? false
}
