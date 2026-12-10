pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Page {
    id: page
    required property var editor
    required property string raceId
    readonly property var result: editor.openDefinition("race", raceId)
    readonly property var race: result.document ? JSON.parse(result.document) : ({})
    readonly property var sections: makeSections()
    padding: width < 500 ? 16 : 28

    readonly property bool original: languageSwitch.checked

    component ExpandableText: ColumnLayout {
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

    function article(entry) {
        return {name: (original && entry.sourceName) || entry.name,
                description: (original && entry.sourceDescription) || entry.description}
    }

    function makeSections() {
        const ordinary = []
        const alternatives = []
        const favored = []
        const traits = [...(race.qualities ?? []), ...(race.standardFeatures ?? [])]
        const byId = new Map(traits.map(trait => [trait.id, article(trait).name]))
        const classNames = new Map((editor.entries("class").entries ?? []).map(entry => [entry.id, entry.name]))
        const documented = race.favoredClassDescriptions ?? []
        const documentedClasses = new Set(documented.map(entry => entry.name))
        const bonuses = new Map()
        for (const trait of traits) {
            const effects = trait.effects ?? []
            if (!effects.length || effects.some(effect => effect.type !== "favoredClassBonus") || trait.choices?.length)
                ordinary.push(article(trait))
            for (const effect of effects.filter(effect => effect.type === "favoredClassBonus")) {
                for (const id of effect.classes ?? []) {
                    const name = classNames.get(id) ?? id
                    if (documentedClasses.has(name)) continue
                    if (!bonuses.has(name)) bonuses.set(name, [])
                    bonuses.get(name).push(effect.description || effect.name)
                }
            }
        }
        for (const trait of race.alternateFeatures ?? []) {
            const names = (trait.replaces ?? []).map(id => byId.get(id) ?? id)
            const replaced = (original && trait.sourceReplacementText) || trait.replacementText || names.join(", ")
            const row = article(trait)
            row.note = replaced ? qsTr("Sostituisce: %1").arg(replaced) : ""
            alternatives.push(row)
        }
        for (const name of Array.from(bonuses.keys()).sort((a, b) => a.localeCompare(b)))
            favored.push({name, description: bonuses.get(name).join("\n\n")})
        for (const entry of documented)
            favored.push(article(entry))
        favored.sort((a, b) => a.name.localeCompare(b.name))
        return [{title: qsTr("Tratti razziali"), rows: ordinary},
                {title: qsTr("Tratti razziali alternativi"), rows: alternatives},
                {title: qsTr("Opzioni di classe preferita"), rows: favored}].filter(section => section.rows.length)
    }

    ScrollView {
        id: scroll
        anchors.fill: parent
        contentWidth: availableWidth
        clip: true
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

        ColumnLayout {
            width: Math.min(scroll.availableWidth - 12, 740)
            x: (scroll.availableWidth - width) / 2
            spacing: 12
            Label {
                objectName: "wikiRaceTitle"
                Layout.fillWidth: true
                text: page.race.name || page.raceId
                font.pixelSize: page.width < 500 ? 34 : 42
                font.weight: Font.Bold
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
            }
            CheckBox {
                id: languageSwitch
                objectName: "wikiRaceOriginal"
                visible: !!page.race.sourceDescription
                text: qsTr("Mostra il testo originale inglese dove disponibile")
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Le traduzioni italiane importate automaticamente sono in revisione.")
            }
            ExpandableText {
                objectName: "wikiRaceIntroduction"
                Layout.fillWidth: true
                visible: body.length > 0
                body: page.result.error || page.article(page.race).description || ""
            }
            Repeater {
                model: page.sections
                delegate: ColumnLayout {
                    id: section
                    required property var modelData
                    Layout.fillWidth: true
                    Layout.topMargin: 12
                    spacing: 12
                    Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: "#d3dce4" }
                    Label {
                        Layout.fillWidth: true
                        text: section.modelData.title
                        font.pixelSize: 22
                        font.weight: Font.DemiBold
                        color: "#315b83"
                        wrapMode: Text.Wrap
                    }
                    Repeater {
                        model: section.modelData.rows
                        delegate: ColumnLayout {
                            id: entry
                            required property var modelData
                            Layout.fillWidth: true
                            spacing: 3
                            Label {
                                Layout.fillWidth: true
                                text: entry.modelData.name
                                textFormat: Text.PlainText
                                font.pixelSize: 17
                                font.weight: Font.Bold
                                wrapMode: Text.Wrap
                            }
                            Label {
                                Layout.fillWidth: true
                                visible: text.length > 0
                                text: entry.modelData.note ?? ""
                                textFormat: Text.PlainText
                                color: "#42566a"
                                font.italic: true
                                wrapMode: Text.Wrap
                            }
                            Label {
                                Layout.fillWidth: true
                                font.pixelSize: 16
                                lineHeight: 1.12
                                text: entry.modelData.description ?? ""
                                textFormat: Text.PlainText
                                wrapMode: Text.Wrap
                            }
                        }
                    }
                }
            }
        }
    }
}
