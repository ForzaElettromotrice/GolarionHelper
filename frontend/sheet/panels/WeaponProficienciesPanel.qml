pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls

Column {
    id: root
    required property var names
    spacing: 8

    Label {
        width: root.width
        height: 42
        leftPadding: 12
        verticalAlignment: Text.AlignVCenter
        text: qsTr("Competenze nelle armi")
        font.pixelSize: 20
        font.bold: true
        color: "white"
        background: Rectangle { color: "#181818" }
    }
    Label {
        objectName: "emptyWeaponProficiencies"
        visible: root.names.length === 0
        width: root.width
        text: qsTr("Nessuna competenza registrata.")
        color: "#666666"
        wrapMode: Text.Wrap
    }
    Column {
        visible: root.names.length > 0
        width: root.width
        spacing: 4
        Repeater {
            model: root.names
            delegate: Label {
                required property string modelData
                objectName: "weaponProficiency_" + modelData
                width: root.width
                padding: 8
                leftPadding: 10
                rightPadding: 10
                text: modelData
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                font.pixelSize: 15
                color: "#253947"
                background: Rectangle {
                    color: "#f2f5f7"
                    border.color: "#c6cfd5"
                    radius: 4
                }
            }
        }
    }
}
