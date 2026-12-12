pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Golarion.Sheet

Page {
    id: page
    required property var editor
    signal archetypeRequested(string archetypeId)
    signal relatedClassRequested(string relatedId)
    property bool initiallyEnglish: false
    required property string classId
    readonly property var result: editor.openDefinition("class", classId)
    readonly property var definition: result.document ? JSON.parse(result.document) : ({})
    readonly property var article: definition.wikiArticle ?? ({})
    readonly property bool english: language.checked
    padding: width < 500 ? 16 : 28

    function nameOf(entry) { return (english && entry?.sourceName) || entry?.name || "" }
    function bodyOf(entry) { return (english && entry?.sourceDescription) || entry?.description || "" }
    signal optionSetRequested(string setId)
    readonly property var featureGroups: {
        const groups = new Map()
        const features = [...(article.features ?? [])]
        const linkedSets = new Set()
        for (const feature of features)
            for (const link of feature.optionLinks ?? []) linkedSets.add(link.optionSet)
        for (const binding of definition.bindings ?? []) {
            const choice = binding.choice
            if (!choice?.optionSet || linkedSets.has(choice.optionSet)) continue
            const owner = definition.features?.find(feature => feature.id === binding.featureId)
            const acquisitions = (owner?.progression ?? []).filter(step => binding.acquisitionIds?.includes(step.id))
            if (!acquisitions.length) continue
            const prompt = choice.prompt || choice.optionSet
            features.push({id: binding.id, name: owner.name, level: Math.min(...acquisitions.map(step => step.level)),
                description: prompt, optionLinks: [{text: prompt.replace(/^Scegli[: ]+(?:(?:un|una|il|la|le|due) )?/i, "") || prompt, optionSet: choice.optionSet}]})
        }
        for (const feature of features) {
            if (!groups.has(feature.level)) groups.set(feature.level, [])
            groups.get(feature.level).push(feature)
        }
        return Array.from(groups, ([level, features]) => ({level, features})).sort((a, b) => a.level - b.level)
    }
    function jumpToFeature(featureId) {
        for (let i = 0; i < groups.count; ++i) {
            const entries = groups.itemAt(i).entries
            for (let j = 0; j < entries.count; ++j) {
                const entry = entries.itemAt(j)
                if (entry.modelData.id !== featureId) continue
                const viewport = scroll.contentItem
                const y = entry.mapToItem(viewport.contentItem, 0, 0).y
                entry.forceActiveFocus(Qt.OtherFocusReason)
                viewport.contentY = Math.max(viewport.originY, Math.min(y - 8,
                    viewport.originY + viewport.contentHeight - viewport.height))
                return
            }
        }
    }

    function attackBonuses(bab) {
        const values = ["+" + bab]
        for (let bonus = bab - 5; bonus > 0; bonus -= 5) values.push("+" + bonus)
        return values.join("/")
    }

    component Body: Label {
        Layout.fillWidth: true
        textFormat: Text.PlainText
        wrapMode: Text.Wrap
        font.pixelSize: 16
    }
    component Heading: Body {
        Layout.topMargin: 12
        font.pixelSize: 22
        font.weight: Font.DemiBold
        color: "#315b83"
    }
    component Entry: ColumnLayout {
        required property string title
        required property string body
        Layout.fillWidth: true
        spacing: 3
        Body { text: parent.title; font.bold: true }
        Body { text: parent.body }
    }
    ScrollView {
        id: scroll
        anchors.fill: parent
        contentWidth: availableWidth
        clip: true
        GridLayout {
            id: layout
            readonly property bool wide: scroll.availableWidth >= 820
            width: Math.min(scroll.availableWidth - 12, wide ? 1020 : 740)
            x: (scroll.availableWidth - width) / 2
            columns: wide ? 2 : 1
            columnSpacing: 32
            rowSpacing: 16
            ColumnLayout {
                Layout.row: 0
                Layout.column: 0
                Layout.fillWidth: true
                spacing: 12
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10
                    Label {
                        objectName: "wikiClassTitle"
                        Layout.minimumWidth: 0
                        text: page.nameOf(page.article) || page.definition.name || page.classId
                        textFormat: Text.PlainText
                        wrapMode: Text.Wrap
                        font.pixelSize: page.width < 500 ? 34 : 42
                        font.bold: true
                    }
                    Image {
                        id: die
                        readonly property int sides: Number(page.definition.hitDie ?? 0)
                        visible: sides > 0
                        objectName: "wikiClassDie"
                        Layout.preferredWidth: 63
                        Layout.preferredHeight: 66
                        source: visible ? "qrc:/qt/qml/Golarion/Sheet/die-d" + sides + ".svg" : ""
                        sourceSize: Qt.size(126, 132)
                        Accessible.role: Accessible.Graphic
                        Accessible.name: qsTr("Dado Vita d%1").arg(sides)
                        ToolTip.visible: dieHover.hovered
                        ToolTip.text: Accessible.name
                        HoverHandler { id: dieHover }
                        DieLabel {
                            anchors.centerIn: parent
                            anchors.horizontalCenterOffset: die.sides === 6 ? -15 : 0
                            anchors.verticalCenterOffset: die.sides === 6 ? 7 : 1
                            text: "d" + die.sides
                            font.pixelSize: 17
                        }
                    }
                    Item { Layout.fillWidth: true }
                }
                CheckBox {
                    id: language
                    checked: page.initiallyEnglish
                    objectName: "wikiClassEnglish"
                    visible: !!page.article.sourceDescription
                    text: qsTr("Mostra il testo in inglese")
                }
                WikiExpandableText {
                    Layout.fillWidth: true
                    objectName: "wikiClassIntroduction"
                    body: page.result.error || page.bodyOf(page.article)
                }
                Entry {
                    visible: !!page.article.role
                    title: page.nameOf(page.article.role)
                    body: page.bodyOf(page.article.role)
                }
            }
            Rectangle {
                objectName: "wikiClassSummary"
                Layout.row: layout.wide ? 0 : 1
                Layout.column: layout.wide ? 1 : 0
                Layout.rowSpan: layout.wide ? 2 : 1
                Layout.alignment: Qt.AlignTop
                Layout.fillWidth: !layout.wide
                Layout.preferredWidth: layout.wide ? 238 : 0
                implicitHeight: facts.implicitHeight + 32
                color: "#eff4f7"
                radius: 5
                ColumnLayout {
                    id: facts
                    x: 16
                    y: 16
                    width: parent.width - 32
                    spacing: 14
                    Entry {
                        visible: !!page.definition.hitDie
                        title: qsTr("Dado Vita")
                        body: "d" + (page.definition.hitDie ?? "")
                    }
                    Entry {
                        visible: page.definition.skillRanksPerLevel !== undefined
                        title: qsTr("Gradi per livello")
                        body: qsTr("%1 + mod. Int").arg(page.definition.skillRanksPerLevel ?? "")
                    }
                    Repeater {
                        model: page.article.facts ?? []
                        delegate: Entry {
                            required property var modelData
                            title: page.nameOf(modelData)
                            body: page.bodyOf(modelData)
                        }
                    }
                    ColumnLayout {
                        id: archetypes
                        readonly property var articles: page.article.archetypes ?? []
                        readonly property var matches: {
                            const query = filter.text.trim().toLocaleLowerCase()
                            return articles.filter(a => [a.name, a.sourceName].some(name => name.toLocaleLowerCase().includes(query)))
                                .sort((a, b) => page.nameOf(a).localeCompare(page.nameOf(b)))
                        }
                        readonly property var compatibility: page.article.archetypeCompatibility
                        visible: articles.length > 0 || !!compatibility
                        Layout.fillWidth: true
                        spacing: 5
                        Body { text: qsTr("Archetipi"); font.bold: true }
                        Body {
                            visible: !!archetypes.compatibility
                            text: page.bodyOf(archetypes.compatibility)
                        }
                        WikiOptionLink {
                            visible: !!archetypes.compatibility
                            text: page.nameOf(archetypes.compatibility)
                            onClicked: page.relatedClassRequested(archetypes.compatibility.classId)
                        }
                        TextField {
                            id: filter
                            Layout.fillWidth: true
                            visible: archetypes.articles.length > 10
                            objectName: "wikiClassArchetypeSearch"
                            placeholderText: qsTr("Cerca un archetipo…")
                            Accessible.name: placeholderText
                            onTextChanged: archetypeLinks.positionViewAtBeginning()
                        }
                        ListView {
                            id: archetypeLinks
                            objectName: "wikiClassArchetypes"
                            Layout.fillWidth: true
                            Layout.preferredHeight: Math.min(contentHeight, 248)
                            clip: true
                            model: archetypes.matches
                            ScrollBar.vertical: ScrollBar {}
                            delegate: WikiOptionLink {
                                required property var modelData
                                width: ListView.view.width - 12
                                height: Math.max(32, implicitHeight)
                                objectName: "wikiClassArchetype_" + modelData.id
                                text: page.nameOf(modelData)
                                onClicked: page.archetypeRequested(modelData.id)
                            }
                        }
                        Body {
                            visible: archetypes.articles.length > 0 && !archetypes.matches.length
                            text: qsTr("Nessun archetipo trovato.")
                        }
                    }
                }
            }
            ColumnLayout {
                Layout.row: layout.wide ? 1 : 2
                Layout.column: 0
                Layout.fillWidth: true
                spacing: 12
                Button {
                    id: progression
                    objectName: "wikiClassProgression"
                    visible: !!page.definition.progression?.length
                    checkable: true
                    text: checked ? qsTr("Nascondi progressione per livello") : qsTr("Mostra progressione per livello")
                }
                ColumnLayout {
                    visible: progression.checked
                    Layout.fillWidth: true
                    spacing: 0
                    Repeater {
                        model: progression.checked ? [null, ...(page.definition.progression ?? [])] : []
                        delegate: Rectangle {
                            id: row
                            required property var modelData
                            required property int index
                            objectName: "wikiProgressionRow" + index
                            readonly property bool heading: index === 0
                            readonly property bool narrow: width < 510
                            Layout.fillWidth: true
                            implicitHeight: cells.implicitHeight + 12
                            color: heading ? "#dce7f1" : index % 2 ? "#f2f5f8" : "#ffffff"
                            GridLayout {
                                id: cells
                                x: 6
                                y: 6
                                width: parent.width - 12
                                columns: row.narrow ? 5 : 6
                                columnSpacing: 4
                                Repeater {
                                    model: row.heading ? ["Liv.", "BAB", "Temp.", "Rifl.", "Vol."]
                                        : [row.modelData.level + "°", page.attackBonuses(row.modelData.baseAttackBonus),
                                           "+" + row.modelData.baseSavingThrows.fortitude, "+" + row.modelData.baseSavingThrows.reflex,
                                           "+" + row.modelData.baseSavingThrows.will]
                                    delegate: Label {
                                        required property var modelData
                                        required property int index
                                        Layout.preferredWidth: index === 1 ? 103 : 37
                                        text: modelData
                                        font.bold: row.heading
                                    }
                                }
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    Layout.columnSpan: row.narrow ? 5 : 1
                                    spacing: 2
                                    readonly property var specials: row.heading ? null : page.article.specialByLevel?.[row.modelData.level]
                                    Label {
                                        Layout.fillWidth: true
                                        visible: row.heading || (!!parent.specials && !Array.isArray(parent.specials))
                                        text: row.heading ? qsTr("Privilegi") : page.nameOf(parent.specials)
                                        font.bold: row.heading
                                        wrapMode: Text.Wrap
                                    }
                                    Repeater {
                                        model: Array.isArray(parent.specials) ? parent.specials : []
                                        delegate: AbstractButton {
                                            id: featureLink
                                            required property var modelData
                                            objectName: "wikiFeatureLink_" + row.index + "_" + modelData.featureId
                                            Layout.fillWidth: true
                                            text: page.nameOf(modelData)
                                            Accessible.role: Accessible.Link
                                            contentItem: Label {
                                                text: featureLink.text
                                                textFormat: Text.PlainText
                                                wrapMode: Text.Wrap
                                                font.underline: true
                                                color: featureLink.hovered || featureLink.visualFocus ? "#173c63" : "#315b83"
                                            }
                                            HoverHandler { cursorShape: Qt.PointingHandCursor }
                                            onClicked: page.jumpToFeature(modelData.featureId)
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
                Button {
                    id: magic
                    objectName: "wikiMagicProgression"
                    visible: !!page.article.spellTables?.length
                    checkable: true
                    text: checked ? qsTr("Nascondi progressione magica") : qsTr("Mostra progressione magica")
                }
                ColumnLayout {
                    visible: magic.checked
                    Layout.fillWidth: true
                    spacing: 6
                    readonly property var table: page.article.spellTables?.[magicTabs.currentIndex]
                    TabBar {
                        id: magicTabs
                        objectName: "wikiMagicTabs"
                        Layout.fillWidth: true
                        Repeater {
                            model: page.article.spellTables ?? []
                            delegate: TabButton {
                                required property var modelData
                                text: page.nameOf(modelData)
                            }
                        }
                    }
                    Body { text: qsTr("Livello di classe / livello dell’incantesimo"); font.pixelSize: 13 }
                    Repeater {
                        id: magicRows
                        readonly property var table: parent.table
                        model: magic.checked && table ? [null, ...table.rows] : []
                        delegate: Rectangle {
                            id: magicRow
                            required property int index
                            required property var modelData
                            Layout.fillWidth: true
                            implicitHeight: values.implicitHeight + 8
                            color: index === 0 ? "#dce7f1" : index % 2 ? "#f2f5f8" : "#ffffff"
                            RowLayout {
                                id: values
                                x: 4
                                y: 4
                                width: parent.width - 8
                                spacing: 0
                                Repeater {
                                    model: magicRow.index === 0
                                        ? [qsTr("Liv."), ...magicRows.table.rows[0].map((v, i) => String(i + magicRows.table.firstSpellLevel))]
                                        : [magicRow.index + "°", ...magicRow.modelData.map(value => value ?? "—")]
                                    delegate: Label {
                                        required property int index
                                        required property var modelData
                                        objectName: "wikiMagicCell_" + magicRow.index + "_" + index
                                        Layout.fillWidth: true
                                        Layout.preferredWidth: 1
                                        horizontalAlignment: Text.AlignHCenter
                                        text: modelData
                                        font.bold: index === 0 || magicRow.index === 0
                                    }
                                }
                            }
                        }
                    }
                }
                Heading { visible: !!page.article.features?.length; text: qsTr("Privilegi di classe") }
                Repeater {
                    id: groups
                    model: page.featureGroups
                    delegate: ColumnLayout {
                        id: levelGroup
                        readonly property alias entries: featureEntries
                        required property var modelData
                        Layout.fillWidth: true
                        spacing: 10
                        Label {
                            objectName: "wikiClassLevel" + levelGroup.modelData.level
                            Layout.fillWidth: true
                            Layout.topMargin: 6
                            text: qsTr("%1° livello").arg(levelGroup.modelData.level)
                            leftPadding: 12
                            topPadding: 5
                            bottomPadding: 5
                            color: "white"
                            font.bold: true
                            background: Rectangle { color: "#315b83"; radius: 3 }
                        }
                        Repeater {
                            id: featureEntries
                            model: levelGroup.modelData.features
                            delegate: ColumnLayout {
                                id: feature
                                Layout.fillWidth: true
                                spacing: 3
                                required property var modelData
                                objectName: "wikiFeature_" + modelData.id
                                Body { text: page.nameOf(feature.modelData); font.bold: true }
                                WikiOptionText {
                                    objectName: "wikiFeatureBody_" + feature.modelData.id
                                    Layout.fillWidth: true
                                    font.pixelSize: 16
                                    english: page.english && !!feature.modelData.sourceDescription
                                    body: page.bodyOf(feature.modelData)
                                    links: feature.modelData.optionLinks ?? []
                                    onOptionSetRequested: setId => page.optionSetRequested(setId)
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
