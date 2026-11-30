pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Golarion.App

Frame {
    id: panel
    required property SessionController controller
    readonly property var tree: controller.sheetList
    readonly property bool ready: tree.folders !== undefined
    property var collapsed: []
    property string destination: ""
    property bool creatingFolder: false

    padding: 12

    function visibleRows() {
        const children = new Map()
        function append(entry, parentId, folder) {
            const key = parentId || ""
            if (!children.has(key)) children.set(key, [])
            children.get(key).push({ id: entry.id, name: entry.name, parentId: key, folder: folder })
        }
        for (const entry of tree.folders || []) append(entry, entry.parentId, true)
        for (const entry of tree.sheets || []) append(entry, entry.folderId, false)
        for (const entries of children.values())
            entries.sort((a, b) => Number(b.folder) - Number(a.folder) || a.name.localeCompare(b.name))
        const rows = []
        function visit(parentId, depth) {
            for (const entry of children.get(parentId) || []) {
                entry.depth = depth
                rows.push(entry)
                if (entry.folder && panel.collapsed.indexOf(entry.id) < 0) visit(entry.id, depth + 1)
            }
        }
        visit("", 0)
        return rows
    }

    contentItem: ColumnLayout {
        spacing: 6
        Label { text: qsTr("Schede della partita"); font.weight: Font.DemiBold }
        Label {
            visible: !panel.ready || rows.count === 0
            text: panel.ready ? qsTr("Nessuna scheda o cartella visibile.") : qsTr("In attesa dell’elenco…")
        }
        Column {
            id: treeRows
            Layout.fillWidth: true
            Repeater {
                id: rows
                model: panel.visibleRows()
                delegate: ItemDelegate {
                    id: row
                    objectName: "sessionTreeRow"
                    required property var modelData
                    width: treeRows.width
                    leftPadding: 6 + modelData.depth * 18
                    text: (modelData.folder ? (panel.collapsed.includes(modelData.id) ? "▸  " : "▾  ") : "") + modelData.name
                    font.weight: modelData.folder ? Font.DemiBold : Font.Normal
                    onClicked: {
                        if (!modelData.folder) return
                        const id = modelData.id
                        panel.collapsed = panel.collapsed.includes(id) ? panel.collapsed.filter(x => x !== id) : panel.collapsed.concat([id])
                    }
                    contentItem: Label { text: row.text; font: row.font; textFormat: Text.PlainText; elide: Text.ElideRight }
                }
            }
        }
        Label {
            visible: panel.ready && panel.controller.canManageSheets
            text: qsTr("Clic destro per creare una scheda o una cartella.")
            font.italic: true
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
        }
    }

    TapHandler {
        parent: panel
        enabled: panel.ready && panel.controller.canManageSheets
        acceptedButtons: Qt.RightButton
        onTapped: (point, button) => {
            const pos = treeRows.mapFromItem(panel, point.position)
            const row = treeRows.childAt(pos.x, pos.y)
            const entry = row ? row.modelData : null
            panel.destination = entry ? (entry.folder ? entry.id : entry.parentId) : ""
            menu.popup()
        }
    }
    Menu {
        id: menu
        objectName: "sheetCreationMenu"
        MenuItem { objectName: "createSheetAction"; text: qsTr("Nuova scheda"); onTriggered: panel.askName(false) }
        MenuItem { text: qsTr("Nuova cartella"); onTriggered: panel.askName(true) }
    }
    function askName(folder) {
        if (!controller.canManageSheets) return
        creatingFolder = folder
        nameField.clear()
        prompt.open()
    }
    Connections {
        target: panel.controller
        function onCanManageSheetsChanged() {
            if (!panel.controller.canManageSheets) { menu.close(); prompt.close() }
        }
    }
    Dialog {
        id: prompt
        objectName: "sheetNameDialog"
        parent: Overlay.overlay
        anchors.centerIn: parent
        modal: true
        title: panel.creatingFolder ? qsTr("Nuova cartella") : qsTr("Nuova scheda")
        standardButtons: Dialog.Ok | Dialog.Cancel
        onOpened: nameField.forceActiveFocus()
        onAccepted: {
            if (panel.creatingFolder) panel.controller.createSessionFolder(nameField.text, panel.destination)
            else panel.controller.createSessionSheet(nameField.text, panel.destination)
            panel.collapsed = panel.collapsed.filter(id => id !== panel.destination)
        }
        Binding { target: prompt.standardButton(Dialog.Ok); property: "enabled"; value: nameField.text.trim().length > 0 }
        TextField {
            id: nameField
            objectName: "sheetNameInput"
            placeholderText: qsTr("Nome")
            onAccepted: if (text.trim().length > 0) prompt.accept()
        }
    }
}
