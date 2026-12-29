// SPDX-License-Identifier: GPL-2.0-or-later

import QtQuick
import org.kde.desktop as Desktop
import org.kde.desktop.private as Private
import org.kde.kirigami as Kirigami

Desktop.Switch {
    id: switchControl

    readonly property Item surface: switchControl.indicator

    // Declarative default only: an app-supplied `indicator` overrides this
    // Loader, as it did before the QuickSwitchStyle setting existed.
    // Position the Loader using the geometry of the selected variant.
    indicator: Loader {
        x: if (Opacity.quickSwitchStyle ? switchControl.text
                                        : switchControl.contentItem !== null && switchControl.contentItem.width > 0) {
               return switchControl.mirrored ? switchControl.width - width - switchControl.rightPadding : switchControl.leftPadding
           } else {
               return switchControl.leftPadding + (switchControl.availableWidth - width) / 2
           }
        y: if (switchControl.contentItem !== null
               && (switchControl.contentItem instanceof Text || switchControl.contentItem instanceof TextEdit)
               && switchControl.contentItem.lineCount > 1) {
               return switchControl.topPadding
           } else {
               return switchControl.topPadding + Math.round((switchControl.availableHeight - height) / 2)
           }

        sourceComponent: Opacity.quickSwitchStyle ? dmtIndicator : stockIndicator

        // Wide pill track with an inset circular thumb, contained in both
        // states. The text test matters: contentItem keeps a width with
        // empty text, so the stock geometry above uses it only when the
        // DMT design is disabled.
        Component {
            id: dmtIndicator

            Item {
                implicitWidth: implicitHeight * 2.5
                implicitHeight: Kirigami.Units.gridUnit
                layer.enabled: switchControl.opacity < 1.0

                Kirigami.Theme.colorSet: Kirigami.Theme.Button
                Kirigami.Theme.inherit: false

                readonly property real thumbMargin: Math.max(2, Math.round(height * 0.12))
                readonly property color frameEdgeColor: Kirigami.ColorUtils.linearInterpolation(
                                                            Kirigami.Theme.backgroundColor, Kirigami.Theme.textColor,
                                                            Kirigami.Theme.frameContrast)
                // Off track: background tinted slightly toward the text color.
                readonly property color offTrackColor: Qt.tint(Kirigami.Theme.textColor,
                                                               Qt.alpha(Kirigami.Theme.backgroundColor, 0.9))
                readonly property color trackColor: !switchControl.enabled
                    ? Kirigami.ColorUtils.linearInterpolation(switchControl.checked ? Kirigami.Theme.highlightColor : offTrackColor,
                                                                    Kirigami.Theme.backgroundColor, 0.4)
                    : switchControl.checked ? Kirigami.Theme.highlightColor : offTrackColor
                // Focus gets a thicker, contrasting outline even when the
                // checked/hovered track already uses the accent color.
                readonly property color trackBorderColor: switchControl.visualFocus
                    ? (switchControl.checked ? Kirigami.Theme.highlightedTextColor : Kirigami.Theme.highlightColor)
                    : (switchControl.checked || switchControl.hovered ? Kirigami.Theme.highlightColor : frameEdgeColor)
                // High-contrast thumb roles: text on the off track, the text
                // color meant for the accent on the on track.
                readonly property color thumbColor: !switchControl.enabled
                    ? Kirigami.ColorUtils.linearInterpolation(switchControl.checked ? Kirigami.Theme.highlightedTextColor
                                                                                     : Kirigami.Theme.textColor,
                                                                    Kirigami.Theme.backgroundColor, 0.4)
                    : switchControl.checked ? Kirigami.Theme.highlightedTextColor : Kirigami.Theme.textColor
                readonly property color thumbBorderColor: switchControl.hovered || switchControl.visualFocus
                    ? Kirigami.Theme.hoverColor : frameEdgeColor

                Rectangle {
                    id: track
                    anchors.fill: parent
                    radius: height / 2
                    color: parent.trackColor
                    border.width: switchControl.visualFocus ? 2 : 1
                    border.color: parent.trackBorderColor
                }

                Rectangle {
                    id: thumb
                    // visualPosition is already mirrored, so this travels from
                    // the leading inset to the trailing inset in both directions.
                    x: parent.thumbMargin + switchControl.visualPosition
                       * (parent.width - width - 2 * parent.thumbMargin)
                    y: (parent.height - height) / 2
                    width: parent.height - 2 * parent.thumbMargin
                    height: width
                    radius: width / 2
                    color: parent.thumbColor
                    border.width: 1
                    border.color: parent.thumbBorderColor

                    Behavior on x {
                        enabled: !switchControl.pressed && Kirigami.Units.shortDuration > 0
                        SmoothedAnimation {
                            duration: Kirigami.Units.shortDuration
                        }
                    }
                }
            }
        }

        Component {
            id: stockIndicator

            Private.SwitchIndicator {
                control: switchControl
            }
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
