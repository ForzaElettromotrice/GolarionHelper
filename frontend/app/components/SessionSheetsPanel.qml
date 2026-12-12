pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs as Dialogs
import QtQuick.Layouts
import Golarion.App

Frame {
    id: panel
    required property SessionController controller
    readonly property var tree: controller.sheetList
    readonly property bool ready: tree.folders !== undefined
    property var collapsed: []
    property string destination: ""
    property string contextFileId: ""
    property var selectedEntry: null
    readonly property var contextFile: contextFileId ? ((tree.sheets ?? []).find(s => s.id === contextFileId) ?? (tree.images ?? []).find(i => i.id === contextFileId) ?? (tree.audio ?? []).find(a => a.id === contextFileId)) : null
    property bool creatingFolder: false
    property Item draggedRow: null
    signal audioDropped(string asset, point scenePoint)
    signal imageDropped(string imageId, point scenePoint, real width, real height, int modifiers)
    readonly property Item dropTarget: draggedRow ? targetAt(draggedRow.pointer) : null
    readonly property var folderParents: new Map((tree.folders ?? []).map(f => [f.id, f.parentId || ""]))

    padding: 12

    function canMoveTo(folderId) {
        if (!draggedRow || !controller.canManageSheets || draggedRow.modelData.parentId === folderId) return false
        for (let ancestor = folderId; ancestor; ancestor = folderParents.get(ancestor))
            if (ancestor === draggedRow.modelData.id) return false
        return true
    }

    function targetAt(position) {
        if (rootHeading.contains(rootHeading.mapFromItem(null, position)))
            return canMoveTo("") ? rootHeading : null
        const pos = treeRows.mapFromItem(null, position)
        const target = treeRows.childAt(pos.x, pos.y)
        return target?.modelData?.folder && canMoveTo(target.modelData.id) ? target : null
    }

    component DropHighlight: Rectangle {
        anchors.fill: parent
        visible: panel.dropTarget === parent
        color: "#2052768e"
        border.color: "#52768e"
        radius: 3
    }

    function visibleRows() {
        const children = new Map()
        function append(entry, parentId, folder, image = false, audio = false) {
            const key = parentId || ""
            if (!children.has(key)) children.set(key, [])
            children.get(key).push({ id: entry.id, name: entry.name, parentId: key, folder: folder, image: image, audio: audio, pixelWidth: entry.pixelWidth, pixelHeight: entry.pixelHeight })
        }
        for (const entry of tree.folders || []) append(entry, entry.parentId, true)
        for (const entry of tree.sheets || []) append(entry, entry.folderId, false)
        for (const entry of tree.images || []) append(entry, entry.folderId, false, true)
        for (const entry of tree.audio || []) append(entry, entry.folderId, false, false, true)
        for (const entries of children.values())
            entries.sort((a, b) => Number(b.folder) - Number(a.folder) || a.name.localeCompare(b.name))
        const rows = []
        function visit(parentId, ancestorBranches) {
            const siblings = children.get(parentId) || []
            for (let i = 0; i < siblings.length; ++i) {
                const entry = siblings[i]
                entry.branches = ancestorBranches.concat(i + 1 < siblings.length)
                rows.push(entry)
                if (entry.folder && panel.collapsed.indexOf(entry.id) < 0) visit(entry.id, entry.branches)
            }
        }
        visit("", [])
        return rows
    }

    contentItem: ColumnLayout {
        spacing: 6
        Label {
            id: rootHeading
            objectName: "sheetTreeRoot"
            Layout.fillWidth: true
            padding: 4
            text: qsTr("Libreria della partita · Cartella principale")
            font.weight: Font.DemiBold
            DropHighlight {}
        }
        Label {
            visible: !panel.ready || rows.count === 0
            text: panel.ready ? qsTr("Nessun elemento visibile.") : qsTr("In attesa dell’elenco…")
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
                    readonly property point pointer: drag.centroid.scenePosition
                    width: treeRows.width
                    leftPadding: 8 + modelData.branches.length * 22
                    Repeater {
                        model: row.modelData.branches
                        Rectangle {
                            required property int index
                            required property bool modelData
                            x: 12 + index * 22
                            width: 1
                            visible: modelData || index === row.modelData.branches.length - 1
                            height: modelData ? row.height : Math.floor(row.height / 2) + 1
                            color: "#a9afb3"
                        }
                    }
                    Rectangle {
                        x: row.leftPadding - 18
                        y: Math.floor(row.height / 2)
                        width: 12; height: 1; color: "#a9afb3"
                    }
                    text: (modelData.folder ? (panel.collapsed.includes(modelData.id) ? "▸  " : "▾  ") : modelData.image ? qsTr("Immagine · ") : modelData.audio ? qsTr("Audio · ") : "") + modelData.name
                    font.weight: modelData.folder ? Font.DemiBold : Font.Normal
                    onDoubleClicked: if (modelData.audio && panel.controller.canManageAudio) panel.controller.insertAudio(modelData.id, SessionController.Solo)
                    onClicked: {
                        if (modelData.image || modelData.audio) return
                        if (!modelData.folder) { panel.controller.openSessionSheet(modelData.id); return }
                        const id = modelData.id
                        panel.collapsed = panel.collapsed.includes(id) ? panel.collapsed.filter(x => x !== id) : panel.collapsed.concat([id])
                    }
                    contentItem: Label { text: row.text; font: row.font; textFormat: Text.PlainText; elide: Text.ElideRight }
                    DropHighlight {}
                    DragHandler {
                        id: drag
                        enabled: panel.controller.canManageSheets || (row.modelData.audio && panel.controller.canManageAudio) || (!row.modelData.audio && !row.modelData.folder && panel.controller.capabilities.editLayers.some(Boolean))
                        target: null
                        acceptedButtons: Qt.LeftButton
                        onGrabChanged: (transition, point) => {
                            if (transition === PointerDevice.GrabExclusive) {
                                panel.draggedRow = row
                            } else if (panel.draggedRow === row && transition === PointerDevice.UngrabExclusive) {
                                const target = panel.targetAt(point.scenePosition)
                                if (target) panel.controller.moveSessionEntry(row.modelData.id, target === rootHeading ? "" : target.modelData.id)
                                else if (row.modelData.audio && panel.controller.canManageAudio) panel.audioDropped(row.modelData.id, point.scenePosition)
                                else if (row.modelData.image && panel.controller.capabilities.editLayers.some(Boolean)) panel.imageDropped(row.modelData.id, point.scenePosition, row.modelData.pixelWidth / 100, row.modelData.pixelHeight / 100, panel.controller.keyboardModifiers())
                                else if (!row.modelData.folder && !row.modelData.audio && !row.modelData.image && panel.controller.capabilities.editLayers.some(Boolean)) panel.imageDropped(row.modelData.id, point.scenePosition, 1, 1, panel.controller.keyboardModifiers())
                                panel.draggedRow = null
                            } else if (panel.draggedRow === row && transition === PointerDevice.CancelGrabExclusive) {
                                panel.draggedRow = null
                            }
                        }
                    }
                }
            }
        }
    }

    Label {
        parent: Overlay.overlay
        visible: !!panel.draggedRow
        readonly property point pointer: visible && parent ? parent.mapFromItem(null, panel.draggedRow.pointer) : Qt.point(0, 0)
        x: pointer.x + 12
        y: pointer.y + 10
        z: 1
        padding: 6
        text: panel.draggedRow?.modelData.name ?? ""
        textFormat: Text.PlainText
        background: Rectangle { radius: 4; color: "#fafbfc"; border.color: "#52768e" }
    }

    TapHandler {
        parent: panel
        enabled: panel.ready && (panel.controller.canManageSheets || panel.controller.canImportImages || panel.controller.capabilities.importAudio)
        acceptedButtons: Qt.RightButton
        onTapped: (point, button) => {
            const pos = treeRows.mapFromItem(panel, point.position)
            const row = treeRows.childAt(pos.x, pos.y)
            const entry = row?.modelData
            panel.selectedEntry = entry ?? null
            if (entry && !entry.folder) {
                if (!panel.controller.canManageSheets) return
                panel.contextFileId = entry.id
                sheetMenu.popup()
            } else if (entry?.folder || rootHeading.contains(rootHeading.mapFromItem(panel, point.position))) {
                panel.contextFileId = ""
                panel.destination = entry?.id ?? ""
                folderMenu.popup()
            }
        }
    }
    Menu {
        id: folderMenu
        objectName: "sheetCreationMenu"
        MenuItem { objectName: "createSheetAction"; visible: panel.controller.canManageSheets; height: visible ? implicitHeight : 0; text: qsTr("Nuova scheda"); onTriggered: panel.askName(false) }
        MenuItem { objectName: "createFolderAction"; visible: panel.controller.canManageSheets; height: visible ? implicitHeight : 0; text: qsTr("Nuova cartella"); onTriggered: panel.askName(true) }
        MenuItem {
            objectName: "importImageAction"
            text: qsTr("Importa immagine…")
            visible: panel.controller.canImportImages
            height: visible ? implicitHeight : 0
            onTriggered: imagePicker.open()
        }
        MenuItem {
            objectName: "importAudioAction"
            text: qsTr("Importa audio…")
            visible: panel.controller.capabilities.importAudio
            height: visible ? implicitHeight : 0
            onTriggered: audioPicker.open()
        }
        MenuItem {
            objectName: "deleteSessionFolderAction"
            text: qsTr("Elimina")
            visible: panel.controller.canManageSheets && !!panel.selectedEntry
            enabled: visible
            height: visible ? implicitHeight : 0
            onTriggered: removal.open()
        }
    }
    Menu {
        id: sheetMenu
        objectName: "sheetActionsMenu"
        MenuItem {
            objectName: "duplicateSheetAction"
            text: qsTr("Duplica")
            visible: panel.controller.canManageSheets && (panel.tree.sheets ?? []).some(s => s.id === panel.contextFileId)
            enabled: visible
            height: visible ? implicitHeight : 0
            onTriggered: panel.controller.duplicateSessionSheet(panel.contextFileId)
        }
        MenuItem {
            objectName: "editSheetAccessAction"
            text: qsTr("Modifica accesso")
            visible: panel.controller.canManageSheets && !!panel.contextFile
            enabled: visible
            height: visible ? implicitHeight : 0
            onTriggered: if (visible) accessDialog.open()
        }
        MenuItem {
            text: qsTr("Elimina")
            objectName: "deleteSessionFileAction"
            visible: panel.controller.canManageSheets && !!panel.contextFile
            enabled: visible
            height: visible ? implicitHeight : 0
            onTriggered: removal.open()
        }
    }
    Dialogs.FileDialog {
        id: imagePicker
        title: qsTr("Importa immagine nella libreria")
        nameFilters: [qsTr("Immagini (*.png *.jpg *.jpeg *.webp *.gif)"), qsTr("Tutti i file (*)")]
        onAccepted: panel.controller.importSessionImage(selectedFile, panel.destination)
    }
    Dialogs.FileDialog {
        id: audioPicker
        title: qsTr("Importa audio nella libreria")
        nameFilters: [qsTr("Audio (*.wav *.mp3 *.ogg *.opus)"), qsTr("Tutti i file (*)")]
        onAccepted: panel.controller.importSessionAudio(selectedFile, panel.destination)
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
            if (!panel.controller.canManageSheets) { folderMenu.close(); sheetMenu.close(); prompt.close(); removal.close() }
        }
    }
    SheetAccessDialog {
        id: accessDialog
        controller: panel.controller
        fileEntry: panel.contextFile
    }
    Dialog {
        id: removal
        objectName: "deleteEntryDialog"
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(380, parent.width - 24)
        modal: true
        title: panel.selectedEntry?.folder ? qsTr("Elimina cartella") : panel.selectedEntry?.image ? qsTr("Elimina immagine") : panel.selectedEntry?.audio ? qsTr("Elimina audio") : qsTr("Elimina scheda")
        standardButtons: Dialog.Yes | Dialog.Cancel
        onOpened: standardButton(Dialog.Cancel).forceActiveFocus()
        onAccepted: if (panel.controller.canManageSheets && panel.selectedEntry)
                        panel.controller.deleteSessionEntry(panel.selectedEntry.id)
        Label {
            width: parent.width
            wrapMode: Text.WordWrap
            textFormat: Text.PlainText
            text: panel.selectedEntry?.folder ? qsTr("Eliminare «%1» e tutto il suo contenuto?").arg(panel.selectedEntry.name)
                                              : panel.selectedEntry?.image ? qsTr("Eliminare l’immagine «%1»?").arg(panel.selectedEntry.name)
                                              : panel.selectedEntry?.audio ? qsTr("Eliminare il file audio «%1»?").arg(panel.selectedEntry.name)
                                              : qsTr("Eliminare la scheda «%1»?").arg(panel.selectedEntry?.name ?? "")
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
