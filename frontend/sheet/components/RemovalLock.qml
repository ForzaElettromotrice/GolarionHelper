import QtQuick
import QtQuick.Controls

ToolButton {
    id: control
    property bool prominentHeading: false
    implicitWidth: 32
    implicitHeight: 32
    readonly property color ink: control.prominentHeading
        ? (checked ? "#ffffff" : "#cccccc")
        : (checked ? "#1769aa" : "#555555")
    padding: 0
    checkable: true
    ToolTip.visible: hovered
    ToolTip.text: Accessible.name
    background: Item {}
    contentItem: Item {
        Rectangle {
            x: control.checked ? 13 : 10
            y: (parent.height - 32) / 2 + 5.5
            width: 10; height: 13
            radius: 5
            color: "transparent"
            border.width: 2
            border.color: control.ink
            rotation: control.checked ? 35 : 0
        }
        Rectangle {
            x: 7; y: (parent.height - 32) / 2 + 14.5
            width: 16; height: 12
            radius: 2
            color: control.ink
            Rectangle { anchors.centerIn: parent; width: 2; height: 5; radius: 1; color: control.prominentHeading ? "#181818" : "white" }
        }
    }
}
