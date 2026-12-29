// SPDX-License-Identifier: GPL-2.0-or-later

import QtQuick
import org.kde.desktop as Desktop
import org.kde.kirigami as Kirigami

Desktop.Switch {
    id: control

    // The inherited Desktop.Switch indicator, captured before any DMT
    // replacement so the stock design can be restored untouched.
    property Item stockIndicator: null
    property Item installedIndicator: null
    readonly property Item surface: control.indicator

    // Wide pill track with an inset circular thumb, contained in both
    // states. Geometry mirrors the upstream Desktop.Switch indicator:
    // leading side of the label (right side when mirrored), centered
    // when there is no text, top-aligned for multiline labels. The
    // text test matters: contentItem keeps a width with empty text.
    Component {
        id: dmtIndicator

        Item {
            implicitWidth: implicitHeight * 2.5
            implicitHeight: Kirigami.Units.gridUnit
            layer.enabled: control.opacity < 1.0

            x: if (control.text) {
                   return control.mirrored ? control.width - width - control.rightPadding : control.leftPadding
               } else {
                   return control.leftPadding + (control.availableWidth - width) / 2
               }
            y: if (control.contentItem !== null
                   && (control.contentItem instanceof Text || control.contentItem instanceof TextEdit)
                   && control.contentItem.lineCount > 1) {
                   return control.topPadding
               } else {
                   return control.topPadding + Math.round((control.availableHeight - height) / 2)
               }

            Kirigami.Theme.colorSet: Kirigami.Theme.Button
            Kirigami.Theme.inherit: false

            readonly property real thumbMargin: Math.max(2, Math.round(height * 0.12))
            readonly property color frameEdgeColor: Kirigami.ColorUtils.linearInterpolation(
                                                        Kirigami.Theme.backgroundColor, Kirigami.Theme.textColor,
                                                        Kirigami.Theme.frameContrast)
            // Off track: background tinted slightly toward the text color.
            readonly property color offTrackColor: Qt.tint(Kirigami.Theme.textColor,
                                                           Qt.alpha(Kirigami.Theme.backgroundColor, 0.9))
            readonly property color trackColor: !control.enabled
                ? Kirigami.ColorUtils.linearInterpolation(control.checked ? Kirigami.Theme.highlightColor : offTrackColor,
                                                          Kirigami.Theme.backgroundColor, 0.4)
                : control.checked ? Kirigami.Theme.highlightColor : offTrackColor
            // Focus gets a thicker, contrasting outline even when the
            // checked/hovered track already uses the accent color.
            readonly property color trackBorderColor: control.visualFocus
                ? (control.checked ? Kirigami.Theme.highlightedTextColor : Kirigami.Theme.highlightColor)
                : (control.checked || control.hovered ? Kirigami.Theme.highlightColor : frameEdgeColor)
            // High-contrast thumb roles: text on the off track, the text
            // color meant for the accent on the on track.
            readonly property color thumbColor: !control.enabled
                ? Kirigami.ColorUtils.linearInterpolation(control.checked ? Kirigami.Theme.highlightedTextColor
                                                                           : Kirigami.Theme.textColor,
                                                          Kirigami.Theme.backgroundColor, 0.4)
                : control.checked ? Kirigami.Theme.highlightedTextColor : Kirigami.Theme.textColor
            readonly property color thumbBorderColor: control.hovered || control.visualFocus
                ? Kirigami.Theme.hoverColor : frameEdgeColor

            Rectangle {
                id: track
                anchors.fill: parent
                radius: height / 2
                color: parent.trackColor
                border.width: control.visualFocus ? 2 : 1
                border.color: parent.trackBorderColor
            }

            Rectangle {
                id: thumb
                // visualPosition is already mirrored, so this travels from
                // the leading inset to the trailing inset in both directions.
                x: parent.thumbMargin + control.visualPosition
                   * (parent.width - width - 2 * parent.thumbMargin)
                y: (parent.height - height) / 2
                width: parent.height - 2 * parent.thumbMargin
                height: width
                radius: width / 2
                color: parent.thumbColor
                border.width: 1
                border.color: parent.thumbBorderColor

                Behavior on x {
                    enabled: !control.pressed && Kirigami.Units.shortDuration > 0
                    SmoothedAnimation {
                        duration: Kirigami.Units.shortDuration
                    }
                }
            }
        }
    }

    function applyIndicator() {
        if (stockIndicator === null && control.indicator !== null)
            stockIndicator = control.indicator

        if (Opacity.quickSwitchStyle) {
            if (installedIndicator !== null && control.indicator === installedIndicator)
                return
            if (installedIndicator !== null) {
                installedIndicator.destroy()
                installedIndicator = null
            }
            const created = dmtIndicator.createObject(control)
            if (created !== null) {
                installedIndicator = created
                control.indicator = created
            }
        } else if (installedIndicator !== null) {
            const installed = installedIndicator
            installedIndicator = null
            control.indicator = stockIndicator
            installed.destroy()
        }
    }

    Component.onCompleted: applyIndicator()

    Connections {
        target: Opacity
        function onQuickSwitchStyleChanged() {
            applyIndicator()
        }
    }

    Binding {
        target: surface
        property: "opacity"
        when: surface !== null && Opacity.buttons < 1
        // Keep the switch position visible at the minimum background opacity.
        value: 0.35 + 0.65 * Opacity.buttons
    }
}
