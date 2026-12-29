// SPDX-License-Identifier: GPL-2.0-or-later

import QtQuick
import org.kde.desktop as Desktop
import org.kde.desktop.private as Private
import org.kde.kirigami as Kirigami

Desktop.Switch {
    id: control

    readonly property Item surface: control.indicator

    // Declarative default only: an app-supplied `indicator` overrides this
    // Loader, as it did before the QuickSwitchStyle setting existed.
    // The Loader positions the loaded indicator with the geometry of the
    // selected variant; the loaded item itself fills the Loader.
    indicator: Loader {
        implicitWidth: item ? item.implicitWidth
                            : Kirigami.Units.gridUnit * (Opacity.quickSwitchStyle ? 2.5 : 2)
        implicitHeight: item ? item.implicitHeight : Kirigami.Units.gridUnit

        x: if (Opacity.quickSwitchStyle ? control.text
                                        : control.contentItem !== null && control.contentItem.width > 0) {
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

        sourceComponent: Opacity.quickSwitchStyle ? dmtIndicator : stockIndicator

        // Wide pill track with an inset circular thumb, contained in both
        // states. The text test matters: contentItem keeps a width with
        // empty text, so the stock geometry above uses it only when the
        // DMT design is disabled.
        Component {
            id: dmtIndicator

            Item {
                anchors.fill: parent
                implicitWidth: implicitHeight * 2.5
                implicitHeight: Kirigami.Units.gridUnit
                layer.enabled: control.opacity < 1.0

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

        Component {
            id: stockIndicator

            Private.SwitchIndicator {
                anchors.fill: parent
                control: control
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
