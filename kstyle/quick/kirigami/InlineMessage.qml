// SPDX-License-Identifier: GPL-2.0-or-later

import QtQuick
import org.kde.kirigami as Kirigami
import org.kde.kirigami.templates as Templates
import org.neikon.dmt as Dmt

Templates.InlineMessage {
    id: message

    leftPadding: Kirigami.Units.smallSpacing + (inlinePosition ? 1 : 0)
    rightPadding: leftPadding
    topPadding: Kirigami.Units.smallSpacing + (position === Templates.InlineMessage.Position.Header ? 0 : 1)
    bottomPadding: Kirigami.Units.smallSpacing + (position === Templates.InlineMessage.Position.Footer ? 0 : 1)

    readonly property bool inlinePosition: position === Templates.InlineMessage.Position.Inline

    background: Item {
        readonly property color accent: {
            switch (message.type) {
            case Kirigami.MessageType.Positive: return Kirigami.Theme.positiveTextColor
            case Kirigami.MessageType.Warning: return Kirigami.Theme.neutralTextColor
            case Kirigami.MessageType.Error: return Kirigami.Theme.negativeTextColor
            default: return Kirigami.Theme.activeTextColor
            }
        }

        opacity: Dmt.Opacity.views
        layer.enabled: opacity > 0 && opacity < 1

        Rectangle {
            anchors.fill: parent
            radius: message.inlinePosition ? Kirigami.Units.cornerRadius : 0
            color: parent.accent
        }

        Rectangle {
            anchors {
                fill: parent
                leftMargin: message.inlinePosition ? 1 : 0
                rightMargin: message.inlinePosition ? 1 : 0
                topMargin: message.position === Templates.InlineMessage.Position.Header ? 0 : 1
                bottomMargin: message.position === Templates.InlineMessage.Position.Footer ? 0 : 1
            }
            radius: message.inlinePosition ? Kirigami.Units.cornerRadius * 0.6 : 0
            color: Qt.tint(Kirigami.Theme.backgroundColor, Qt.alpha(parent.accent, 0.2))
        }
    }
}
