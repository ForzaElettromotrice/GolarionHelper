pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: picker
    objectName: "profilePicker"
    required property var controller
    property bool separate: false
    property var entries: []
    signal chosen(string id, bool separate)
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(390, parent ? parent.width - 24 : 390)
    modal: true
    focus: true
    title: separate ? qsTr("Apri profilo in una nuova finestra") : qsTr("Cambia profilo")
    standardButtons: Dialog.Close
    function showProfiles(newWindow: bool) {
        separate = newWindow
        entries = controller.profiles()
        newName.clear()
        gameName.text = controller.displayName
        open()
    }
    function choose(id: string, newWindow: bool) {
        close()
        chosen(id, newWindow)
    }
    contentItem: ColumnLayout {
        spacing: 8
        ListView {
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(contentHeight, 200)
            clip: true
            model: picker.entries
            delegate: RowLayout {
                id: row
                required property var modelData
                width: ListView.view.width
                Button {
                    Layout.fillWidth: true
                    text: (row.modelData.current ? "✓ " : "") + row.modelData.name
                    onClicked: picker.choose(row.modelData.id, picker.separate)
                    TapHandler {
                        acceptedButtons: Qt.RightButton
                        onTapped: picker.choose(row.modelData.id, true)
                    }
                }
                ToolButton {
                    text: row.modelData.preferred ? "★" : "☆"
                    Accessible.name: qsTr("Imposta %1 come predefinito").arg(row.modelData.name)
                    ToolTip.visible: hovered
                    ToolTip.text: Accessible.name
                    onClicked: {
                        picker.controller.setDefault(row.modelData.id)
                        picker.entries = picker.controller.profiles()
                    }
                }
                ToolButton {
                    visible: row.modelData.canDelete
                    text: "🗑"
                    Accessible.name: qsTr("Elimina profilo %1").arg(row.modelData.name)
                    ToolTip.visible: hovered
                    ToolTip.text: Accessible.name
                    onClicked: {
                        removal.targetId = row.modelData.id
                        removal.targetName = row.modelData.name
                        removal.open()
                    }
                }
            }
        }
        RowLayout {
            TextField {
                id: newName
                objectName: "newProfileName"
                Layout.fillWidth: true
                maximumLength: 48
                placeholderText: qsTr("Nome del nuovo profilo")
                onAccepted: if (add.enabled) add.clicked()
            }
            Button {
                id: add
                text: qsTr("Crea")
                enabled: newName.text.trim().length > 0
                onClicked: {
                    const id = picker.controller.createProfile(newName.text)
                    if (id) picker.choose(id, picker.separate)
                }
            }
        }
        Label { text: qsTr("Nome in gioco · %1").arg(picker.controller?.name ?? "") }
        TextField {
            id: gameName
            Layout.fillWidth: true
            maximumLength: 48
            onEditingFinished: if (picker.controller && text.trim()) picker.controller.displayName = text.trim()
            onAccepted: focus = false
        }
    }
    Dialog {
        id: removal
        property string targetId
        property string targetName
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: picker.width
        implicitHeight: explanation.implicitHeight + 112
        title: qsTr("Elimina profilo")
        modal: true
        focus: true
        contentItem: Item {
            implicitHeight: explanation.implicitHeight
            Label {
                id: explanation
                width: Math.max(1, removal.width - removal.leftPadding - removal.rightPadding)
                text: qsTr("Spostare «%1» nel cestino insieme a schede, campagne, credenziali e preferenze? Il catalogo condiviso non verrà modificato.").arg(removal.targetName)
                textFormat: Text.PlainText
                wrapMode: Text.WordWrap
            }
        }
        footer: DialogButtonBox {
            Button { text: qsTr("Annulla"); DialogButtonBox.buttonRole: DialogButtonBox.RejectRole }
            Button { text: qsTr("Sposta nel cestino"); DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole }
        }
        onAccepted: {
            picker.controller.deleteProfile(targetId)
            picker.entries = picker.controller.profiles()
        }
    }
}
