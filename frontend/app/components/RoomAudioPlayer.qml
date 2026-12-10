pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Frame {
    id: player
    required property string audioId
    required property string trackName
    required property bool canEdit
    property var playback: null
    property bool playing: false
    property bool paused: false
    signal playRequested()
    signal pauseRequested()
    signal stopRequested()
    signal seekRequested(real positionMs)
    property bool looping: false
    signal loopRequested()
    signal trackDropped(point scenePoint)
    readonly property bool dragging: mover.active
    readonly property point dragPoint: mover.centroid.scenePosition
    function timeLabel(milliseconds) {
        const s = Math.floor(milliseconds / 1000)
        return Math.floor(s / 60) + ":" + String(s % 60).padStart(2, "0")
    }
    visible: canEdit || !!audioId
    padding: 12
    background: Rectangle { radius: 8; color: "#f7f8fa"; border.color: "#b5bfc6" }

    contentItem: ColumnLayout {
        spacing: 6
        RowLayout {
            Layout.fillWidth: true
            Label { text: "♫"; font.pixelSize: 20; color: "#41586a" }
            Label {
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                font.weight: Font.DemiBold
                textFormat: Text.PlainText
                elide: Text.ElideRight
                objectName: "audioDragHandle"
                text: player.trackName
                DragHandler {
                    id: mover
                    target: null
                    enabled: player.canEdit
                    onGrabChanged: (transition, point) => {
                        if (transition === PointerDevice.UngrabExclusive) player.trackDropped(point.scenePosition)
                    }
                }
            }
            ToolButton {
                objectName: "audioLoop"
                text: "↻"
                highlighted: player.looping
                enabled: player.canEdit
                Accessible.name: qsTr("Ripeti traccia")
                Accessible.checkable: true
                Accessible.checked: player.looping
                onClicked: player.loopRequested()
                ToolTip.visible: hovered
                ToolTip.text: player.looping ? qsTr("Disattiva ripetizione") : qsTr("Ripeti a fine traccia")
            }
            ToolButton {
                objectName: "roomAudioPlay"
                readonly property bool showsPause: player.playing && !player.playback?.finished
                text: showsPause ? "Ⅱ" : "▶"
                Accessible.name: showsPause ? qsTr("Pausa") : player.paused ? qsTr("Riprendi") : qsTr("Riproduci")
                enabled: player.canEdit && !!player.audioId && player.playback?.duration > 0 && !player.playback?.failed
                onClicked: showsPause ? player.pauseRequested() : player.playRequested()
            }
            ToolButton {
                objectName: "roomAudioStop"
                text: "■"; Accessible.name: qsTr("Ferma")
                enabled: player.canEdit && (player.playing || player.paused)
                onClicked: player.stopRequested()
            }
        }
        RowLayout {
            Layout.fillWidth: true
            Label { text: player.playback?.duration ? player.timeLabel(timeline.pressed ? timeline.value : player.playback.position) : "–:––"; color: "#657783" }
            Slider {
                id: timeline
                objectName: "roomAudioTimeline"
                Layout.fillWidth: true
                enabled: player.canEdit && !!player.audioId && player.playback?.duration > 0 && !player.playback?.failed
                to: Math.max(1, player.playback?.duration ?? 0)
                Accessible.name: qsTr("Posizione nella traccia")
                property real pending: -1
                property string dragTrack
                onMoved: {
                    if (pressed) pending = value
                    else if (enabled) player.seekRequested(Math.round(value))
                }
                onPressedChanged: {
                    if (pressed) { pending = -1; dragTrack = player.audioId }
                    else if (pending >= 0 && enabled && dragTrack === player.audioId) {
                        player.seekRequested(Math.round(pending))
                        pending = -1
                    }
                }
                Binding {
                    target: timeline; property: "value"
                    when: !timeline.pressed
                    value: player.playback?.position ?? 0
                    restoreMode: Binding.RestoreNone
                }
            }
            Label { text: player.playback?.duration ? player.timeLabel(player.playback.duration) : "–:––"; color: "#657783" }
        }
        RowLayout {
            visible: !!player.audioId && !!player.playback
            ToolButton {
                text: player.playback?.muted ? qsTr("Riattiva") : qsTr("Muto")
                onClicked: player.playback.muted = !player.playback.muted
                Accessible.name: qsTr("Audio personale")
            }
            Slider {
                Layout.fillWidth: true
                Accessible.name: qsTr("Volume personale")
                value: player.playback?.volume ?? 1
                onMoved: player.playback.volume = value
            }
        }
        Label { visible: !!player.playback?.failed; text: qsTr("Audio non disponibile"); color: "#a12d32" }
    }
}
