pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Page {
    id: page
    required property var editor
    required property string classId
    required property string archetypeId
    property bool initiallyEnglish: false
    property var classDocument: null
    signal featureRequested(string featureId)
    readonly property bool english: language.checked
    readonly property var result: classDocument ? ({}) : editor.openDefinition("class", classId)
    readonly property var owner: classDocument ?? (result.document ? JSON.parse(result.document) : ({}))
    readonly property var article: (owner.wikiArticle?.archetypes ?? []).find(a => a.id === archetypeId)
    padding: width < 500 ? 16 : 28

    function nameOf(entry) { return (english && entry?.sourceName) || entry?.name || "" }
    function bodyOf(entry) { return (english && entry?.sourceDescription) || entry?.description || "" }

    component Body: Label {
        Layout.fillWidth: true
        textFormat: Text.PlainText
        wrapMode: Text.Wrap
        font.pixelSize: 16
    }
    ScrollView {
        id: scroll
        anchors.fill: parent
        contentWidth: availableWidth
        clip: true
        ColumnLayout {
            width: Math.min(scroll.availableWidth - 12, 760)
            x: (scroll.availableWidth - width) / 2
            spacing: 12
            Body { text: page.nameOf(page.owner.wikiArticle); color: "#526479" }
            Body {
                objectName: "wikiArchetypeTitle"
                text: page.nameOf(page.article)
                font.pixelSize: page.width < 500 ? 32 : 40
                font.bold: true
            }
            CheckBox {
                id: language
                objectName: "wikiArchetypeEnglish"
                visible: !!page.article
                checked: page.initiallyEnglish
                text: qsTr("Mostra il testo in inglese")
            }
            Body {
                objectName: "wikiArchetypeIntroduction"
                text: page.result.error || (page.article ? page.bodyOf(page.article) : qsTr("Archetipo non disponibile."))
            }
            Repeater {
                model: page.article?.features ?? []
                delegate: ColumnLayout {
                    id: feature
                    required property var modelData
                    required property int index
                    Layout.fillWidth: true
                    spacing: 4
                    Rectangle {
                        Layout.fillWidth: true
                        visible: feature.modelData.level > 0 &&
                            (feature.index === 0 || page.article.features[feature.index - 1].level !== feature.modelData.level)
                        implicitHeight: bar.implicitHeight + 10
                        color: "#dce7f1"
                        Label { id: bar; x: 8; anchors.verticalCenter: parent.verticalCenter; font.bold: true; text: qsTr("%1° livello").arg(feature.modelData.level) }
                    }
                    Body { text: page.nameOf(feature.modelData); font.bold: true }
                    Body { text: page.bodyOf(feature.modelData); visible: text.length > 0 }
                    Repeater {
                        model: feature.modelData.relations ?? []
                        delegate: ColumnLayout {
                            id: relation
                            required property var modelData
                            Layout.fillWidth: true
                            spacing: 0
                            readonly property string caption: (modelData.kind === "alter" ? qsTr("Modifica") : qsTr("Sostituisce")) + " · " + page.nameOf(modelData)
                            WikiOptionLink {
                                visible: !!relation.modelData.featureId
                                text: relation.caption
                                objectName: "wikiArchetypeFeature_" + (relation.modelData.featureId ?? "")
                                onClicked: page.featureRequested(relation.modelData.featureId)
                            }
                            Body { visible: !relation.modelData.featureId; text: relation.caption; color: "#526479" }
                        }
                    }
                }
            }
            Body {
                visible: !!page.article?.sources?.length
                text: (page.article?.sources ?? []).join(" · ")
                color: "#526479"
                font.pixelSize: 14
            }
        }
    }
}
