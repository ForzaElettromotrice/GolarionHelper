pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Golarion.App

ScrollView {
    id: page

    required property SessionController controller
    required property string localName
    readonly property bool preparingHost: controller.hostedCampaignOpen && controller.hostingPort === 0
    readonly property bool live: !preparingHost && controller.activeName.length > 0
    readonly property bool portValid: portField.acceptableInput
    signal permissionsRequested(string userId, string displayName)

    function startHosting(): void {
        if (portValid && preparingHost && !controller.busy)
            controller.startHosting(Number(portField.text), page.localName)
    }

    padding: 20
    contentWidth: availableWidth

    GridLayout {
        width: page.availableWidth
        height: page.live ? Math.max(implicitHeight, page.availableHeight) : implicitHeight
        columns: width < 540 ? 1 : 2
        columnSpacing: 24
        rowSpacing: 16

        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: page.live
            Layout.maximumHeight: page.live ? page.availableHeight : Infinity
            Layout.alignment: Qt.AlignTop
            spacing: 12

            RoomGrid {
                objectName: "sessionRoomGrid"
                Layout.fillWidth: true
                Layout.fillHeight: true
                visible: page.live
                room: page.controller.currentRoom
                canExpand: page.controller.canManageRooms
                onExpansionRequested: (roomName, side, count) => page.controller.expandRoom(roomName, side, count)
                RoomGallery {
                    parent: page
                    visible: page.visible && page.live && page.controller.canManageRooms
                    rooms: page.controller.visibleRooms
                    participants: page.controller.participants
                    userRooms: page.controller.userRooms
                    playerPins: page.controller.playerPins
                    onPlayerMoveRequested: (id, name, rejoin) => page.controller.movePlayerToRoom(id, name, rejoin)
                    onPartyMoveRequested: name => page.controller.movePartyToRoom(name)
                    onRoomSelected: name => page.controller.moveSelfToRoom(name)
                    canCreate: page.controller.canManageRooms
                    onCreationRequested: (name, columns, rows) => page.controller.createRoom(name, columns, rows)
                    onDeletionRequested: name => page.controller.deleteRoom(name)
                    currentName: page.controller.currentRoom.name ?? ""
                }
            }

            RowLayout {
                Layout.fillWidth: true
                visible: page.preparingHost

                Label { text: qsTr("Porta") }

                TextField {
                    id: portField
                    Layout.preferredWidth: 90
                    text: "42500"
                    readOnly: page.controller.busy
                    selectByMouse: true
                    inputMethodHints: Qt.ImhDigitsOnly
                    validator: RegularExpressionValidator { regularExpression: /[0-9]{1,5}/ }
                    Accessible.name: qsTr("Porta")
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Con 0 il sistema sceglie una porta libera.")
                    onAccepted: page.startHosting()
                }

                Item { Layout.fillWidth: true }
            }

            Label {
                Layout.fillWidth: true
                visible: text.length > 0
                text: page.controller.errorMessage
                color: "#a12d32"
                textFormat: Text.PlainText
                wrapMode: Text.WordWrap
            }
        }

        ColumnLayout {
            visible: page.live
            Layout.preferredWidth: 320
            Layout.fillWidth: page.availableWidth < 540
            Layout.alignment: Qt.AlignTop
            spacing: 12
            ParticipantsPanel {
                Layout.fillWidth: true
                participants: page.controller.participants
                onPermissionsRequested: (userId, displayName) => page.permissionsRequested(userId, displayName)
            }
            SessionSheetsPanel { Layout.fillWidth: true; controller: page.controller }
        }
    }
}
