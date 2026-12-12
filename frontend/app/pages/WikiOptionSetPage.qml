pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Page {
    id: page
    required property var editor
    required property string setId
    signal optionSetRequested(string nextId)
    readonly property var result: editor.openDefinition("optionSet", setId)
    readonly property var group: result.document ? JSON.parse(result.document) : ({})
    readonly property bool hexes: /(?:^|\.)(?:major|grand|wandering)?hexes$/i.test(setId)
    property var expanded: ({})
    padding: width < 500 ? 16 : 28

    // The catalog stores higher-level choices as complete lists, sometimes with new IDs for inherited options.
    readonly property var families: [
        [["witch.hexes", qsTr("Fatture base")], ["witch.majorHexes", qsTr("Fatture maggiori")], ["witch.grandHexes", qsTr("Fatture superiori")]],
        [["rogue.talents", qsTr("Doti base")], ["rogue.advancedTalents", qsTr("Doti avanzate")]],
        [["unchainedRogue.talents", qsTr("Doti base")], ["unchainedRogue.advancedTalents", qsTr("Doti avanzate")]],
        [["slayer.talents", qsTr("Doti base")], ["slayer.advancedTalents", qsTr("Doti avanzate")]],
        [["ninja.tricks", qsTr("Trucchi ninja")], ["ninja.masterTricks", qsTr("Trucchi magistrali")]],
        [["mesmerist.tricks", qsTr("Trucchi base")], ["mesmerist.advancedTricks", qsTr("Trucchi da maestro")]],
        [["arcanist.exploits", qsTr("Exploit base")], ["arcanist.greaterExploits", qsTr("Exploit superiori")]],
        [["psychic.amplifications", qsTr("Amplificazioni base")], ["psychic.advancedAmplifications", qsTr("Amplificazioni maggiori")]]
    ]
    readonly property var sections: {
        const family = families.find(levels => levels.some(level => level[0] === setId)) ?? []
        const tier = family.findIndex(level => level[0] === setId)
        const buckets = Array.from({length: Math.max(1, tier + 1)}, () => [])
        const ids = new Map()
        const names = new Map()
        for (let i = 0; i < tier; ++i) {
            const previous = editor.openDefinition("optionSet", family[i][0])
            if (!previous.document) continue
            for (const option of JSON.parse(previous.document).options ?? []) {
                if (!ids.has(option.id)) ids.set(option.id, i)
                if (!names.has(option.name)) names.set(option.name, i)
            }
        }
        for (const option of group.options ?? []) {
            const index = ids.get(option.id) ?? names.get(option.name) ?? buckets.length - 1
            const match = /\s+\((Str|Sop|Mag)(?:,\s*(Str|Sop|Mag))*\)/i.exec(option.name)
            buckets[index].push({option, name: match ? option.name.replace(match[0], "").replace(/:\s*—/, " —") : option.name,
                                  type: match ? match[0].trim().slice(1, -1).toLowerCase().replace(/\b\w/g, c => c.toUpperCase()) : ""})
        }
        return buckets.map((rows, i) => ({title: tier > 0 ? family[i][1] : "",
            rows: rows.sort((a, b) => a.name.localeCompare(b.name))})).reverse()
    }
    readonly property var matches: {
        const query = search.text.trim().toLocaleLowerCase()
        const rows = []
        for (const section of sections) {
            let first = true
            for (const row of section.rows) {
                if (!row.option.name.toLocaleLowerCase().includes(query)) continue
                rows.push({row, heading: first ? section.title : ""})
                first = false
            }
        }
        return rows
    }

    ColumnLayout {
        anchors.horizontalCenter: parent.horizontalCenter
        width: Math.min(parent.width, 760)
        height: parent.height
        spacing: 10
        Label {
            objectName: "wikiOptionSetTitle"
            Layout.fillWidth: true
            text: page.group.name || page.setId
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            font.pixelSize: 30
            font.bold: true
        }
        Label {
            Layout.fillWidth: true
            visible: text.length > 0
            text: page.result.error || (page.group.description?.startsWith("Opzioni elencate da Golarion:") ? "" : page.group.description) || ""
            wrapMode: Text.Wrap
            textFormat: Text.PlainText
        }
        CheckBox {
            id: language
            objectName: "wikiOptionEnglish"
            text: qsTr("Mostra il testo in inglese")
            visible: (page.group.options ?? []).some(option => !!option.sourceDescription)
        }
        TextField {
            id: search
            objectName: "wikiOptionSearch"
            Layout.fillWidth: true
            visible: !!page.group.options?.length
            placeholderText: page.hexes ? qsTr("Cerca una fattura…") : qsTr("Cerca un’opzione…")
            Accessible.name: placeholderText
            onTextChanged: options.positionViewAtBeginning()
        }
        Label {
            visible: search.text.length > 0 && !options.count
            text: qsTr("Nessuna opzione corrisponde alla ricerca.")
        }
        ListView {
            id: options
            objectName: "wikiOptionSetList"
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: page.matches
            ScrollBar.vertical: ScrollBar {}
            delegate: ColumnLayout {
                id: entry
                required property var modelData
                readonly property var row: modelData.row
                readonly property var option: row.option
                width: options.width - 14
                spacing: 0
                Label {
                    visible: !!entry.modelData.heading
                    Layout.fillWidth: true
                    topPadding: 12
                    bottomPadding: 6
                    font.pixelSize: 18
                    font.bold: true
                    color: "#315b83"
                    text: entry.modelData.heading
                }
                ItemDelegate {
                    id: toggle
                    objectName: "wikiOptionToggle_" + entry.option.id
                    Layout.fillWidth: true
                    checkable: true
                    checked: !!page.expanded[entry.option.id]
                    Accessible.name: entry.option.name
                    onClicked: {
                        const next = Object.assign({}, page.expanded)
                        next[entry.option.id] = checked
                        page.expanded = next
                    }
                    contentItem: RowLayout {
                        id: header
                        spacing: 6
                        Label {
                            objectName: "wikiOptionName_" + entry.option.id
                            Layout.maximumWidth: Math.max(0, header.width - arrow.implicitWidth
                                - (kind.visible ? kind.implicitWidth + header.spacing : 0) - 2 * header.spacing)
                            text: entry.row.name
                            textFormat: Text.PlainText
                            wrapMode: Text.Wrap
                            font.bold: true
                        }
                        Label {
                            id: kind
                            objectName: "wikiOptionType_" + entry.option.id
                            visible: !!entry.row.type
                            text: entry.row.type
                            font.pixelSize: 12
                            color: "#526479"
                        }
                        Item { Layout.fillWidth: true }
                        Label { id: arrow; text: toggle.checked ? "▾" : "▸"; color: "#315b83" }
                    }
                }
                ColumnLayout {
                    visible: toggle.checked
                    Layout.fillWidth: true
                    Layout.leftMargin: 12
                    Layout.rightMargin: 12
                    Layout.bottomMargin: toggle.checked ? 10 : 0
                    Label {
                        Layout.fillWidth: true
                        objectName: "wikiOptionBody_" + entry.option.id
                        text: {
                            if (language.checked && entry.option.sourceDescription) return entry.option.sourceDescription
                            const description = entry.option.description || ""
                            if (description.includes("Ehi, appena hai tempo vedi di correggermi se necessario!"))
                                return qsTr("Descrizione del dataset da verificare.")
                            const prefix = entry.option.name + "."
                            return description.startsWith(prefix) ? description.slice(prefix.length).trimStart() : description
                        }
                        textFormat: Text.PlainText
                        wrapMode: Text.Wrap
                    }
                    Repeater {
                        model: {
                            const links = []
                            for (const step of entry.option.progression ?? [])
                                for (const choice of step.choices ?? [])
                                    if (choice.optionSet) links.push({level: step.level, prompt: choice.prompt, optionSet: choice.optionSet})
                            return links
                        }
                        delegate: WikiOptionLink {
                            required property var modelData
                            text: qsTr("%1° livello · %2").arg(modelData.level).arg(modelData.prompt || modelData.optionSet)
                            onClicked: page.optionSetRequested(modelData.optionSet)
                        }
                    }
                }
                Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: "#dde3e9" }
            }
        }
    }
}
