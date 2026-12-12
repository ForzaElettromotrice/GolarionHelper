pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    id: disclosure
    required property string body
    property bool expanded: false
    spacing: 2
    onBodyChanged: expanded = false
    Label {
        id: preview
        Layout.fillWidth: true
        text: disclosure.body
        textFormat: Text.PlainText
        font.pixelSize: 16
        wrapMode: Text.Wrap
        maximumLineCount: disclosure.expanded ? 2147483647 : 3
        elide: Text.ElideRight
    }
    Button {
        objectName: disclosure.objectName + "Toggle"
        visible: disclosure.expanded || preview.truncated
        flat: true
        text: disclosure.expanded ? qsTr("Leggi di meno") : qsTr("Leggi di più")
        font.underline: true
        onClicked: disclosure.expanded = !disclosure.expanded
    }
}
