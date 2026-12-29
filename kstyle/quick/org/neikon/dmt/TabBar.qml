// SPDX-License-Identifier: GPL-2.0-or-later

import QtQuick
import QtQuick.Templates as T
import org.kde.desktop as Desktop
import org.kde.qqc2desktopstyle.private as StylePrivate

Desktop.TabBar {
    id: bar

    // A standard TabBar has no relationship to its page container.
    property Item connectedPane: null
    readonly property Item selectedTab: currentItem
    readonly property bool dmtDrawsConnectedFrame: Opacity.connectedTabs
        && connectedPane !== null && connectedPane.parent === parent
        && connectedPane.visible && connectedPane.width > 4 && connectedPane.height > 4
        && selectedTab !== null && selectedTab.visible

    StylePrivate.StyleItem {
        id: frame
        parent: bar
        z: -1
        visible: bar.dmtDrawsConnectedFrame
        control: bar
        elementType: "tabframe"
        paintMargins: 0

        x: bar.connectedPane ? bar.connectedPane.x - bar.x : 0
        y: bar.connectedPane && bar.position === T.TabBar.Footer ? bar.connectedPane.y - bar.y : 0
        width: bar.connectedPane?.width ?? 0
        height: !bar.connectedPane ? 0 : bar.position === T.TabBar.Footer
            ? bar.height - y : bar.connectedPane.y + bar.connectedPane.height - bar.y

        readonly property rect dmtConnectedPaneRect: visible
            ? Qt.rect(0, bar.connectedPane.y - bar.y - y, width, bar.connectedPane.height)
            : Qt.rect(0, 0, 0, 0)
        readonly property rect dmtConnectedTabRect: {
            if (!visible || !bar.selectedTab)
                return Qt.rect(0, 0, 0, 0)
            const tab = bar.selectedTab
            // A scrolled TabBar must update the outline with its selected item.
            const list = bar.contentItem
            return Qt.rect(tab.x + list.x - (list.contentX ?? 0) - frame.x,
                           tab.y + list.y - frame.y, tab.width, tab.height)
        }
        readonly property bool dmtConnectedFooter: bar.position === T.TabBar.Footer
        properties: ({ "orientation": dmtConnectedFooter ? "Bottom" : "Top", "dmtPane": dmtConnectedPaneRect, "dmtTab": dmtConnectedTabRect,
                       "dmtFooter": dmtConnectedFooter })
    }
}
