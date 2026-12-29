import QtQml.Models
import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import Qt.labs.qmlmodels

ColumnLayout {
    spacing: 12

    QQC.TabBar {
        id: tabs
        Layout.fillWidth: true
        Component.onCompleted: {
            if ("connectedPane" in tabs)
                tabs.connectedPane = pages
        }
        QQC.TabButton { text: "Overview" }
        QQC.TabButton { text: "History" }
    }

    StackLayout {
        id: pages
        Layout.fillWidth: true
        Layout.topMargin: (tabs["dmtDrawsConnectedFrame"] ?? false) ? -12 : 0
        currentIndex: tabs.currentIndex

        ColumnLayout {
            spacing: 12

            QQC.GroupBox {
                title: "Workspace settings"
                Layout.fillWidth: true
                background: Rectangle {
                    color: "transparent"
                    border.width: 0
                }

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

        GridLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: 320
            columns: 2
            rowSpacing: 0
            columnSpacing: 0

            Item {}

            QQC.HorizontalHeaderView {
                Layout.fillWidth: true
                syncView: history
                model: ["Name", "Status"]
            }

            QQC.VerticalHeaderView {
                Layout.fillHeight: true
                Layout.minimumWidth: 28
                syncView: history
                model: Array.from({ length: 24 }, (_, i) => String(i + 1))
            }

            TableView {
                id: history
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                alternatingRows: true
                columnWidthProvider: () => width / 2
                rowHeightProvider: () => 30
                selectionBehavior: TableView.SelectRows
                selectionModel: ItemSelectionModel {}
                onWidthChanged: forceLayout()
                Component.onCompleted: selectionModel.setCurrentIndex(
                    model.index(2, 0), ItemSelectionModel.Select | ItemSelectionModel.Rows)
                QQC.ScrollBar.vertical: QQC.ScrollBar {}

                model: TableModel {
                    TableModelColumn { display: "name" }
                    TableModelColumn { display: "status" }
                    rows: Array.from({ length: 24 }, (_, i) => ({
                        name: "Workspace " + (i + 1),
                        status: i % 3 === 0 ? "Draft" : "Ready"
                    }))
                }

                delegate: QQC.ItemDelegate {
                    required property int row
                    required property bool selected
                    required property var model
                    text: model.display
                    highlighted: selected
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
