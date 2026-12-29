// SPDX-License-Identifier: GPL-2.0-or-later

import QtQuick
import QtQuick.Templates as T

T.ApplicationWindow {
    id: window

    readonly property real dmtBackgroundOpacity: Opacity.window
    readonly property bool translucentMenuBar: Opacity.menuBar < 1 && (menuBar?.dmtPaintsMenuSurface ?? false)
    readonly property bool translucentToolbar: Opacity.toolbar < 1
    readonly property bool paintWindowFill: dmtBackgroundOpacity < 1 || translucentMenuBar || translucentToolbar
    readonly property color dmtWindowSurfaceColor: active || Opacity.matchInactiveTitleBar
        ? palette.active.window : palette.inactive.window

    color: paintWindowFill ? "transparent" : dmtWindowSurfaceColor

    background: Rectangle {
        visible: window.paintWindowFill
        // Paint the window fill as an item so the scene graph premultiplies it.
        // Leave the bar areas free so their opacity is independent of the window.
        readonly property real menuBarHeight: window.menuBar?.visible ? window.menuBar.height : 0
        readonly property real headerHeight: window.header?.visible && window.header["dmtPaintsToolbarSurface"]
            ? window.header.height : 0
        readonly property real pageToolbarHeight: window["pageStack"]?.globalToolBar?.height ?? 0
        readonly property real footerHeight: window.footer?.visible && window.footer["dmtPaintsToolbarSurface"]
            ? window.footer.height : 0
        y: window.translucentToolbar && headerHeight + pageToolbarHeight > 0
            ? menuBarHeight + headerHeight + pageToolbarHeight : window.translucentMenuBar ? menuBarHeight : 0
        height: Math.max(0, window.height - y - (window.translucentToolbar ? footerHeight : 0))
        color: Qt.alpha(window.dmtWindowSurfaceColor, Math.min(window.dmtWindowSurfaceColor.a, window.dmtBackgroundOpacity))
    }
}
