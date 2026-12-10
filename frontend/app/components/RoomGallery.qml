pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ToolButton {
    id: gallery
    objectName: "roomListToggle"
    required property var rooms
    property bool canMoveUsers: canCreate
    required property bool canCreate
    required property var participants
    readonly property var players: participants.filter(p => !p.isSelf)
    required property var userRooms
    required property var playerPins
    readonly property bool hasFollowers: players.some(p => userRooms[p.userId] !== undefined && !playerPins.includes(p.userId))
    signal playerMoveRequested(string userId, string room, bool rejoinParty)
    signal partyMoveRequested(string name)
    signal roomSelected(string name)
    signal creationRequested(string name, int columns, int rows)
    signal deletionRequested(string name)
    onCanCreateChanged: if (!canCreate && creation.visible) creation.close()
    required property string currentName
    anchors.top: parent ? parent.top : undefined
    anchors.horizontalCenter: parent ? parent.horizontalCenter : undefined
    z: 8
    width: 52
    height: 24
    Accessible.name: qsTr("Mostra stanze")
    contentItem: Item {}
    background: Handle { active: gallery.hovered || gallery.visualFocus }
    component Handle: Canvas {
        required property bool active
        property bool up: false
        onActiveChanged: requestPaint()
        onPaint: {
            const ctx = getContext("2d")
            ctx.clearRect(0, 0, width, height)
            ctx.fillStyle = active ? "#d6e2eb" : "#e5ebef"
            ctx.strokeStyle = "#9caeb9"
            ctx.lineWidth = 1
            ctx.beginPath()
            ctx.moveTo(0.5, 0)
            ctx.bezierCurveTo(width * 0.1, height * 1.28, width * 0.9, height * 1.28, width - 0.5, 0)
            ctx.fill()
            ctx.stroke()
            const y = height * 0.42
            ctx.strokeStyle = "#324b5a"
            ctx.lineWidth = 2.4
            ctx.lineCap = "round"
            ctx.lineJoin = "round"
            ctx.beginPath()
            ctx.moveTo(width / 2 - 7, y + (up ? 3 : -3))
            ctx.lineTo(width / 2, y + (up ? -3 : 3))
            ctx.lineTo(width / 2 + 7, y + (up ? 3 : -3))
            ctx.stroke()
        }
    }
    onClicked: panel.open()
    onVisibleChanged: if (!visible) { panel.close(); creation.close() }

    Popup {
        id: panel
        objectName: "visibleRoomsPopup"
        parent: gallery.parent
        x: 0
        y: 0
        margins: -1
        width: gallery.parent ? gallery.parent.width : 0
        readonly property real tileSize: Math.min(154, gallery.parent ? gallery.parent.height * 0.42 : 0)
        readonly property real expandedHeight: tileSize + 80
        property real reveal: 1
        height: expandedHeight * reveal
        clip: true
        modal: false
        dim: false
        padding: 0
        focus: true
        closePolicy: creation.visible ? Popup.NoAutoClose : Popup.CloseOnEscape | Popup.CloseOnPressOutside
        enter: Transition { NumberAnimation { target: panel; property: "reveal"; from: 0; to: 1; duration: 200; easing.type: Easing.OutCubic } }
        exit: Transition { NumberAnimation { target: panel; property: "reveal"; to: 0; duration: 160; easing.type: Easing.InCubic } }
        background: Item {}
        contentItem: Item {
            id: surface
            Rectangle {
                id: ghost
                property string destination: ""
                property Item sourceBadge: null
                visible: sourceBadge !== null
                z: 2
                width: sourceBadge ? sourceBadge.width : 0
                height: sourceBadge ? sourceBadge.height : 0
                radius: height / 2
                color: "#315b83"
                Label { anchors.centerIn: parent; text: ghost.sourceBadge ? ghost.sourceBadge.text : ""; color: "white"; font.bold: true }
            }
            Rectangle {
                anchors.fill: parent
                anchors.bottomMargin: gallery.height
                color: "#f7f8fa"
            }
            ToolButton {
                id: closeButton
                objectName: "roomGalleryClose"
                anchors.bottom: parent.bottom
                anchors.horizontalCenter: parent.horizontalCenter
                width: gallery.width
                height: gallery.height
                Accessible.name: qsTr("Nascondi stanze")
                contentItem: Item {}
                background: Handle { up: true; active: closeButton.hovered || closeButton.visualFocus }
                onClicked: panel.close()
            }
            ColumnLayout {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: closeButton.top
                height: panel.expandedHeight - gallery.height - 10
                anchors.leftMargin: 16
                anchors.rightMargin: 16
                anchors.bottomMargin: 4
                spacing: 4
                RowLayout {
                    Layout.fillWidth: true
                    Label { text: qsTr("Stanze"); font.pixelSize: 17; font.weight: Font.DemiBold }
                    ListView {
                        objectName: "connectedPlayerBadges"
                        Layout.fillWidth: true
                        Layout.preferredHeight: 28
                        orientation: ListView.Horizontal
                        spacing: 6
                        clip: true
                        model: gallery.players
                        delegate: PlayerBadge {
                            required property var modelData
                            userId: modelData.userId
                            text: modelData.displayName
                        }
                    }
                }
                ListView {
                    id: cards
                    objectName: "roomCards"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    model: gallery.rooms
                    orientation: ListView.Horizontal
                    spacing: 16
                    boundsBehavior: Flickable.StopAtBounds
                    ScrollBar.horizontal: ScrollBar {}
                    footer: gallery.canCreate ? addTile : null
                    Component {
                        id: addTile
                        Button {
                            objectName: "addRoomTile"
                            width: panel.tileSize + cards.spacing
                            height: panel.tileSize
                            leftInset: cards.spacing
                            leftPadding: rightPadding + cards.spacing
                            text: "+"
                            font.pixelSize: 36
                            Accessible.name: qsTr("Nuova stanza")
                            background: Rectangle {
                                radius: 8
                                color: parent.hovered ? "#e5edf2" : "#f1f4f6"
                                border.color: "#acbbc5"
                            }
                            onClicked: {
                                roomName.text = ""
                                columnsField.text = "16"
                                rowsField.text = "9"
                                creation.open()
                            }
                        }
                    }
                    delegate: Rectangle {
                        id: card
                        required property var modelData
                        readonly property bool current: modelData.name === gallery.currentName
                        width: panel.tileSize
                        height: width
                        radius: 8
                        readonly property bool targeted: ghost.visible && ghost.destination === modelData.name
                        color: targeted ? "#d9e8f4" : current ? "#edf3f7" : "#ffffff"
                        border.color: targeted || current ? "#315b83" : "#cbd2d7"
                        border.width: targeted ? 3 : current ? 2 : 1
                        HoverHandler { id: cardHover }
                        MouseArea {
                            anchors.fill: parent
                            enabled: !card.current
                            cursorShape: Qt.PointingHandCursor
                            onClicked: gallery.roomSelected(card.modelData.name)
                        }
                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 8
                            spacing: 2
                            Canvas {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                readonly property real columns: card.modelData.columns
                                readonly property real rows: card.modelData.rows
                                onColumnsChanged: requestPaint()
                                onRowsChanged: requestPaint()
                                onPaint: {
                                    const ctx = getContext("2d")
                                    ctx.clearRect(0, 0, width, height)
                                    const cell = Math.min((width - 2) / columns, (height - 2) / rows)
                                    if (!(cell > 0)) return
                                    const w = Math.max(1, columns * cell), h = Math.max(1, rows * cell)
                                    const x = (width - w) / 2, y = (height - h) / 2
                                    const step = cell * Math.max(1, Math.ceil(5 / cell))
                                    ctx.fillStyle = "#f8f8f5"
                                    ctx.fillRect(x, y, w, h)
                                    ctx.strokeStyle = "#c7cfd2"
                                    ctx.beginPath()
                                    for (let i = step; i < w; i += step) { ctx.moveTo(x+i,y); ctx.lineTo(x+i,y+h) }
                                    for (let j = step; j < h; j += step) { ctx.moveTo(x,y+j); ctx.lineTo(x+w,y+j) }
                                    ctx.stroke()
                                    ctx.strokeStyle = "#89969e"
                                    ctx.strokeRect(x, y, w, h)
                                }
                            }
                            Label {
                                Layout.fillWidth: true
                                text: card.current ? qsTr("✓ %1").arg(card.modelData.name) : card.modelData.name
                                Accessible.name: card.current ? qsTr("%1, stanza corrente").arg(card.modelData.name) : card.modelData.name
                                textFormat: Text.PlainText
                                elide: Text.ElideRight
                                font.bold: true
                                font.pixelSize: 15
                            }
                            Label {
                                text: qsTr("%1 × %2 quadretti").arg(card.modelData.columns).arg(card.modelData.rows)
                                color: "#475660"
                            }
                        }
                        property alias partyMarker: partyBadge
                        readonly property var occupants: gallery.players.filter(p => gallery.userRooms[p.userId] === modelData.name)
                        readonly property var pinned: gallery.canMoveUsers ? occupants.filter(p => gallery.playerPins.includes(p.userId)) : []
                        readonly property int followers: occupants.length - pinned.length
                        Column {
                            anchors.left: parent.left
                            anchors.top: parent.top
                            anchors.margins: 6
                            spacing: 2
                            PlayerBadge {
                                id: partyBadge
                                objectName: "partyBadge"
                                visible: card.followers > 0 || (gallery.canMoveUsers && !gallery.hasFollowers && card.modelData.name === "home")
                                draggable: gallery.canMoveUsers && card.followers > 0
                                text: qsTr("Party · %1").arg(card.followers)
                            }
                            Repeater {
                                model: card.pinned
                                PlayerBadge {
                                    required property var modelData
                                    userId: modelData.userId
                                    text: modelData.displayName
                                }
                            }
                        }
                        ToolButton {
                            id: options
                            objectName: "roomOptions"
                            anchors.top: parent.top
                            anchors.right: parent.right
                            anchors.margins: 5
                            width: 30
                            height: 26
                            visible: gallery.canCreate && card.modelData.name !== "home"
                                && (cardHover.hovered || hovered || actions.visible)
                            text: "⋯"
                            Accessible.name: qsTr("Opzioni stanza: %1").arg(card.modelData.name)
                            background: Rectangle { radius: 5; color: options.hovered ? "#dce6ec" : "#f7f8fa" }
                            onClicked: actions.open()
                            Menu {
                                id: actions
                                objectName: "roomActionsMenu"
                                y: options.height
                                x: options.width - width
                                MenuItem {
                                    objectName: "deleteRoomAction"
                                    text: qsTr("Elimina stanza")
                                    enabled: gallery.canCreate && card.modelData.name !== "home"
                                    onTriggered: gallery.deletionRequested(card.modelData.name)
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    component PlayerBadge: Label {
        id: badge
        property string userId: ""
        property bool draggable: gallery.canMoveUsers
        opacity: ghost.sourceBadge === badge ? 0.5 : 1
        color: "white"
        font.bold: true
        leftPadding: 8
        rightPadding: 8
        topPadding: 2
        bottomPadding: 2
        background: Rectangle { radius: height / 2; color: "#315b83" }
        ToolTip.visible: pointer.containsMouse && !pointer.pressed
        ToolTip.text: badge.userId ? qsTr("Trascina su una stanza, oppure sul badge Party per riunire il giocatore al gruppo.") : qsTr("Trascina per spostare il party.")
        MouseArea {
            id: pointer
            anchors.fill: parent
            enabled: badge.draggable
            hoverEnabled: true
            preventStealing: true
            cursorShape: pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor
            drag.target: ghost
            drag.onActiveChanged: {
                if (drag.active) ghost.sourceBadge = badge
                else if (ghost.sourceBadge === badge) ghost.sourceBadge = null
            }
            function roomAt(x: real, y: real): string {
                const point = mapToItem(cards, x, y)
                if (!cards.contains(point)) return ""
                const pos = mapToItem(cards.contentItem, x, y)
                const idx = cards.indexAt(pos.x, pos.y)
                return idx >= 0 ? gallery.rooms[idx].name : ""
            }
            onPressed: {
                const pos = badge.mapToItem(surface, 0, 0)
                ghost.x = pos.x
                ghost.y = pos.y
            }
            onPositionChanged: mouse => { if (drag.active) ghost.destination = roomAt(mouse.x, mouse.y) }
            onReleased: mouse => {
                const room = roomAt(mouse.x, mouse.y)
                if (drag.active && room !== "") {
                    if (!badge.userId) gallery.partyMoveRequested(room)
                    else {
                        const pos = mapToItem(cards.contentItem, mouse.x, mouse.y)
                        const tile = cards.itemAt(pos.x, pos.y)
                        const party = tile ? tile.partyMarker : null
                        const rejoin = !!party && party.visible && party.contains(mapToItem(party, mouse.x, mouse.y))
                        gallery.playerMoveRequested(badge.userId, room, rejoin)
                    }
                }
                ghost.destination = ""
            }
            onCanceled: ghost.destination = ""
        }
    }

    Dialog {
        id: creation
        objectName: "createRoomDialog"
        parent: Overlay.overlay
        anchors.centerIn: parent
        title: qsTr("Nuova stanza")
        modal: true
        focus: true
        onOpened: roomName.forceActiveFocus()
        readonly property bool duplicate: Array.prototype.some.call(gallery.rooms, room => room.name === roomName.text.trim())
        readonly property bool valid: gallery.canCreate && roomName.text.trim().length > 0 && !duplicate
            && columnsField.acceptableInput && rowsField.acceptableInput
            && Number(columnsField.text) <= 2147483647 && Number(rowsField.text) <= 2147483647
        contentItem: GridLayout {
            columns: 2
            Label { text: qsTr("Nome"); Layout.columnSpan: 2 }
            TextField { id: roomName; objectName: "newRoomName"; Layout.columnSpan: 2; Layout.fillWidth: true }
            Label { visible: creation.duplicate; text: qsTr("Esiste già una stanza con questo nome."); Layout.columnSpan: 2 }
            Label { text: qsTr("Larghezza (quadretti)") }
            Label { text: qsTr("Altezza (quadretti)") }
            DimensionField { id: columnsField; objectName: "newRoomColumns" }
            DimensionField { id: rowsField; objectName: "newRoomRows" }
        }
        footer: DialogButtonBox {
            Button { text: qsTr("Annulla"); DialogButtonBox.buttonRole: DialogButtonBox.RejectRole }
            Button { text: qsTr("Crea"); enabled: creation.valid; DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole }
        }
        onAccepted: if (valid) gallery.creationRequested(roomName.text.trim(), Number(columnsField.text), Number(rowsField.text))
    }

    component DimensionField: TextField {
        Layout.fillWidth: true
        selectByMouse: true
        inputMethodHints: Qt.ImhDigitsOnly
        validator: RegularExpressionValidator { regularExpression: /[1-9][0-9]{0,9}/ }
    }
}
