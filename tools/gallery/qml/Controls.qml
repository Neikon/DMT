import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts

ColumnLayout {
    spacing: 12

    QQC.TabBar {
        id: tabs
        Layout.fillWidth: true
        QQC.TabButton { text: "Overview" }
        QQC.TabButton { text: "History" }
    }

    StackLayout {
        Layout.fillWidth: true
        currentIndex: tabs.currentIndex

        ColumnLayout {
            spacing: 12

            QQC.GroupBox {
                title: "Workspace settings"
                Layout.fillWidth: true

                GridLayout {
                    anchors.fill: parent
                    columns: 2

                    QQC.Label { text: "Name" }
                    QQC.TextField {
                        text: "DMT design studies"
                        placeholderText: "Workspace name"
                        Layout.fillWidth: true
                    }

                    QQC.Label { text: "Accent" }
                    QQC.ComboBox { model: ["System accent", "Indigo", "Sage"] }

                    QQC.Label { text: "Intensity" }
                    QQC.Slider { value: 0.65; Layout.fillWidth: true }

                    QQC.Label { text: "Items" }
                    QQC.SpinBox { from: 1; to: 100; value: 12; editable: true }

                    QQC.Label { text: "Profile" }
                    RowLayout {
                        QQC.RadioButton { text: "Local"; checked: true }
                        QQC.RadioButton { text: "Shared" }
                    }

                    QQC.CheckBox {
                        Layout.columnSpan: 2
                        text: "Show quick actions"
                        checked: true
                    }
                    QQC.Switch {
                        Layout.columnSpan: 2
                        text: "Sync workspace"
                    }
                }
            }

            QQC.ProgressBar { value: 0.65; Layout.fillWidth: true }
        }

        QQC.ScrollView {
            Layout.fillWidth: true
            Layout.preferredHeight: 260
            ListView {
                id: history
                clip: true
                model: 24
                currentIndex: 2
                delegate: QQC.ItemDelegate {
                    required property int index
                    width: history.width
                    text: "Workspace " + (index + 1) + (index % 3 === 0 ? "   ·   Draft" : "   ·   Ready")
                    highlighted: ListView.isCurrentItem
                    onClicked: history.currentIndex = index
                }
            }
        }
    }

    Flow {
        Layout.fillWidth: true
        spacing: 8

        QQC.Button {
            text: "Pinned"
            checkable: true
            checked: true
            QQC.ToolTip.visible: hovered
            QQC.ToolTip.delay: 400
            QQC.ToolTip.text: "Keep this workspace pinned"
        }
        QQC.Button { text: "Unavailable"; enabled: false }
        QQC.Button {
            text: "Options"
            onClicked: menu.open()
            QQC.Menu {
                id: menu
                y: parent.height
                QQC.MenuItem { text: "Open workspace" }
                QQC.Menu {
                    title: "View"
                    QQC.MenuItem { text: "Compact"; checkable: true; checked: true }
                    QQC.MenuItem { text: "Detailed"; checkable: true }
                }
                QQC.MenuSeparator {}
                QQC.MenuItem { text: "Rename"; enabled: false }
            }
        }
        QQC.Button {
            text: "Save workspace"
            highlighted: true
            onClicked: confirmation.open()
        }
    }

    QQC.Dialog {
        id: confirmation
        objectName: "confirmationDialog"
        title: "Save workspace?"
        modal: true
        standardButtons: QQC.Dialog.Save | QQC.Dialog.Cancel
        parent: QQC.Overlay.overlay
        anchors.centerIn: parent
        QQC.Label { text: "Apply these sample changes to the workspace?" }
    }
}
