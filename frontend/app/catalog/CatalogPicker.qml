pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: picker
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(480, parent.width - 24)
    height: Math.min(510, parent.height - 24)
    modal: true
    footer: DialogButtonBox {
        Button { text: qsTr("Annulla"); DialogButtonBox.buttonRole: DialogButtonBox.RejectRole }
    }
    property var entries: []
    property var chooseEntry
    function selectFrom(heading, options, callback) {
        title = heading
        entries = options
        chooseEntry = callback
        search.clear()
        open()
        search.forceActiveFocus()
    }
    contentItem: ColumnLayout {
        TextField {
            id: search
            objectName: "catalogPickerSearch"
            Layout.fillWidth: true
            placeholderText: qsTr("Cerca per nome o identificativo")
            Accessible.name: placeholderText
        }
        ListView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: {
                const query = search.text.trim().toLowerCase()
                return picker.entries.filter(e => (e.label + " " + e.id).toLowerCase().includes(query))
            }
            ScrollBar.vertical: ScrollBar {}
            delegate: ItemDelegate {
                required property var modelData
                objectName: "catalogPick_" + modelData.id
                width: ListView.view.width
                text: modelData.label
                onClicked: {
                    picker.close()
                    picker.chooseEntry(modelData.id)
                }
            }
        }
    }
}
