pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Golarion.App

Dialog {
    id: dialog
    objectName: "participantPermissionsDialog"

    required property SessionController controller
    required property bool canEditDelegation
    property string targetUserId: ""
    property string displayName: ""
    property int loadedMask: -1
    property int draftMask: 0
    property bool loading: false
    property bool saving: false
    property string requestError: ""

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: parent ? Math.min(420, parent.width - 24) : 420
    height: parent ? Math.min(implicitHeight, parent.height - 24) : implicitHeight
    modal: true
    focus: true
    closePolicy: saving ? Popup.NoAutoClose : Popup.CloseOnEscape
    title: qsTr("Permessi")
    onOpened: cancelButton.forceActiveFocus()
    onAboutToHide: controller.cancelParticipantPermissionRead()

    function openFor(userId: string, name: string): void {
        targetUserId = userId
        displayName = name
        loadedMask = -1
        draftMask = 0
        saving = false
        open()
        load()
    }

    function load(): void {
        requestError = ""
        loading = true
        controller.readParticipantPermissions(targetUserId)
    }

    Connections {
        target: dialog.controller
        enabled: dialog.visible

        function onParticipantPermissionsLoaded(mask: int): void {
            dialog.draftMask = mask
            dialog.loadedMask = mask
            dialog.loading = false
        }

        function onParticipantPermissionsSaved(): void {
            dialog.saving = false
            dialog.accept()
        }

        function onParticipantPermissionsFailed(message: string): void {
            dialog.requestError = message
            dialog.loading = false
            dialog.saving = false
        }
    }

    contentItem: ColumnLayout {
        spacing: 8

        Label {
            Layout.fillWidth: true
            text: dialog.displayName
            textFormat: Text.PlainText
            elide: Text.ElideRight
            font.weight: Font.DemiBold
        }

        Label {
            visible: dialog.loading
            text: qsTr("Caricamento dei permessi…")
        }

        RowLayout {
            visible: dialog.loadedMask >= 0
            Repeater {
                model: [{key: "spectator", name: qsTr("Spettatore")}, {key: "player", name: qsTr("Giocatore")}, {key: "master", name: qsTr("Master")}]
                Button {
                    required property var modelData
                    text: modelData.name
                    enabled: !dialog.saving && (modelData.key !== "spectator" || dialog.canEditDelegation || !(dialog.loadedMask & 32))
                    onClicked: dialog.draftMask = dialog.controller.presetMask(modelData.key)
                        | (modelData.key === "spectator" ? 0 : dialog.loadedMask & 32)
                }
            }
        }

        ScrollView {
            id: permissionScroll
            visible: dialog.loadedMask >= 0
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: 0
            Layout.preferredHeight: options.implicitHeight
            clip: true
            contentWidth: availableWidth
            contentHeight: options.implicitHeight

            ColumnLayout {
                id: options
                width: permissionScroll.availableWidth
                spacing: 2

                Repeater {
                    model: [
                        { flag: 8, label: qsTr("Gestire la libreria") },
                        { flag: 16, label: qsTr("Gestione stanze") },
                        { flag: 32, label: qsTr("Gestire i permessi") },
                        { flag: 64, label: qsTr("Importare immagini") },
                        { flag: 128, label: qsTr("Gestire l’audio") },
                        { flag: 512, label: qsTr("Osservare tutte le stanze") },
                        { flag: 1024, label: qsTr("Cambiare la propria stanza") },
                        { flag: 2048, label: qsTr("Spostare i partecipanti") },
                        { flag: 4096, label: qsTr("Vedere il livello master") },
                        { flag: 8192, label: qsTr("Modificare il livello mappa") },
                        { flag: 16384, label: qsTr("Modificare il livello master") },
                        { flag: 32768, label: qsTr("Modificare il livello giocatori") },
                        { flag: 65536, label: qsTr("Spostare le pedine dei giocatori") },
                        { flag: 131072, label: qsTr("Leggere tutta la libreria") },
                        { flag: 262144, label: qsTr("Modificare schede con accesso in scrittura") },
                        { flag: 524288, label: qsTr("Importare audio") },
                        { flag: 1048576, label: qsTr("Disegnare nella stanza") },
                        { flag: 2097152, label: qsTr("Aggiungere testo nella stanza") }
                    ]
                    delegate: CheckBox {
                        required property var modelData
                        Layout.fillWidth: true
                        text: modelData.label
                        enabled: !dialog.saving && (modelData.flag !== 32 || dialog.canEditDelegation)
                        checked: (dialog.draftMask & modelData.flag) !== 0
                        onToggled: {
                            if (checked)
                                dialog.draftMask |= modelData.flag
                            else
                                dialog.draftMask &= ~modelData.flag
                        }
                    }
                }
            }
        }

        Label {
            Layout.fillWidth: true
            visible: text.length > 0
            text: dialog.requestError
            textFormat: Text.PlainText
            wrapMode: Text.WordWrap
            color: "#a12d32"
        }
    }

    footer: Frame {
        contentItem: RowLayout {
            Item { Layout.fillWidth: true }

            Button {
                id: cancelButton
                text: qsTr("Annulla")
                enabled: !dialog.saving
                onClicked: dialog.reject()
            }

            Button {
                visible: dialog.loadedMask < 0 && !dialog.loading && dialog.requestError.length > 0
                text: qsTr("Riprova")
                onClicked: dialog.load()
            }

            Button {
                visible: dialog.loadedMask >= 0
                enabled: dialog.loadedMask !== dialog.draftMask && !dialog.saving
                text: dialog.saving ? qsTr("Salvataggio…") : qsTr("Salva")
                onClicked: {
                    dialog.requestError = ""
                    dialog.saving = true
                    const grant = dialog.draftMask & ~dialog.loadedMask
                    const revoke = dialog.loadedMask & ~dialog.draftMask
                    dialog.controller.updateParticipantPermissions(dialog.targetUserId, grant, revoke)
                }
            }
        }
    }
}
