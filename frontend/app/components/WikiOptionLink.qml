import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

AbstractButton {
    id: link
    Layout.fillWidth: true
    Accessible.role: Accessible.Link
    contentItem: Label {
        text: link.text
        wrapMode: Text.Wrap
        textFormat: Text.PlainText
        font.underline: true
        color: link.hovered || link.visualFocus ? "#173c63" : "#315b83"
    }
    HoverHandler { cursorShape: Qt.PointingHandCursor }
}
