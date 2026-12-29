// SPDX-License-Identifier: GPL-2.0-or-later

import QtQuick
import QtQuick.Effects
import QtQuick.Templates as T
import org.kde.kirigami as Kirigami

QtObject {
    id: fill
    required property QtObject popup
    property bool backdropBlur: false
    property Item surface
    required property real fraction

    readonly property Item contentItem: surface ? surface.T.ApplicationWindow.contentItem : null
    readonly property bool inWindowPopup: "popupType" in popup && popup.popupType === T.Popup.Item
    readonly property bool backdropSupported: inWindowPopup && surface !== null && contentItem !== null
        && surface.Window.window !== null && surface.Window.window === contentItem.Window.window
    readonly property bool backdropActive: backdropBlur && fraction < 1
        && surface instanceof Kirigami.ShadowedRectangle && backdropSupported && !!popup.opened

    Component.onCompleted: {
        surface = popup?.background ?? null
        if (surface !== null)
            backdropLoader.parent = surface
    }

    property Binding tint: Binding {
        target: surface
        property: "color"
        when: fraction < 1 && surface instanceof Kirigami.ShadowedRectangle
        value: surface && Qt.alpha(surface.Kirigami.Theme.backgroundColor,
                                   surface.Kirigami.Theme.backgroundColor.a * fraction)
    }

    property Loader backdropLoader: Loader {
        z: -1
        width: surface ? surface.width : 0
        height: surface ? surface.height : 0
        active: backdropActive
        sourceComponent: Component {
            Item {
                id: backdrop
                anchors.fill: parent
                property rect captureRect: Qt.rect(0, 0, 0, 0)

                function updateCapture() {
                    if (fill.surface === null || fill.contentItem === null)
                        return
                    const point = fill.surface.mapToItem(fill.contentItem, 0, 0)
                    captureRect = Qt.rect(point.x, point.y, fill.surface.width, fill.surface.height)
                }

                Component.onCompleted: updateCapture()

                ShaderEffectSource {
                    id: capture
                    sourceItem: fill.contentItem
                    live: true
                    sourceRect: backdrop.captureRect
                    visible: false
                }

                Rectangle {
                    id: roundedMask
                    anchors.fill: parent
                    radius: fill.surface ? fill.surface.radius : 0
                    color: "white"
                    layer.enabled: true
                    visible: false
                }

                MultiEffect {
                    anchors.fill: parent
                    source: capture
                    blurEnabled: true
                    blur: 0.75
                    blurMax: 16
                    autoPaddingEnabled: false
                    maskEnabled: true
                    maskSource: roundedMask
                }

                Connections {
                    target: fill.surface ? fill.surface.parent : null
                    function onXChanged() { backdrop.updateCapture() }
                    function onYChanged() { backdrop.updateCapture() }
                }
            }
        }
    }
}
