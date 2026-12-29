// SPDX-License-Identifier: GPL-2.0-or-later

pragma Singleton

import QtCore
import QtQml

QtObject {
    readonly property real window: ready ? fraction("QtWindowOpacity", 100) : 1
    readonly property real menu: ready ? fraction("MenuOpacity", 90) : 1
    readonly property real menuBar: ready ? fraction("MenuBarOpacity", 90) : 1
    readonly property real toolbar: ready ? fraction("ToolBarOpacity", 90) : 1
    readonly property bool toolbarSeparator: ready && String(settings.value("ToolBarDrawSeparator", false)) === "true"
    readonly property bool opaqueInactive: ready && String(settings.value("OpaqueInactiveWindows", false)) === "true"
    readonly property bool matchInactiveTitleBar: ready && String(decorationSettings.value("MatchInactiveTitleBar", false)) === "true"
    readonly property real views: ready ? fraction("QtItemViewOpacity", 100) : 1
    readonly property real buttons: ready ? fraction("QtButtonOpacity", 100) : 1
    readonly property bool connectedTabs: ready && String(settings.value("TabBarConnectedStyle", false)) === "true"
    readonly property bool quickSwitchStyle: ready && String(settings.value("QuickSwitchStyle", true)) === "true"
    readonly property bool popupBackdropBlur: ready && String(settings.value("PopupBackdropBlur", false)) === "true"
    property bool ready: false

    Component.onCompleted: ready = true

    function fraction(key: string, fallback: int): real {
        const percent = Number(settings.value(key, fallback))
        return isFinite(percent) ? Math.min(100, Math.max(0, percent)) / 100 : fallback / 100
    }

    readonly property Settings settings: Settings {
        category: "Style"
        location: StandardPaths.writableLocation(StandardPaths.ConfigLocation).toString() + "/dmtrc"
    }

    readonly property Settings decorationSettings: Settings {
        category: "Windeco"
        location: settings.location
    }
}
