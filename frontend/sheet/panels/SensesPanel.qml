pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls

Column {
    id: root
    required property var senses
    visible: senses.length > 0
    spacing: 8
    readonly property var names: ({
        lowLightVision: qsTr("Visione crepuscolare"), darkvision: qsTr("Scurovisione"),
        scent: qsTr("Fiuto"), tremorsense: qsTr("Percezione tellurica"),
        blindsense: qsTr("Percezione cieca"), blindsight: qsTr("Vista cieca")
    })
    Label {
        width: root.width
        height: 42
        leftPadding: 12
        verticalAlignment: Text.AlignVCenter
        text: qsTr("Sensi")
        font.pixelSize: 20
        font.bold: true
        color: "white"
        background: Rectangle { color: "#181818" }
    }
    Column {
        width: root.width
        spacing: 4
        Repeater {
            model: root.senses
            delegate: Rectangle {
                id: senseRow
                required property var modelData
                width: root.width
                implicitHeight: labels.implicitHeight + 16
                color: "#f2f5f7"
                border.color: "#c6cfd5"
                radius: 4
                Column {
                    id: labels
                    x: 10; y: 8
                    width: senseRow.width - 20
                    spacing: 3
                    Label {
                        width: labels.width
                        text: root.names[senseRow.modelData.sense]
                        textFormat: Text.PlainText
                        wrapMode: Text.Wrap
                        font.pixelSize: 15
                        color: "#253947"
                    }
                    Repeater {
                        model: senseRow.modelData.grants
                        delegate: Label {
                            objectName: "senseGrant_" + modelData.id
                            required property var modelData
                            width: labels.width
                            textFormat: Text.PlainText
                            wrapMode: Text.Wrap
                            font.pixelSize: 12
                            color: "#666666"
                            text: [modelData.source, modelData.rangeUnits == null ? "" :
                                Number(modelData.rangeUnits * 1.5).toLocaleString(Qt.locale("it_IT"), "f", 1) + " m",
                                modelData.condition].filter(Boolean).join(" · ")
                        }
                    }
                }
            }
        }
    }
}
