import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: dlg
    property var client
    title: qsTr("Kimai connection")
    modal: true; standardButtons: Dialog.Ok | Dialog.Cancel
    anchors.centerIn: parent
    width: 440

    onAboutToShow: { url.text = client.baseUrl; user.text = client.user; secret.text = client.secret; bearer.checked = client.useBearer; writes.checked = client.allowWrites; refresh.value = client.refreshSeconds }
    onAccepted: {
        client.baseUrl = url.text; client.user = user.text
        client.secret = secret.text; client.useBearer = bearer.checked
        client.allowWrites = writes.checked
        client.enabledOps = (opUpdate.checked ? 1 : 0) | (opCreate.checked ? 2 : 0) | (opDelete.checked ? 4 : 0)
        client.refreshSeconds = refresh.value
        client.saveSettings()
        dlg.settingsApplied()
    }
    signal settingsApplied()

    ColumnLayout {
        anchors.fill: parent
        spacing: 8
        Label { text: qsTr("Server URL") }
        TextField { id: url; Layout.fillWidth: true; placeholderText: "https://kimai.example.com" }
        CheckBox { id: bearer; text: qsTr("Use Bearer API token (recommended; otherwise legacy user + API password)") }
        Label { text: qsTr("User"); visible: !bearer.checked }
        TextField { id: user; Layout.fillWidth: true; visible: !bearer.checked }
        Label { text: bearer.checked ? qsTr("API token") : qsTr("API password") }
        TextField { id: secret; Layout.fillWidth: true; echoMode: TextInput.Password }
        Label { text: qsTr("The password/token is kept in memory only and is not saved."); opacity: 0.7; font.pixelSize: 11 }
        CheckBox {
            id: writes
            text: qsTr("Allow writing to Kimai (move / resize entries)")
        }
        // Per-operation switches. Create/Delete are placeholders: enable them here (and in
        // KimaiClient::kImplementedOps) once those operations are implemented.
        ColumnLayout {
            enabled: writes.checked; Layout.leftMargin: 24; spacing: 0
            CheckBox { id: opUpdate; text: qsTr("Move / resize entries"); checked: true }
            CheckBox { id: opCreate; text: qsTr("Create entries (not implemented)"); enabled: false }
            CheckBox { id: opDelete; text: qsTr("Delete entries (not implemented)"); enabled: false }
        }
        Label {
            visible: writes.checked; Layout.fillWidth: true; wrapMode: Text.WordWrap
            color: "#b00020"; font.pixelSize: 11
            text: qsTr("Every drag is sent to the server immediately (begin/end only). This switch is not saved and resets on restart.")
        }
        RowLayout {
            Label { text: qsTr("Auto-refresh (seconds, 0 = off)") }
            SpinBox { id: refresh; from: 0; to: 3600; stepSize: 30; editable: true }
        }
        RowLayout {
            Button {
                text: qsTr("Test connection (read-only)")
                onClicked: { client.baseUrl = url.text; client.user = user.text; client.secret = secret.text
                             client.useBearer = bearer.checked; client.testConnection() }
            }
            Label { text: client.status; Layout.fillWidth: true; elide: Text.ElideRight }
        }
    }
}
