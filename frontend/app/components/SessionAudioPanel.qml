pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Golarion.App

Frame {
    id: mix
    required property SessionController controller
    objectName: "sessionAudioPanel"
    visible: controller.canManageAudio || controller.audioTrackIds.length > 0
    function targetAt(pos) {
        for (let i=0; i<rows.count; ++i) {
            const row = rows.itemAt(i)
            if (row && row.contains(row.mapFromItem(null,pos))) return row.modelData
        }
        return ""
    }
    function dropAsset(asset,pos) {
        if (!controller.canManageAudio || !contains(mapFromItem(null,pos))) return
        const target = targetAt(pos)
        controller.insertAudio(asset,target ? SessionController.Replace : SessionController.Add,target)
    }
    contentItem: ColumnLayout {
        Label { text: qsTr("Audio della partita"); font.bold: true }
        Repeater {
            id: rows
            model: mix.controller.audioTrackIds
            RoomAudioPlayer {
                id: row
                required property string modelData
                readonly property var state: mix.controller.audioStates[modelData] ?? ({})
                Layout.fillWidth: true
                audioId: modelData
                trackName: state.name ?? ""
                playback: state.output ?? null
                canEdit: mix.controller.canManageAudio
                playing: !!state.playing
                paused: !!state.paused
                looping: !!state.loop
                onPlayRequested: mix.controller.controlAudio(modelData, SessionController.Play)
                onPauseRequested: mix.controller.controlAudio(modelData, SessionController.Pause)
                onStopRequested: mix.controller.controlAudio(modelData, SessionController.Stop)
                onSeekRequested: ms => mix.controller.controlAudio(modelData, SessionController.Seek, ms)
                onLoopRequested: mix.controller.controlAudio(modelData, SessionController.Loop, !looping ? 1 : 0)
                onTrackDropped: pos => {
                    if (!mix.contains(mix.mapFromItem(null,pos))) mix.controller.controlAudio(modelData, SessionController.Remove)
                    else {
                        const target=mix.targetAt(pos)
                        if (target && target!==modelData) mix.controller.controlAudio(modelData, SessionController.ReplaceTarget,0,target)
                    }
                }
                Label {
                    parent: Overlay.overlay
                    visible: row.dragging
                    readonly property point cursor: visible && parent ? parent.mapFromItem(null,row.dragPoint) : Qt.point(0,0)
                    x: cursor.x+12; y: cursor.y+10; padding: 6
                    text: row.trackName; textFormat: Text.PlainText
                    background: Rectangle { radius: 4; color: "#fafbfc"; border.color: "#52768e" }
                }
            }
        }
        Label {
            visible: mix.controller.canManageAudio
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            padding: 8
            objectName: "audioAddZone"
            text: qsTr("+   Trascina qui una traccia")
            background: Rectangle { radius: 5; color: "#edf1f4"; border.color: "#adbcc6" }
        }
    }
}
