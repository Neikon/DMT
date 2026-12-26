import QtQuick
import QtQuick.Controls as QQC

QQC.ApplicationWindow {
    width: 720
    height: 660
    minimumWidth: 420
    title: "DMT Gallery · Qt Quick"
    visible: true

    header: QQC.ToolBar {
        QQC.Label {
            anchors.left: parent.left
            anchors.leftMargin: 16
            anchors.verticalCenter: parent.verticalCenter
            text: "Workspace"
        }
    }

    QQC.ScrollView {
        id: scroller
        anchors.fill: parent
        padding: 16
        contentWidth: availableWidth

        Controls { width: scroller.availableWidth }
    }
}
