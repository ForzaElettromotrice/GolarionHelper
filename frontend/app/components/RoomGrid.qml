pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    id: grid
    required property var room
    property bool canExpand: false
    signal expansionRequested(string roomName, string side, int count)
    onCanExpandChanged: if (!canExpand) { roomMenu.close(); expansion.close() }
    readonly property bool ready: room.name !== undefined
    readonly property real columns: ready ? room.right - room.left + 1 : 0
    readonly property real rows: ready ? room.bottom - room.top + 1 : 0
    spacing: 8
    Label {
        Layout.fillWidth: true
        font.bold: true
        textFormat: Text.PlainText
        text: grid.ready ? qsTr("Stanza: %1").arg(grid.room.name) : qsTr("In attesa della stanza…")
    }
    Item {
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.minimumHeight: 120
        property real zoom: 1
        property point pan: Qt.point(0, 0)
        readonly property real cell: zoom * (grid.ready ? Math.max(20, Math.min(width / grid.columns, height / grid.rows)) : 20)
        readonly property real roomWidth: grid.columns * cell
        readonly property real roomHeight: grid.rows * cell
        readonly property real originX: Math.max(0, (width - roomWidth) / 2) + pan.x
        readonly property real originY: Math.max(0, (height - roomHeight) / 2) + pan.y
        id: board
        objectName: "roomViewport"
        visible: grid.ready
        readonly property string roomName: grid.room.name ?? ""
        onRoomNameChanged: { zoom = 1; pan = Qt.point(0, 0) }
        Canvas {
            id: surface
            x: Math.max(0, board.originX)
            y: Math.max(0, board.originY)
            width: Math.max(0, Math.min(board.width, board.originX + board.roomWidth) - x)
            height: Math.max(0, Math.min(board.height, board.originY + board.roomHeight) - y)
            readonly property real offsetX: x - board.originX
            readonly property real offsetY: y - board.originY
            readonly property real boardWidth: board.roomWidth
            readonly property real boardHeight: board.roomHeight
            onOffsetXChanged: requestPaint()
            onOffsetYChanged: requestPaint()
            onBoardWidthChanged: requestPaint()
            onBoardHeightChanged: requestPaint()
            onPaint: {
                const ctx = getContext("2d")
                ctx.clearRect(0, 0, width, height)
                const w = Math.min(width, boardWidth - offsetX)
                const h = Math.min(height, boardHeight - offsetY)
                const cell = board.cell
                // Below four pixels, draw a coarser grid aligned with the real cells.
                const exponent = Math.log2(cell)
                const spacing = cell >= 4 ? cell : Math.pow(2, exponent + Math.ceil(2 - exponent))
                ctx.fillStyle = "#f8f8f5"
                ctx.fillRect(0, 0, w, h)
                ctx.strokeStyle = "#acb4b8"
                ctx.beginPath()
                for (let x = -(offsetX % spacing); x < w; x += spacing) {
                    ctx.moveTo(Math.floor(x) + 0.5, 0); ctx.lineTo(Math.floor(x) + 0.5, h)
                }
                for (let y = -(offsetY % spacing); y < h; y += spacing) {
                    ctx.moveTo(0, Math.floor(y) + 0.5); ctx.lineTo(w, Math.floor(y) + 0.5)
                }
                ctx.stroke()
                ctx.fillStyle = "#acb4b8"
                if (offsetX + w >= boardWidth) ctx.fillRect(w - 1, 0, 1, h)
                if (offsetY + h >= boardHeight) ctx.fillRect(0, h - 1, w, 1)
            }
        }
        MouseArea {
            anchors.fill: surface
            enabled: grid.canExpand
            acceptedButtons: Qt.RightButton
            onWheel: wheel => wheel.accepted = false
            onClicked: roomMenu.popup()
            z: 1
        }
        Menu {
            id: roomMenu
            MenuItem {
                text: qsTr("Espandi stanza…")
                onTriggered: {
                    expansion.targetRoom = board.roomName
                    expansion.side = "right"
                    amount.text = "1"
                    expansion.open()
                }
            }
        }
        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.LeftButton
            preventStealing: true
            cursorShape: pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor
            property point lastPosition
            onPressed: mouse => lastPosition = Qt.point(mouse.x, mouse.y)
            onPositionChanged: mouse => {
                if (!pressed) return
                board.pan = Qt.point(board.pan.x + mouse.x - lastPosition.x, board.pan.y + mouse.y - lastPosition.y)
                lastPosition = Qt.point(mouse.x, mouse.y)
            }
            onWheel: wheel => {
                const steps = wheel.angleDelta.y ? wheel.angleDelta.y / 120 : wheel.pixelDelta.y / 100
                const next = Math.min(8, board.zoom * Math.pow(1.2, steps))
                if (!(next > 0) || next === board.zoom) return
                const ratio = next / board.zoom
                const x = wheel.x - (wheel.x - board.originX) * ratio
                const y = wheel.y - (wheel.y - board.originY) * ratio
                board.zoom = next
                board.pan = Qt.point(board.pan.x + x - board.originX, board.pan.y + y - board.originY)
            }
        }
    }
    Label {
        visible: grid.ready
        text: qsTr("%1 × %2 quadretti").arg(grid.columns).arg(grid.rows)
    }
    Dialog {
        id: expansion
        parent: Overlay.overlay
        anchors.centerIn: parent
        modal: true
        title: qsTr("Espandi stanza")
        property string targetRoom
        property string side: "right"
        readonly property bool horizontal: side === "left" || side === "right"
        readonly property bool valid: grid.canExpand && grid.room.name === targetRoom && amount.acceptableInput
        contentItem: ColumnLayout {
            spacing: 10
            Label { text: qsTr("Lato da espandere") }
            RowLayout {
                Repeater {
                    model: [{side: "left", label: qsTr("← Sinistra")}, {side: "top", label: qsTr("↑ Alto")},
                            {side: "bottom", label: qsTr("↓ Basso")}, {side: "right", label: qsTr("→ Destra")}]
                    delegate: Button {
                        required property var modelData
                        text: modelData.label
                        highlighted: expansion.side === modelData.side
                        onClicked: expansion.side = modelData.side
                    }
                }
            }
            Label { text: qsTr("Quadretti da aggiungere") }
            TextField {
                id: amount
                Layout.fillWidth: true
                selectByMouse: true
                inputMethodHints: Qt.ImhDigitsOnly
                validator: IntValidator { bottom: 1; top: 2147483647 }
                onAccepted: if (expansion.valid) expansion.accept()
            }
            Label {
                font.bold: true
                text: expansion.valid ? qsTr("%1 × %2 → %3 × %4").arg(grid.columns).arg(grid.rows)
                    .arg(grid.columns + (expansion.horizontal ? Number(amount.text) : 0))
                    .arg(grid.rows + (expansion.horizontal ? 0 : Number(amount.text))) : "—"
            }
        }
        footer: DialogButtonBox {
            Button { text: qsTr("Annulla"); DialogButtonBox.buttonRole: DialogButtonBox.RejectRole }
            Button { text: qsTr("Espandi"); enabled: expansion.valid; DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole }
        }
        onAccepted: if (valid) grid.expansionRequested(targetRoom, side, Number(amount.text))
    }
}
