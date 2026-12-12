pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Page {
    id: page
    required property var editor
    required property string category
    property var featArticles: []
    property bool initiallyEnglish: false
    signal featRequested(string featId, bool english)
    required property string entryId
    readonly property string prefix: category === "feat" ? "wikiFeat" : "wikiSpell"
    readonly property var result: editor.openDefinition(category, entryId)
    readonly property var definition: result.document ? JSON.parse(result.document) : ({})
    readonly property var article: definition.wikiArticle ?? ({})
    padding: width < 500 ? 16 : 28

    ScrollView {
        id: scroll
        anchors.fill: parent
        contentWidth: availableWidth
        clip: true
        ColumnLayout {
            x: (scroll.availableWidth - width) / 2
            width: Math.min(scroll.availableWidth, 760)
            spacing: 14
            Label {
                objectName: page.prefix + "Title"
                Layout.fillWidth: true
                font.pixelSize: 32
                font.bold: true
                wrapMode: Text.Wrap
                textFormat: Text.PlainText
                text: language.checked ? page.article.sourceName : (page.definition.name ?? "")
            }
            CheckBox {
                id: language
                checked: page.initiallyEnglish
                objectName: page.prefix + "English"
                visible: !!page.article.sourceDescription
                text: qsTr("Mostra il testo in inglese")
            }
            Label {
                Layout.fillWidth: true
                visible: text.length > 0
                text: (language.checked ? page.article.sourceSummary : page.article.summary) ?? ""
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                font.italic: true
            }
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: 1
                color: page.palette.mid
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 4
                Repeater {
                    model: page.article.facts ?? []
                    delegate: Label {
                        required property var modelData
                        required property int index
                        objectName: page.prefix + "Fact" + index
                        Layout.fillWidth: true
                        textFormat: Text.StyledText
                        wrapMode: Text.Wrap
                        font.pixelSize: 16
                        function escapeText(value) {
                            return String(value ?? "").replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;")
                        }
                        function renderPart(part) {
                            const label = escapeText(language.checked ? part.sourceText : part.text)
                            if (!part.featId || !page.featArticles.some(entry => entry.id === part.featId))
                                return label
                            return '<a href="feat:' + encodeURIComponent(part.featId) + '">' + label + '</a>'
                        }
                        onLinkActivated: link => {
                            if (link.startsWith("feat:"))
                                page.featRequested(decodeURIComponent(link.slice(5)), language.checked)
                        }
                        HoverHandler { cursorShape: parent.hoveredLink ? Qt.PointingHandCursor : Qt.ArrowCursor }
                        text: "<b>" + escapeText(language.checked ? modelData.sourceName : modelData.name)
                              + ":</b> " + (modelData.parts ? modelData.parts.map(renderPart).join("")
                                                          : escapeText(language.checked ? modelData.sourceDescription : modelData.description))
                    }
                }
            }
            Label {
                Layout.fillWidth: true
                Layout.topMargin: 4
                font.pixelSize: 20
                font.bold: true
                text: page.category === "feat" ? (language.checked ? "Benefit" : qsTr("Beneficio"))
                                             : (language.checked ? "Description" : qsTr("Descrizione"))
            }
            Label {
                objectName: page.prefix + "Description"
                Layout.fillWidth: true
                font.pixelSize: 17
                lineHeight: 1.18
                wrapMode: Text.Wrap
                textFormat: page.article.descriptionFormat === "markdown" ? Text.MarkdownText : Text.PlainText
                text: page.result.error || (language.checked ? page.article.sourceDescription : page.article.description) || ""
            }
        }
    }
}
