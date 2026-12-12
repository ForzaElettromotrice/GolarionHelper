pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Golarion.App

ColumnLayout {
    id: grid
    property var paletteProfile: null
    required property var room
    property var tokenSheets: ({})
    property bool canExpand: false
    property var editLayers: [canExpand, canExpand, canExpand]
    property bool movePieces: false
    property bool canDraw: false
    property bool canAddText: false
    readonly property bool annotationPlane: canEditLayer || (activeLayer === 2 && !!room.assigned)
    signal annotationRequested(bool isText, int layer, string color, var points, string text)
    signal annotationTransformed(bool isText, string id, real x, real y, real size)
    readonly property bool canEditLayer: !!editLayers[activeLayer]
    readonly property bool canMoveLayer: canEditLayer || (activeLayer === 2 && movePieces)
    readonly property var selectableLayers: [0, 1, 2].filter(i => editLayers[i] || (i === 2 && (movePieces || (room.assigned && (canDraw || canAddText)))))
    onSelectableLayersChanged: if (!selectableLayers.includes(activeLayer)) activeLayer = selectableLayers[0] ?? 0
    signal expansionRequested(string roomName, string side, int count)
    signal imagePlacementRequested(string imageId, real cellX, real cellY, real imageWidth, real imageHeight)
    signal imageMoveRequested(string placementId, real cellX, real cellY)
    signal imageResizeRequested(string placementId, real imageWidth, real imageHeight)
    signal imageRotateRequested(string placementId, real angle)
    signal imageReorderRequested(string placementId, bool forward)
    signal imageFlipRequested(string placementId)
    signal imageDeleteRequested(string placementId)
    signal tokenEditRequested(string placementId, int action, var value)
    signal previewRequested(url source)
    signal imageLayerRequested(string placementId, int layer)
    property int activeLayer: 0
    readonly property var layerNames: [qsTr("Mappa"), qsTr("Master"), qsTr("Player")]
    onActiveLayerChanged: selectedPlacement = ""
    readonly property var activeImages: (room.images ?? []).filter(i => (i.layer ?? 0) === activeLayer)
    property string selectedPlacement: ""
    property var pendingEdits: ({})
    function rejectAnnotationEdit(id) { annotationEditor.discardPending(id) }
    function finishEdit(id) {
        if (!pendingEdits[id]) return
        const next = Object.assign({}, pendingEdits)
        delete next[id]
        pendingEdits = next
    }
    onRoomChanged: {
        const images = room.images ?? []
        if (!images.some(image => image.placementId === selectedPlacement && (image.layer ?? 0) === activeLayer)) selectedPlacement = ""
        for (const id of Object.keys(pendingEdits)) {
            const image = images.find(i => i.placementId === id)
            const move = pendingEdits[id]
            if (!image || (move.angle !== undefined ? image.angle !== move.fromAngle : move.width !== undefined
                ? image.width !== move.fromWidth || image.height !== move.fromHeight
                : image.x !== move.fromX || image.y !== move.fromY)) finishEdit(id)
        }
    }
    Keys.onDeletePressed: event => {
        if (canEditLayer && selectedPlacement && !event.isAutoRepeat) imageDeleteRequested(selectedPlacement)
        else event.accepted = false
    }
    function overlaps(x, y, w, h) {
        return w > 0 && h > 0 && x < room.right + 1 && y < room.bottom + 1 && x + w > room.left && y + h > room.top
    }
    function dropImage(imageId, scenePoint, w, h, modifiers) {
        const pos = board.mapFromItem(null, scenePoint)
        if (!visible || !ready || !canEditLayer || !board.contains(pos)) return
        const rawX = room.left + (pos.x - board.originX) / board.cell
        const rawY = room.top + (pos.y - board.originY) / board.cell
        const snap = !(modifiers & Qt.AltModifier)
        const x = snap ? Math.floor(rawX) : rawX, y = snap ? Math.floor(rawY) : rawY
        if (overlaps(x, y, w, h)) imagePlacementRequested(imageId, x, y, w, h)
    }
    onCanExpandChanged: if (!canExpand) { selectedPlacement = ""; roomMenu.close(); expansion.close() }
    readonly property bool ready: room.name !== undefined
    readonly property real columns: ready ? room.right - room.left + 1 : 0
    readonly property real rows: ready ? room.bottom - room.top + 1 : 0
    spacing: 8
    RowLayout {
        Layout.fillWidth: true
        Label {
            Layout.fillWidth: true
            font.bold: true
            textFormat: Text.PlainText
            text: grid.ready ? qsTr("Stanza: %1").arg(grid.room.name) : qsTr("In attesa della stanza…")
        }
        Repeater {
            model: grid.layerNames
            delegate: Button {
                required property int index
                required property string modelData
                text: modelData
                visible: grid.ready && grid.selectableLayers.length > 0
                enabled: grid.selectableLayers.includes(index)
                highlighted: grid.activeLayer === index
                Accessible.selected: highlighted
                onClicked: grid.activeLayer = index
            }
        }
        Button {
            id: rulerButton
            parent: board
            anchors { left: parent.left; top: parent.top; margins: 8 }
            z: 6
            objectName: "roomRulerButton"
            visible: grid.ready
            text: qsTr("Righello")
            checkable: true
            ToolTip.visible: hovered
            ToolTip.text: qsTr("Righello (R). Tieni premuto il sinistro per misurare. Clic destro per aggiungere una svolta.")
            Shortcut {
                sequence: "R"
                autoRepeat: false
                readonly property Item focused: grid.Window.window?.activeFocusItem ?? null
                enabled: grid.visible && grid.ready && !(focused instanceof TextInput) && !(focused instanceof TextEdit)
                onActivated: rulerButton.checked = !rulerButton.checked
            }
            onCheckedChanged: {
                ruler.checkpoints = []
                if (checked) { annotationEditor.reset(); coneButton.angle = 0; grid.selectedPlacement = "" }
            }
        }
        Button {
            id: coneButton
            objectName: "roomConeButton"
            parent: board
            anchors { left: rulerButton.left; top: rulerButton.bottom; topMargin: 3 }
            z: 6
            property int angle: 0
            text: angle === 360 ? qsTr("Cerchio") : angle ? qsTr("Cono %1°").arg(angle) : qsTr("Cono")
            highlighted: angle !== 0
            function cycle() {
                annotationEditor.reset()
                rulerButton.checked = false
                angle = angle === 0 ? 45 : angle === 45 ? 90 : angle === 90 ? 360 : 0
                grid.selectedPlacement = ""
            }
            onClicked: cycle()
            onAngleChanged: if (!angle) ruler.checkpoints = []
            ToolTip.visible: hovered
            ToolTip.text: qsTr("C: cono 45°, cono 90°, cerchio, spento. Trascina per impostare la portata.")
            Shortcut {
                sequence: "C"
                autoRepeat: false
                readonly property Item focused: grid.Window.window?.activeFocusItem ?? null
                enabled: grid.visible && grid.ready && !(focused instanceof TextInput) && !(focused instanceof TextEdit)
                onActivated: coneButton.cycle()
            }
        }
    }
    Item {
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.minimumHeight: 120
        property real zoom: 1
        property point pan: Qt.point(0, 0)
        property point panAnchor
        function beginPan(x, y) { panAnchor = Qt.point(x - pan.x, y - pan.y) }
        function dragPan(x, y) { pan = Qt.point(x - panAnchor.x, y - panAnchor.y) }
        readonly property real cell: zoom * (grid.ready ? Math.max(20, Math.min(width / grid.columns, height / grid.rows)) : 20)
        readonly property real roomWidth: grid.columns * cell
        readonly property real roomHeight: grid.rows * cell
        readonly property real originX: Math.max(0, (width - roomWidth) / 2) + pan.x
        readonly property real originY: Math.max(0, (height - roomHeight) / 2) + pan.y
        id: board
        objectName: "roomViewport"
        visible: grid.ready
        readonly property string roomName: grid.room.name ?? ""
        onRoomNameChanged: { grid.selectedPlacement = ""; annotationEditor.reset(); rulerButton.checked = false; coneButton.angle = 0; zoom = 1; pan = Qt.point(0, 0) }
        RoomAnnotationEditor {
            id: annotationEditor
            paletteProfile: grid.paletteProfile
            sampleSurface: surface
            anchors.fill: parent
            z: sampling ? 8 : 5.5
            room: grid.room; plane: grid.activeLayer
            cell: board.cell; originX: board.originX; originY: board.originY
            toolsY: coneButton.y + coneButton.height + 3
            measure: a => annotationLayers.itemAt(a.layer)?.textWidth(a) ?? 0
            onTransformed: (isText, id, x, y, size) => grid.annotationTransformed(isText, id, x, y, size)
            drawAllowed: grid.canDraw && grid.annotationPlane
            neutralAllowed: !rulerButton.checked && !coneButton.angle
            onAnnotationSelected: grid.selectedPlacement = ""
            textAllowed: grid.canAddText && grid.annotationPlane
            onActivated: { grid.selectedPlacement = ""; rulerButton.checked = false; coneButton.angle = 0 }
            onPanStarted: (x, y) => board.beginPan(x, y)
            onPanMoved: (x, y) => board.dragPan(x, y)
            onSubmitted: (isText, layer, color, points, text) => grid.annotationRequested(isText, layer, color, points, text)
        }
        MouseArea {
            anchors.fill: parent
            z: 7
            enabled: !ruler.visible && !annotationEditor.active
            acceptedButtons: Qt.MiddleButton
            preventStealing: true
            onPressed: mouse => board.beginPan(mouse.x, mouse.y)
            onPositionChanged: mouse => { if (pressed) board.dragPan(mouse.x, mouse.y) }
            onWheel: wheel => wheel.accepted = false
        }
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
        Item {
            parent: surface
            anchors.fill: parent
            clip: true
            Repeater {
                id: annotationLayers
                model: 3
                delegate: RoomAnnotationLayer {
                    required property int index
                    plane: index; z: index + 0.5
                    anchors.fill: parent
                    cell: board.cell
                    originX: board.originX - surface.x - grid.room.left * cell
                    originY: board.originY - surface.y - grid.room.top * cell
                    annotations: annotationEditor.displayed
                    draft: annotationEditor.draft
                }
            }
            Repeater {
                id: placements
                objectName: "roomImages"
                model: grid.room.images ?? []
                delegate: Image {
                    id: placedImage
                    required property var modelData
                    readonly property bool dragging: pointer.heldId !== "" && pointer.heldId === modelData.placementId
                    readonly property var pending: grid.pendingEdits[modelData.placementId]
                    source: modelData.source
                    z: modelData.layer ?? 0
                    asynchronous: true
                    rotation: rotationDrag.targetId === modelData.placementId ? rotationDrag.angle : pending?.angle ?? modelData.angle
                    mirror: modelData.flipped
                    x: ((pending?.x !== undefined ? pending.x : modelData.x + (dragging ? pointer.dx : 0)) - grid.room.left) * board.cell - surface.offsetX
                    y: ((pending?.y !== undefined ? pending.y : modelData.y + (dragging ? pointer.dy : 0)) - grid.room.top) * board.cell - surface.offsetY
                    readonly property bool resizing: resizeGrip.activeId === modelData.placementId
                    width: (pending?.width ?? (resizing ? resizeGrip.preview.width : modelData.width)) * board.cell
                    height: (pending?.height ?? (resizing ? resizeGrip.preview.height : modelData.height)) * board.cell
                    Button {
                        id: health
                        parent: board
                        z: 4
                        readonly property var presenter: grid.tokenSheets[placedImage.modelData.sheetId] ?? null
                        readonly property var hp: placedImage.modelData.token?.health
                        readonly property real leftEdge: surface.x + placedImage.x
                        readonly property real topEdge: surface.y + placedImage.y
                        enabled: !!placedImage.modelData.sheetId
                        visible: !!hp && leftEdge < surface.x + surface.width && leftEdge + placedImage.width > surface.x
                                 && topEdge < surface.y + surface.height && topEdge + placedImage.height > surface.y
                        x: Math.max(surface.x, Math.min(leftEdge + (placedImage.width - width) / 2, surface.x + surface.width - width))
                        y: Math.max(surface.y, topEdge - height)
                        height: 20
                        width: implicitContentWidth + 12
                        padding: 2
                        Accessible.name: qsTr("Modifica punti ferita")
                        text: (hp?.current ?? 0) + " / " + (hp?.max ?? 0) + (hp?.temporary?.total ? "  +" + hp.temporary.total : "")
                        background: Rectangle {
                            radius: 3; color: "#e5e9e4"; border.color: "#586452"
                            Rectangle {
                                x: 1; y: 1; height: parent.height - 2
                                width: (parent.width - 2) * Math.max(0, Math.min(1, (health.hp?.current ?? 0) / Math.max(1, health.hp?.max ?? 0)))
                                color: "#abd19e"; radius: 2
                            }
                        }
                        function openEditor(nonLethalDamage: bool) {
                            nonLethal.checked = nonLethalDamage
                            hpEditor.open()
                        }
                        onClicked: openEditor(false)
                        MouseArea {
                            anchors.fill: parent
                            acceptedButtons: Qt.RightButton
                            onClicked: health.openEditor(true)
                        }
                        onVisibleChanged: if (!visible && hpEditor.opened) hpEditor.close()
                        Popup {
                            id: hpEditor
                            y: health.height
                            focus: true
                            onOpened: { delta.clear(); delta.forceActiveFocus() }
                            contentItem: ColumnLayout {
                                TextField {
                                    id: delta
                                    placeholderText: qsTr("+ cura / − danno")
                                    validator: RegularExpressionValidator { regularExpression: /[+-][1-9][0-9]{0,9}/ }
                                    onAccepted: {
                                        const value = Number(text)
                                        if (!acceptableInput || !value || Math.abs(value) > 2147483647 || !placedImage.modelData.sheetId) return
                                        if (!placedImage.modelData.token.linked)
                                            grid.tokenEditRequested(placedImage.modelData.placementId, value > 0 ? SessionController.Heal : nonLethal.checked ? SessionController.NonLethal : SessionController.Damage, Math.abs(value))
                                        else if (!health.presenter?.sessionWritable) return
                                        else if (value > 0) health.presenter.heal(value)
                                        else health.presenter.damage(-value, nonLethal.checked)
                                        hpEditor.close()
                                    }
                                }
                                CheckBox { id: nonLethal; text: qsTr("Danni non letali") }
                            }
                        }
                    }
                    Label {
                        parent: board
                        z: 3
                        visible: !!placedImage.modelData.token?.showName && text.length > 0 &&
                                 health.leftEdge + placedImage.width > surface.x && health.leftEdge < surface.x + surface.width &&
                                 health.topEdge + placedImage.height > surface.y && health.topEdge < surface.y + surface.height
                        text: placedImage.modelData.token?.name ?? ""
                        textFormat: Text.PlainText
                        width: Math.min(implicitWidth, surface.width)
                        elide: Text.ElideRight
                        x: Math.max(surface.x, Math.min(health.leftEdge + (placedImage.width - width)/2, surface.x + surface.width - width))
                        y: Math.max(surface.y, Math.min(health.topEdge + placedImage.height, surface.y + surface.height - height))
                        padding: 3
                        color: "white"
                        background: Rectangle { radius: 3; color: "#cc24282b" }
                    }
                    Rectangle {
                        anchors.fill: parent
                        visible: grid.selectedPlacement === placedImage.modelData.placementId
                        color: "transparent"; border.color: "#2876ac"; border.width: 2
                    }
                }
            }
        }
        MouseArea {
            id: contextArea
            anchors.fill: surface
            acceptedButtons: Qt.RightButton
            onWheel: wheel => wheel.accepted = false
            onClicked: mouse => {
                let hit = null
                for (let i = placements.count - 1; i >= 0; --i) {
                    const item = placements.itemAt(i)
                    if (!item || !item.contains(item.mapFromItem(contextArea, mouse.x, mouse.y))) continue
                    if ((item.modelData.layer ?? 0) === grid.activeLayer) { hit = item; break }
                    if (!hit || item.z > hit.z) hit = item
                }
                if (!hit) {
                    if (grid.canExpand) roomMenu.popup()
                    return
                }
                const layer = hit.modelData.layer ?? 0
                if (!grid.editLayers[layer]) return
                grid.activeLayer = layer
                grid.selectedPlacement = hit.modelData.placementId
                imageMenu.popup()
            }
            z: 1
        }
        Item {
            id: resizeGrip
            z: 2
            readonly property var image: (grid.room.images ?? []).find(i => i.placementId === grid.selectedPlacement)
            property string activeId: ""
            property size preview: Qt.size(0, 0)
            readonly property real imageWidth: pending?.width ?? (activeId ? preview.width : image?.width ?? 0)
            readonly property real imageHeight: pending?.height ?? (activeId ? preview.height : image?.height ?? 0)
            readonly property var pending: grid.pendingEdits[grid.selectedPlacement]
            readonly property real edgeX: board.originX + ((pending?.x ?? image?.x ?? 0) - grid.room.left
                + imageWidth) * board.cell
            readonly property real edgeY: board.originY + ((pending?.y ?? image?.y ?? 0) - grid.room.top
                + imageHeight) * board.cell
            readonly property real rightEdge: Math.min(surface.x + surface.width, edgeX)
            readonly property real bottomEdge: Math.min(surface.y + surface.height, edgeY)
            readonly property real displayAngle: rotationDrag.targetId && rotationDrag.targetId === image?.placementId ? rotationDrag.angle : pending?.angle ?? image?.angle ?? 0
            rotation: displayAngle
            x: displayAngle ? edgeX - imageWidth * board.cell : Math.max(surface.x, edgeX - imageWidth * board.cell)
            y: displayAngle ? edgeY - imageHeight * board.cell : Math.max(surface.y, edgeY - imageHeight * board.cell)
            width: displayAngle ? imageWidth * board.cell : Math.max(0, rightEdge - x)
            height: displayAngle ? imageHeight * board.cell : Math.max(0, bottomEdge - y)
            visible: grid.canEditLayer && !!image && !pointer.heldId && !rotationDrag.targetId && width > 0 && height > 0
            component Handle: Rectangle {
                id: handle
                required property bool horizontal
                required property bool vertical
                x: horizontal ? resizeGrip.width - width : (resizeGrip.width - width) / 2
                y: vertical ? resizeGrip.height - height : (resizeGrip.height - height) / 2
                width: horizontal ? 10 : 14
                height: vertical ? 10 : 14
                radius: 2
                color: "#2876ac"; border.color: "white"
                MouseArea {
                    anchors.fill: parent
                    enabled: !resizeGrip.pending
                    cursorShape: handle.horizontal && handle.vertical ? Qt.SizeFDiagCursor : handle.horizontal ? Qt.SizeHorCursor : Qt.SizeVerCursor
                    preventStealing: true
                    property point start
                    property var original
                    onPressed: mouse => {
                        if (resizeGrip.pending || !resizeGrip.image) { mouse.accepted = false; return }
                        start = mapToItem(board, mouse.x, mouse.y)
                        original = resizeGrip.image
                        resizeGrip.preview = Qt.size(original.width, original.height)
                        resizeGrip.activeId = original.placementId
                        grid.forceActiveFocus()
                    }
                    function updateSize(mouse) {
                        const pos = mapToItem(board, mouse.x, mouse.y)
                        const ax = (pos.x - start.x) / board.cell, ay = (pos.y - start.y) / board.cell
                        const rad = original.angle * Math.PI / 180
                        const dx = ax * Math.cos(rad) + ay * Math.sin(rad), dy = ay * Math.cos(rad) - ax * Math.sin(rad)
                        const w = original.width, h = original.height
                        const snap = !(mouse.modifiers & Qt.AltModifier) && Number.isInteger(original.x) && Number.isInteger(original.y)
                        let width = w, height = h
                        if (handle.horizontal && handle.vertical) {
                            let scale = 1 + (dx*w + dy*h) / (w*w + h*h)
                            if (scale <= 0) return
                            if (snap && (dx || dy)) {
                                const horizontal = Math.max(1, Math.round(w * scale)) / w
                                const vertical = Math.max(1, Math.round(h * scale)) / h
                                scale = Math.abs(horizontal - scale) <= Math.abs(vertical - scale) ? horizontal : vertical
                            }
                            width *= scale; height *= scale
                        } else if (handle.horizontal) {
                            width = snap && dx ? Math.max(1, Math.round(w + dx)) : w + dx
                        } else {
                            height = snap && dy ? Math.max(1, Math.round(h + dy)) : h + dy
                        }
                        if (width > 0 && height > 0 && (original.angle || grid.overlaps(original.x, original.y, width, height)))
                            resizeGrip.preview = Qt.size(width, height)
                    }
                    onPositionChanged: mouse => { if (pressed && resizeGrip.activeId) updateSize(mouse) }
                    onReleased: mouse => {
                        const id = resizeGrip.activeId
                        if (id && grid.canEditLayer && resizeGrip.image?.placementId === id) {
                            updateSize(mouse)
                            const w = resizeGrip.preview.width, h = resizeGrip.preview.height
                            if (w !== original.width || h !== original.height) {
                                const next = Object.assign({}, grid.pendingEdits)
                                next[id] = {width: w, height: h, fromWidth: original.width, fromHeight: original.height}
                                grid.pendingEdits = next
                                grid.imageResizeRequested(id, w, h)
                            }
                        }
                        resizeGrip.activeId = ""
                    }
                    onCanceled: { resizeGrip.activeId = "" }
                }
            }
            Handle { objectName: "roomImageWidthGrip"; horizontal: true; vertical: false }
            Handle { objectName: "roomImageHeightGrip"; horizontal: false; vertical: true }
            Handle { objectName: "roomImageResizeGrip"; horizontal: true; vertical: true }
        }
        Row {
            id: imageTools
            z: 3
            readonly property var image: resizeGrip.image
            readonly property real centerX: board.originX + ((image?.x ?? 0) + (image?.width ?? 0)/2 - grid.room.left) * board.cell
            readonly property real centerY: board.originY + ((image?.y ?? 0) + (image?.height ?? 0)/2 - grid.room.top) * board.cell
            // Clip the oriented outline to the visible surface to locate the toolbar, not the pivot.
            readonly property var toolbarAnchor: {
                if (!image) return null
                const rad = image.angle * Math.PI / 180, c = Math.cos(rad), s = Math.sin(rad)
                const w = image.width * board.cell / 2, h = image.height * board.cell / 2
                const corner = (x, y) => Qt.point(centerX + c*x - s*y, centerY + s*x + c*y)
                let poly = [corner(-w,-h), corner(w,-h), corner(w,h), corner(-w,h)]
                for (const [axis, edge, sign] of [["x",surface.x,1], ["x",surface.x+surface.width,-1],
                                                  ["y",surface.y,1], ["y",surface.y+surface.height,-1]]) {
                    if (!poly.length) return null
                    const next = []
                    let a = poly[poly.length - 1]
                    for (const b of poly) {
                        const da = sign*(a[axis]-edge), db = sign*(b[axis]-edge)
                        if ((da >= 0) !== (db >= 0)) {
                            const t = da/(da-db)
                            next.push(Qt.point(a.x+t*(b.x-a.x), a.y+t*(b.y-a.y)))
                        }
                        if (db >= 0) next.push(b)
                        a = b
                    }
                    poly = next
                }
                if (!poly.length) return null
                const top = corner(0,-h)
                if (surface.contains(Qt.point(top.x-surface.x, top.y-surface.y))) return top
                return Qt.point(poly.reduce((v,p) => v+p.x, 0)/poly.length, poly.reduce((v,p) => v+p.y, 0)/poly.length)
            }
            x: Math.max(surface.x, Math.min((toolbarAnchor?.x ?? 0) - width/2, surface.x + surface.width - width))
            readonly property bool compact: (image?.height ?? 0)*board.cell < 4*height || (image?.width ?? 0)*board.cell < 2*width
            y: Math.max(surface.y, Math.min((toolbarAnchor?.y ?? 0) - (compact ? height : 0), surface.y + surface.height - height))
            visible: (grid.canEditLayer || !!image?.sheetId) && !!toolbarAnchor && !pointer.heldId && !resizeGrip.activeId
            spacing: 2
            component ToolFace: Rectangle {
                required property string glyph
                property bool over: false
                radius: 4
                color: !enabled ? "#eceff0" : over ? "#dcebf5" : "#f7fafc"
                border.color: enabled ? "#2876ac" : "#c2c8cc"
                Text { anchors.centerIn: parent; text: parent.glyph; font.pixelSize: 18; color: parent.enabled ? "#19394c" : "#92999e" }
            }
            ToolFace {
                visible: grid.canEditLayer
                width: 23; height: 23; glyph: "↻"; over: rotationDrag.containsMouse
                enabled: !resizeGrip.pending
                MouseArea {
                    id: rotationDrag
                    objectName: "roomImageRotateGrip"
                    anchors.fill: parent
                    hoverEnabled: true
                    preventStealing: true
                    ToolTip.visible: containsMouse && !pressed
                    ToolTip.text: qsTr("Ruota · Alt per ruotare liberamente")
                    property string targetId: ""
                    property point pressPoint
                    property point pivot
                    property real startDirection
                    property real initialAngle
                    property real rawAngle
                    property real angle
                    function applySnap(free) {
                        const value = free ? rawAngle : Math.round(rawAngle / 15) * 15
                        angle = ((value % 360) + 360) % 360
                    }
                    function updateAngle(mouse) {
                        const p = mapToItem(board, mouse.x, mouse.y)
                        if (Math.hypot(p.y - pivot.y, p.x - pivot.x) < 0.001) return
                        const direction = Math.atan2(p.y - pivot.y, p.x - pivot.x)
                        rawAngle = initialAngle + (direction - startDirection) * 180 / Math.PI
                        applySnap(mouse.modifiers & Qt.AltModifier)
                    }
                    Keys.onPressed: event => { if (targetId && event.key === Qt.Key_Alt) applySnap(true); else event.accepted = false }
                    Keys.onReleased: event => { if (targetId && event.key === Qt.Key_Alt) applySnap(false); else event.accepted = false }
                    onPressed: mouse => {
                        const p = mapToItem(board, mouse.x, mouse.y)
                        pressPoint = p
                        pivot = Qt.point(imageTools.centerX, imageTools.centerY)
                        startDirection = Math.atan2(p.y - pivot.y, p.x - pivot.x)
                        initialAngle = imageTools.image.angle
                        rawAngle = initialAngle; angle = initialAngle
                        targetId = imageTools.image.placementId
                        forceActiveFocus()
                    }
                    onPositionChanged: mouse => { if (pressed && targetId) updateAngle(mouse) }
                    onReleased: mouse => {
                        if (targetId && imageTools.image?.placementId === targetId) {
                            updateAngle(mouse)
                            const p = mapToItem(board, mouse.x, mouse.y)
                            if ((p.x !== pressPoint.x || p.y !== pressPoint.y) && angle !== initialAngle) {
                                const next = Object.assign({}, grid.pendingEdits)
                                next[targetId] = {angle: angle, fromAngle: initialAngle}
                                grid.pendingEdits = next
                                grid.imageRotateRequested(targetId, angle)
                            }
                        }
                        targetId = ""
                        grid.forceActiveFocus()
                    }
                    onCanceled: targetId = ""
                }
            }
            component ImageButton: ToolButton {
                id: tool
                width: 23; height: 23; padding: 0
                background: null
                contentItem: ToolFace { glyph: tool.text; over: tool.hovered || tool.down }
            }
            ImageButton {
                objectName: "roomImageFlipButton"
                visible: grid.canEditLayer
                text: "↔"
                enabled: !resizeGrip.pending && !rotationDrag.targetId
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Specchia in orizzontale")
                onClicked: grid.imageFlipRequested(imageTools.image.placementId)
            }
            readonly property int layerIndex: grid.activeImages.findIndex(i => i.placementId === grid.selectedPlacement)
            component LayerButton: ImageButton {
                visible: grid.canEditLayer
                required property bool forward
                text: forward ? "↑" : "↓"
                Accessible.name: forward ? qsTr("Porta avanti di un livello") : qsTr("Porta indietro di un livello")
                ToolTip.visible: hovered
                ToolTip.text: Accessible.name
                enabled: !resizeGrip.pending && !rotationDrag.targetId && imageTools.layerIndex >= 0
                         && (forward ? imageTools.layerIndex + 1 < grid.activeImages.length : imageTools.layerIndex > 0)
                onClicked: grid.imageReorderRequested(grid.selectedPlacement, forward)
            }
            LayerButton { objectName: "roomImageRaiseButton"; forward: true }
            LayerButton { objectName: "roomImageLowerButton"; forward: false }
            ImageButton {
                visible: !!imageTools.image?.sheetId
                text: "⋯"
                Accessible.name: qsTr("Opzioni token")
                onClicked: tokenMenu.open()
                Menu {
                    id: tokenMenu
                    y: parent.height
                    readonly property var token: imageTools.image?.token
                    MenuItem { text: qsTr("Mostra vita"); checkable: true; checked: !!tokenMenu.token?.showHealth; onTriggered: grid.tokenEditRequested(grid.selectedPlacement, SessionController.ShowHealth, !tokenMenu.token.showHealth) }
                    MenuItem { text: qsTr("Mostra nome"); checkable: true; checked: !!tokenMenu.token?.showName; onTriggered: grid.tokenEditRequested(grid.selectedPlacement, SessionController.ShowName, !tokenMenu.token.showName) }
                    MenuItem { text: qsTr("Collega PF alla scheda"); checkable: true; checked: !!tokenMenu.token?.linked; onTriggered: grid.tokenEditRequested(grid.selectedPlacement, SessionController.Linked, !tokenMenu.token.linked) }
                    MenuItem { text: qsTr("Cambia nome…"); onTriggered: { renameToken.placement = grid.selectedPlacement; tokenName.text = tokenMenu.token.name; renameToken.open() } }
                }
            }
        }
        Dialog {
            id: renameToken
            property string placement
            parent: Overlay.overlay
            anchors.centerIn: parent
            title: qsTr("Nome del token")
            modal: true
            standardButtons: Dialog.Ok | Dialog.Cancel
            contentItem: TextField { id: tokenName; placeholderText: qsTr("Vuoto: usa il nome della scheda"); onAccepted: renameToken.accept() }
            onOpened: { tokenName.forceActiveFocus(); tokenName.selectAll() }
            onAccepted: grid.tokenEditRequested(placement, SessionController.Name, tokenName.text)
        }
        Menu {
            id: imageMenu
            objectName: "roomImageMenu"
            Menu {
                title: qsTr("Sposta al livello")
                enabled: grid.canEditLayer && !!grid.selectedPlacement && grid.editLayers.some((editable, i) => editable && i !== grid.activeLayer)
                component Destination: MenuItem {
                    required property int destinationLayer
                    text: grid.layerNames[destinationLayer]
                    enabled: grid.canEditLayer && !!grid.selectedPlacement && !!grid.editLayers[destinationLayer] && grid.activeLayer !== destinationLayer
                    onTriggered: grid.imageLayerRequested(grid.selectedPlacement, destinationLayer)
                }
                Destination { destinationLayer: 0 }
                Destination { destinationLayer: 1 }
                Destination { destinationLayer: 2 }
            }
        }
        Menu {
            id: roomMenu
            objectName: "roomExpansionMenu"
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
            id: pointer
            anchors.fill: parent
            acceptedButtons: Qt.LeftButton
            preventStealing: true
            cursorShape: pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor
            property point lastPosition
            property string heldId: ""
            property real dx: 0
            property real dy: 0
            property point startCell
            onDoubleClicked: mouse => {
                if (!surface.contains(surface.mapFromItem(board, mouse.x, mouse.y))) return
                let hit = null
                for (let i = placements.count - 1; i >= 0; --i) {
                    const item = placements.itemAt(i)
                    if (item && (item.modelData.layer ?? 0) === grid.activeLayer && item.contains(item.mapFromItem(board, mouse.x, mouse.y))) {
                        hit = item
                        break
                    }
                }
                if (hit && hit.status === Image.Ready) {
                    heldId = ""
                    grid.previewRequested(hit.source)
                }
            }
            function updateOffset(mouse) {
                const x = (mouse.x - lastPosition.x) / board.cell, y = (mouse.y - lastPosition.y) / board.cell
                const snap = !(mouse.modifiers & Qt.AltModifier) && (x || y)
                dx = snap ? Math.round(startCell.x + x) - startCell.x : x
                dy = snap ? Math.round(startCell.y + y) - startCell.y : y
            }
            onPressed: mouse => {
                lastPosition = Qt.point(mouse.x, mouse.y)
                heldId = ""; dx = 0; dy = 0
                let selected = ""
                if (surface.contains(surface.mapFromItem(board, mouse.x, mouse.y))) {
                    for (let i = placements.count - 1; i >= 0; --i) {
                        const item = placements.itemAt(i)
                        if (item && (item.modelData.layer ?? 0) === grid.activeLayer && item.contains(item.mapFromItem(board, mouse.x, mouse.y))) {
                            if (item.pending) return
                            if (grid.canMoveLayer || item.modelData.sheetId) selected = item.modelData.placementId
                            if (!grid.canMoveLayer) break
                            startCell = Qt.point(item.modelData.x, item.modelData.y)
                            heldId = item.modelData.placementId
                            break
                        }
                    }
                }
                grid.selectedPlacement = selected
                if (heldId) grid.forceActiveFocus()
            }
            onReleased: mouse => {
                if (!heldId) return
                updateOffset(mouse)
                const image = (grid.room.images ?? []).find(i => i.placementId === heldId)
                if (grid.canMoveLayer && image && (dx || dy)) {
                    const x = image.x + dx, y = image.y + dy
                    if (image.angle || grid.overlaps(x, y, image.width, image.height)) {
                        const next = Object.assign({}, grid.pendingEdits)
                        next[heldId] = { x: x, y: y, fromX: image.x, fromY: image.y }
                        grid.pendingEdits = next
                        grid.imageMoveRequested(heldId, x, y)
                    }
                }
                heldId = ""
            }
            onCanceled: heldId = ""
            onPositionChanged: mouse => {
                if (!pressed) return
                if (heldId) { updateOffset(mouse); return }
                board.pan = Qt.point(board.pan.x + mouse.x - lastPosition.x, board.pan.y + mouse.y - lastPosition.y)
                lastPosition = Qt.point(mouse.x, mouse.y)
            }
            onWheel: wheel => {
                if (heldId || rotationDrag.targetId || resizeGrip.activeId) return
                const steps = wheel.angleDelta.y ? wheel.angleDelta.y / 120 : wheel.pixelDelta.y / 100
                if (wheel.modifiers & Qt.ControlModifier) {
                    const layers = grid.selectableLayers
                    const index = layers.indexOf(grid.activeLayer)
                    if (index >= 0 && steps !== 0)
                        grid.activeLayer = layers[Math.max(0, Math.min(layers.length - 1, index + Math.sign(steps)))]
                    return
                }
                const next = Math.min(8, board.zoom * Math.pow(1.2, steps))
                if (!(next > 0) || next === board.zoom) return
                const ratio = next / board.zoom
                const x = wheel.x - (wheel.x - board.originX) * ratio
                const y = wheel.y - (wheel.y - board.originY) * ratio
                board.zoom = next
                board.pan = Qt.point(board.pan.x + x - board.originX, board.pan.y + y - board.originY)
            }
        }
        MouseArea {
            id: ruler
            objectName: "roomRuler"
            anchors.fill: parent
            z: 5
            visible: rulerButton.checked || coneButton.angle !== 0
            clip: true
            acceptedButtons: Qt.LeftButton | Qt.RightButton | Qt.MiddleButton
            preventStealing: true
            cursorShape: Qt.CrossCursor
            property var checkpoints: []
            readonly property bool measured: checkpoints.length > 0
            property point endCell
            function cellAt(x, y) {
                return Qt.point(Math.max(grid.room.left, Math.min(grid.room.right, grid.room.left + Math.floor((x - board.originX) / board.cell))),
                                Math.max(grid.room.top, Math.min(grid.room.bottom, grid.room.top + Math.floor((y - board.originY) / board.cell))))
            }
            function center(p) {
                return Qt.point(board.originX + (p.x - grid.room.left + 0.5) * board.cell,
                                board.originY + (p.y - grid.room.top + 0.5) * board.cell)
            }
            readonly property point b: center(endCell)
            readonly property real meters: {
                let steps = 0, diagonals = 0
                for (let i = 0; i < checkpoints.length; ++i) {
                    const p = checkpoints[i], q = checkpoints[i + 1] ?? endCell
                    const dx = Math.abs(p.x - q.x), dy = Math.abs(p.y - q.y)
                    steps += Math.max(dx, dy)
                    diagonals += Math.min(dx, dy)
                }
                return 1.5 * (steps + Math.floor(diagonals / 2))
            }
            onPressed: mouse => {
                if (mouse.button === Qt.MiddleButton) {
                    board.beginPan(mouse.x, mouse.y)
                    return
                }
                const cell = cellAt(mouse.x, mouse.y)
                if (mouse.button === Qt.LeftButton && surface.contains(surface.mapFromItem(board, mouse.x, mouse.y))) {
                    endCell = cell
                    checkpoints = [cell]
                } else if (mouse.button === Qt.RightButton && rulerButton.checked && measured && (mouse.buttons & Qt.LeftButton)) {
                    endCell = cell
                    const last = checkpoints[checkpoints.length - 1]
                    if (last.x !== cell.x || last.y !== cell.y) checkpoints = checkpoints.concat([cell])
                }
            }
            onPositionChanged: mouse => {
                if (mouse.buttons & Qt.MiddleButton) board.dragPan(mouse.x, mouse.y)
                else if (measured && (mouse.buttons & Qt.LeftButton)) endCell = cellAt(mouse.x, mouse.y)
            }
            onReleased: mouse => { if (mouse.button === Qt.LeftButton) checkpoints = [] }
            onCanceled: checkpoints = []
            onWheel: wheel => wheel.accepted = false
            Canvas {
                x: surface.x; y: surface.y; width: surface.width; height: surface.height
                visible: coneButton.angle !== 0 && ruler.measured
                readonly property point apex: ruler.measured ? ruler.center(ruler.checkpoints[0]) : Qt.point(0, 0)
                readonly property point tip: ruler.b
                readonly property int angle: coneButton.angle
                onVisibleChanged: if (visible) requestPaint()
                onApexChanged: requestPaint()
                onTipChanged: requestPaint()
                onAngleChanged: requestPaint()
                onXChanged: requestPaint()
                onYChanged: requestPaint()
                onPaint: {
                    const ctx = getContext("2d")
                    ctx.clearRect(0, 0, width, height)
                    const dx = tip.x - apex.x, dy = tip.y - apex.y
                    const radius = Math.hypot(dx, dy)
                    if (!visible || !radius) return
                    const axis = Math.atan2(dy, dx), half = angle * Math.PI / 360
                    const cx = apex.x - x, cy = apex.y - y
                    ctx.beginPath()
                    if (angle === 360) {
                        ctx.arc(cx, cy, radius, 0, 2 * Math.PI)
                    } else {
                        ctx.moveTo(cx, cy)
                        ctx.arc(cx, cy, radius, axis - half, axis + half)
                    }
                    ctx.closePath()
                    ctx.fillStyle = "rgba(40,118,172,0.25)"
                    ctx.fill()
                    ctx.strokeStyle = "#2876ac"
                    ctx.lineWidth = 2
                    ctx.stroke()
                }
            }
            Repeater {
                model: ruler.checkpoints
                delegate: Item {
                    required property point modelData
                    required property int index
                    readonly property point start: ruler.center(modelData)
                    readonly property point end: ruler.center(ruler.checkpoints[index + 1] ?? ruler.endCell)
                    x: start.x; y: start.y
                    Rectangle {
                        y: -height / 2; height: 3
                        width: Math.hypot(parent.end.x - parent.start.x, parent.end.y - parent.start.y)
                        transformOrigin: Item.Left
                        rotation: Math.atan2(parent.end.y - parent.start.y, parent.end.x - parent.start.x) * 180 / Math.PI
                        color: "#2876ac"
                    }
                    Rectangle { x: -4; y: -4; width: 8; height: 8; radius: 4; color: "#2876ac"; border.color: "white" }
                }
            }
            Rectangle { visible: ruler.measured; x: ruler.b.x - 4; y: ruler.b.y - 4; width: 8; height: 8; radius: 4; color: "#2876ac"; border.color: "white" }
            Label {
                visible: ruler.measured
                x: Math.max(0, Math.min(ruler.width - width, ruler.b.x + 8))
                y: Math.max(0, Math.min(ruler.height - height, ruler.b.y - height - 4))
                text: qsTr("%1 m").arg(ruler.meters.toLocaleString(Qt.locale("it_IT"), "f", ruler.meters % 1 ? 1 : 0))
                color: "white"; padding: 4
                background: Rectangle { radius: 3; color: "#214359" }
            }
        }
    }
    Label {
        visible: grid.ready
        text: qsTr("%1 × %2 quadretti").arg(grid.columns).arg(grid.rows)
    }
    Label {
        visible: grid.room.imageLoadFailed === true
        text: qsTr("Impossibile caricare una o più immagini della stanza.")
        color: "#a12d32"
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
