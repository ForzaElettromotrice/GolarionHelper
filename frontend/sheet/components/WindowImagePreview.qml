import QtQuick
import QtQuick.Controls

Popup {
    id: picturePreview
    property url picture
    onClosed: picture = ""
    parent: Overlay.overlay
    popupType: Popup.Item
    width: parent ? parent.width : 0
    height: parent ? parent.height : 0
    padding: 0
    modal: true
    focus: true
    closePolicy: Popup.CloseOnEscape
    background: Rectangle { color: "#171717" }
    contentItem: Item {
        Image {
            anchors.fill: parent
            source: picturePreview.visible ? picturePreview.picture : ""
            fillMode: Image.PreserveAspectFit
        }
        MouseArea { anchors.fill: parent; onClicked: picturePreview.close() }
        Button {
            anchors { top: parent.top; right: parent.right; margins: 8 }
            text: "×"
            Accessible.name: qsTr("Chiudi anteprima")
            onClicked: picturePreview.close()
        }
    }
}
