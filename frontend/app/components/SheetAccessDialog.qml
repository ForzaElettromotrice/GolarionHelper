pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Golarion.App

Dialog {
    id: dialog
    objectName: "sheetAccessDialog"
    required property SessionController controller
    required property var fileEntry
    property string userId: ""
    readonly property var players: controller.participants.filter(p => !p.isHost)
    readonly property bool editable: controller.canManageSheets && !!fileEntry
    readonly property int playerIndex: players.findIndex(p => p.userId === userId)

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: parent ? Math.min(410, parent.width - 24) : 410
    title: qsTr("Modifica accesso")
    modal: true
    focus: true
    onAboutToShow: { userId = ""; access.currentIndex = -1 }
    onEditableChanged: if (!editable && visible) reject()

    contentItem: ColumnLayout {
        spacing: 8
        Label {
            Layout.fillWidth: true
            text: dialog.fileEntry?.name ?? ""
            textFormat: Text.PlainText
            font.weight: Font.DemiBold
            elide: Text.ElideRight
        }
        Label {
            visible: !dialog.players.length
            text: qsTr("Nessun giocatore connesso a cui assegnare l’accesso.")
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
        }
        ComboBox {
            id: player
            objectName: "sheetAccessPlayer"
            Layout.fillWidth: true
            visible: dialog.players.length > 0
            Accessible.name: qsTr("Giocatore")
            model: dialog.players.map(p => dialog.players.some(other => other.userId !== p.userId && other.displayName === p.displayName)
                                       ? p.displayName + " · " + p.userId : p.displayName)
            currentIndex: dialog.playerIndex
            displayText: dialog.playerIndex < 0 ? qsTr("Scegli un giocatore") : model[dialog.playerIndex]
            onActivated: index => dialog.userId = dialog.players[index].userId
        }
        ComboBox {
            id: access
            objectName: "sheetAccessChoice"
            Layout.fillWidth: true
            visible: player.visible
            enabled: dialog.playerIndex >= 0
            Accessible.name: qsTr("Nuovo accesso")
            textRole: "label"
            valueRole: "choice"
            model: [
                { label: qsTr("Sola lettura"), choice: SessionController.ReadOnly },
                { label: qsTr("Lettura e modifica"), choice: SessionController.ReadWrite },
                { label: qsTr("Revoca accesso"), choice: SessionController.Revoke }
            ]
            displayText: currentIndex < 0 ? qsTr("Scegli il nuovo accesso") : currentText
        }
        Label {
            Layout.fillWidth: true
            visible: player.visible
            wrapMode: Text.WordWrap
            text: qsTr("La modifica riguarda solo il giocatore scelto. Chi può gestire la libreria ha sempre accesso completo.")
        }
    }
    footer: DialogButtonBox {
        Button { text: qsTr("Annulla"); DialogButtonBox.buttonRole: DialogButtonBox.RejectRole }
        Button {
            objectName: "applySheetAccess"
            text: qsTr("Applica")
            enabled: dialog.editable && dialog.playerIndex >= 0 && access.currentIndex >= 0
            DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
        }
    }
    onAccepted: if (editable && playerIndex >= 0 && access.currentIndex >= 0)
                    controller.setSessionLibraryAccess(fileEntry.id, userId, access.currentValue)
}
