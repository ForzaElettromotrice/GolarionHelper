pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs as Dialogs
import Golarion.App

Item {
    id: editor
    required property var room
    required property int plane
    required property bool drawAllowed
    required property bool textAllowed
    required property real cell
    required property real originX
    required property real originY
    required property real toolsY
    required property var measure
    required property Item sampleSurface
    property var paletteProfile
    property var recentColors: paletteProfile?.recentInkColors ?? []
    property bool sampling: false
    RoomTools { id: tools }
    function chooseColor(value) {
        ink = value
        const key = ink.toString()
        if (paletteProfile) paletteProfile.rememberInkColor(key)
        else recentColors = [key].concat(recentColors.filter(c => c !== key)).slice(0,5)
    }
    required property bool neutralAllowed
    signal annotationSelected()
    signal transformed(bool isText, string id, real x, real y, real size)
    signal activated()
    signal panStarted(real x, real y)
    signal panMoved(real x, real y)
    readonly property bool active: pencil.checked || typeTool.checked
    signal submitted(bool isText, int layer, string color, var points, string text)
    property color ink: "#242424"
    property var samples: []
    property string selectedId: ""
    property var pending: ({})
    readonly property var displayed: (room.annotations ?? []).map(a => pending[a.id]?.after ?? a)
    readonly property var selected: displayed.find(a => a.id === selectedId)
    function discardPending(id) {
        if (!pending[id]) return
        const next = Object.assign({}, pending)
        delete next[id]
        pending = next
    }
    function sameGeometry(a,b) {
        return a.size === b.size && a.points[0].x === b.points[0].x && a.points[0].y === b.points[0].y
    }
    onRoomChanged: {
        for (const id of Object.keys(pending)) {
            const authoritative = (room.annotations ?? []).find(a => a.id === id)
            if (!authoritative || !sameGeometry(authoritative, pending[id].before)) discardPending(id)
        }
    }
    property var preview: null
    property var original: null
    property point press
    readonly property var draft: preview ?? (samples.length ? {layer: plane, isText: false, color: ink.toString(), points: samples} : null)
    function bounds(a) {
        const p = a.points[0]
        if (!a.isText) {
            let left=p.x, right=p.x, top=p.y, bottom=p.y
            for (const q of a.points) {
                left=Math.min(left,q.x); right=Math.max(right,q.x)
                top=Math.min(top,q.y); bottom=Math.max(bottom,q.y)
            }
            const pad = Math.max(1,cell*a.size)/2
            return Qt.rect(originX+(left-room.left)*cell-pad, originY+(top-room.top)*cell-pad,
                           (right-left)*cell+2*pad,(bottom-top)*cell+2*pad)
        }
        return Qt.rect(originX + (p.x-room.left)*cell, originY + (p.y-room.top)*cell,
                       Math.max(2, measure(a)), Math.max(2, Math.round(cell*a.size)*1.2))
    }
    function hit(x,y) {
        const entries = displayed
        for (let i = entries.length-1; i >= 0; --i) {
            const a = entries[i]
            if (a.layer !== plane || (a.isText ? !textAllowed : !drawAllowed || typeTool.checked)) continue
            const b = bounds(a)
            const margin = a.isText ? 0 : 4
            if (x < b.x-margin || x > b.x+b.width+margin || y < b.y-margin || y > b.y+b.height+margin) continue
            if (a.isText) return a
            const px = (x-originX)/cell + room.left, py = (y-originY)/cell + room.top
            let u = a.points[0]
            for (const v of a.points) {
                const dx=v.x-u.x, dy=v.y-u.y, len=dx*dx+dy*dy
                const t=len ? Math.max(0,Math.min(1,((px-u.x)*dx+(py-u.y)*dy)/len)) : 0
                if (Math.hypot(px-u.x-t*dx,py-u.y-t*dy) <= a.size/2 + margin/cell) return a
                u=v
            }
        }
        return null
    }
    function previewGeometry(a, points, size) {
        if (tools.overlaps(room.left,room.right,room.top,room.bottom,points,a.isText,size,a.aspect ?? 1))
            preview = Object.assign({}, a, {points:points, size:size})
    }
    function finish() {
        if (preview && original && !sameGeometry(preview, original)) {
            const next = Object.assign({}, pending)
            next[original.id] = {before: original, after: preview}
            pending = next
            transformed(original.isText, original.id, preview.points[0].x, preview.points[0].y, preview.size)
        }
        preview = null; original = null
    }
    function cancel() {
        samples = []
        selectedId = ""; original = null; preview = null
        input.visible = false
    }
    function reset() { sampling = false; pencil.checked = false; typeTool.checked = false; cancel() }
    onPlaneChanged: cancel()
    onDrawAllowedChanged: if (!drawAllowed && pencil.checked) reset()
    onTextAllowedChanged: if (!textAllowed && typeTool.checked) reset()
    function pos(x, y) {
        return Qt.point((x-originX)/cell + room.left, (y-originY)/cell + room.top)
    }
    MouseArea {
        anchors.fill: parent
        visible: editor.active || (editor.neutralAllowed && (editor.drawAllowed || editor.textAllowed))
        acceptedButtons: Qt.LeftButton | Qt.MiddleButton
        preventStealing: true
        cursorShape: pencil.checked ? Qt.CrossCursor : typeTool.checked ? Qt.IBeamCursor : Qt.OpenHandCursor
        onPressed: mouse => {
            if (mouse.button === Qt.MiddleButton) { editor.panStarted(mouse.x, mouse.y); return }
            if (mouse.x < editor.originX || mouse.y < editor.originY ||
                mouse.x >= editor.originX + (editor.room.right-editor.room.left+1)*editor.cell ||
                mouse.y >= editor.originY + (editor.room.bottom-editor.room.top+1)*editor.cell) {
                editor.selectedId = ""; mouse.accepted = editor.active; return
            }
            const p = editor.pos(mouse.x, mouse.y)
            if (pencil.checked) editor.samples = [p]
            else {
                const found = editor.hit(mouse.x, mouse.y)
                editor.selectedId = found?.id ?? ""
                if (found) {
                    editor.annotationSelected()
                    input.visible = false
                    if (editor.pending[found.id]) return
                    editor.original = found; editor.press = Qt.point(mouse.x,mouse.y)
                    return
                }
                if (typeTool.checked) {
                    input.anchorCell = p; input.clear(); input.visible = true; input.forceActiveFocus()
                } else mouse.accepted = false
            }
        }
        function append(x, y, finalPoint) {
            if (!editor.samples.length || editor.samples.length >= 2048) return
            const p = editor.pos(x, y), last = editor.samples[editor.samples.length-1]
            const d = Math.hypot(p.x-last.x, p.y-last.y)
            if (d && (finalPoint || d * editor.cell >= 2)) editor.samples = editor.samples.concat([p])
        }
        onPositionChanged: mouse => {
            if (mouse.buttons & Qt.MiddleButton) editor.panMoved(mouse.x, mouse.y)
            else if (mouse.buttons & Qt.LeftButton) {
                if (editor.original) {
                    const a=editor.original, dx=(mouse.x-editor.press.x)/editor.cell, dy=(mouse.y-editor.press.y)/editor.cell
                    editor.previewGeometry(a, a.points.map(p => Qt.point(p.x+dx,p.y+dy)), a.size)
                } else append(mouse.x, mouse.y, false)
            }
        }
        onReleased: mouse => {
            if (mouse.button !== Qt.LeftButton) return
            if (editor.original) { editor.finish(); return }
            if (!editor.samples.length) return
            append(mouse.x, mouse.y, true)
            editor.submitted(false, editor.plane, editor.ink.toString(), editor.samples, "")
            editor.samples = []
        }
        onCanceled: editor.cancel()
        onWheel: wheel => wheel.accepted = false
    }
    Rectangle {
        id: outline
        readonly property var annotation: editor.preview ?? editor.selected
        readonly property rect box: annotation ? editor.bounds(annotation) : Qt.rect(0,0,0,0)
        visible: !!annotation && !pencil.checked && (typeTool.checked || editor.neutralAllowed) &&
                 (annotation.isText ? editor.textAllowed : editor.drawAllowed)
        x: box.x-2; y: box.y-2; width: box.width+4; height: box.height+4
        color: "transparent"; border.color: "#387599"
        Rectangle {
            objectName: "roomTextResizeHandle"
            x: parent.width-(outline.annotation?.isText ? width/2 : 0)
            y: parent.height-(outline.annotation?.isText ? height/2 : 0)
            width: 10; height: width; color: "white"; border.color: parent.border.color
            MouseArea {
                anchors.fill: parent; anchors.margins: -2
                cursorShape: Qt.SizeFDiagCursor; preventStealing: true
                property point start
                onPressed: mouse => {
                    if (editor.pending[editor.selectedId]) return
                    editor.original = editor.selected
                    start = mapToItem(editor, mouse.x, mouse.y)
                }
                onPositionChanged: mouse => {
                    if (!pressed || !editor.original) return
                    const p = mapToItem(editor, mouse.x, mouse.y), b = editor.bounds(editor.original)
                    const factor = 1 + ((p.x-start.x)*b.width + (p.y-start.y)*b.height)/(b.width*b.width+b.height*b.height)
                    const a=editor.original
                    const size=Math.max(a.isText ? 0.1 : 0.005,Math.min(8,a.size*factor))
                    if (a.isText) editor.previewGeometry(a,a.points,size)
                    else {
                        const x=editor.room.left+(b.x-editor.originX)/editor.cell
                        const y=editor.room.top+(b.y-editor.originY)/editor.cell
                        editor.previewGeometry(a,a.points.map(q => Qt.point(x+(q.x-x)*size/a.size,y+(q.y-y)*size/a.size)),size)
                    }
                }
                onReleased: editor.finish()
                onCanceled: editor.cancel()
            }
        }
    }
    TextField {
        id: input
        objectName: "roomTextInput"
        visible: false
        property point anchorCell
        x: Math.max(0, Math.min(parent.width-width, editor.originX + (anchorCell.x-editor.room.left)*editor.cell))
        y: Math.max(0, Math.min(parent.height-height, editor.originY + (anchorCell.y-editor.room.top)*editor.cell))
        placeholderText: qsTr("Testo · Invio per confermare")
        maximumLength: 256
        Keys.onEscapePressed: { visible = false; editor.forceActiveFocus() }
        onAccepted: {
            if (text.trim().length && editor.textAllowed) editor.submitted(true, editor.plane, "#242424", [anchorCell], text)
            visible = false
            editor.forceActiveFocus()
        }
    }
    Column {
        x: 8; y: editor.toolsY; spacing: 3
        Button {
            id: pencil
            visible: editor.drawAllowed
            objectName: "roomPencil"
            text: qsTr("Matita")
            contentItem: Item {
                implicitWidth: caption.implicitWidth + inkSwatch.width + 2
                implicitHeight: Math.max(caption.implicitHeight, inkSwatch.height)
                Label {
                    id: caption
                    anchors.centerIn: parent
                    anchors.horizontalCenterOffset: (inkSwatch.width + 2)/2
                    text: pencil.text
                    font: pencil.font
                }
                AbstractButton {
                    id: inkSwatch
                    objectName: "roomInkColor"
                    anchors.right: caption.left; anchors.rightMargin: 2
                    anchors.verticalCenter: caption.verticalCenter
                    width: 12; height: width
                    Accessible.name: qsTr("Colore della matita")
                    background: Rectangle { color: editor.ink; border.color: "#777777" }
                    onClicked: palette.open()
                }
            }
            checkable: true
            onCheckedChanged: {
                editor.cancel()
                if (checked) { typeTool.checked = false; editor.activated() }
            }
        }
        Button {
            id: typeTool
            objectName: "roomTextTool"
            visible: editor.textAllowed
            text: qsTr("Testo (T)")
            checkable: true
            onCheckedChanged: {
                editor.cancel()
                if (checked) { pencil.checked = false; editor.activated() }
            }
            Shortcut {
                sequence: "T"; autoRepeat: false
                readonly property Item focused: editor.Window.window?.activeFocusItem ?? null
                enabled: editor.visible && editor.textAllowed && !(focused instanceof TextInput) && !(focused instanceof TextEdit)
                onActivated: typeTool.checked = !typeTool.checked
            }
        }
    }
    Popup {
        id: palette
        x: inkSwatch.mapToItem(editor,0,0).x
        y: Math.min(editor.height-height, inkSwatch.mapToItem(editor,0,inkSwatch.height).y + 3)
        contentItem: Column {
            spacing: 4
            Label { text: qsTr("Colori recenti"); visible: editor.recentColors.length > 0 }
            Row {
                spacing: 4
                Repeater {
                    model: editor.recentColors
                    delegate: AbstractButton {
                        required property string modelData
                        width: 24; height: width
                        Accessible.name: modelData
                        background: Rectangle { color: parent.modelData; border.color: "#777" }
                        onClicked: { editor.chooseColor(modelData); palette.close() }
                    }
                }
            }
            Button {
                text: qsTr("Scegli colore…")
                onClicked: { palette.close(); picker.selectedColor = editor.ink; picker.open() }
            }
            Button {
                objectName: "roomPickColor"
                text: qsTr("Preleva dalla stanza")
                onClicked: { palette.close(); editor.sampling = true }
            }
        }
    }
    MouseArea {
        anchors.fill: parent
        visible: editor.sampling && editor.drawAllowed
        cursorShape: Qt.CrossCursor
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        Shortcut { sequence: "Escape"; enabled: editor.sampling; onActivated: editor.sampling = false }
        onClicked: mouse => {
            editor.sampling = false
            if (mouse.button !== Qt.LeftButton) return
            const s = editor.sampleSurface, p = mapToItem(s,mouse.x,mouse.y)
            if (!s.contains(p)) return
            const u=p.x/s.width, v=p.y/s.height
            s.grabToImage(result => {
                const color = tools.pixel(result.image,u,v)
                if (color) editor.chooseColor(color)
            })
        }
    }
    Dialogs.ColorDialog {
        id: picker
        title: qsTr("Colore della matita")
        options: Dialogs.ColorDialog.DontUseNativeDialog | Dialogs.ColorDialog.NoEyeDropperButton
        onAccepted: editor.chooseColor(selectedColor)
    }
}
