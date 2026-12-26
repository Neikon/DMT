import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Kirigami.ApplicationWindow {
    width: 720
    height: 660
    minimumWidth: 420
    title: "DMT Gallery · Kirigami"
    visible: true

    pageStack.initialPage: Kirigami.ScrollablePage {
        title: "Workspace"

        ColumnLayout {
            spacing: Kirigami.Units.largeSpacing

            Controls { Layout.fillWidth: true }

            Kirigami.FormLayout {
                Layout.fillWidth: true
                QQC.ComboBox {
                    Kirigami.FormData.label: "Kirigami form profile:"
                    model: ["Local", "Shared"]
                }
                QQC.CheckBox {
                    Kirigami.FormData.label: "Permissions:"
                    text: "Allow editing"
                    checked: true
                }
            }

            Kirigami.InlineMessage {
                Layout.fillWidth: true
                visible: true
                type: Kirigami.MessageType.Information
                text: "Sample information message"
            }
        }
    }
}
