pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "CatalogSchema.js" as Schema

ColumnLayout {
    id: root
    required property var document
    required property var category
    required property var classFeatures
    required property var fieldOptions
    required property bool existing
    property bool dirty: false
    property var frames: []
    property var rows: []
    readonly property var frame: frames[frames.length - 1] ?? ({kind: category.kind, value: document, label: category.name})
    readonly property bool isList: frame.kind.startsWith("list.")
    readonly property bool isMap: frame.kind.startsWith("map.")
    readonly property string itemKind: frame.kind.substring(frame.kind.indexOf(".") + 1)
    spacing: 10

    function init() {
        frames = [{kind: category.kind, value: document, label: category.name}]
        refresh()
    }
    Component.onCompleted: init()
    readonly property string mapKeyKind: isMap && ["spell", "domainLevels"].includes(frames[frames.length - 2]?.kind)
        ? Schema.mapKeys[frame.key] ?? "" : ""
    function refresh() {
        const node = frame.value
        if (isList || isMap) {
            const labels = new Map((mapKeyKind ? options(mapKeyKind) : []).map(entry => [entry.id, entry.label]))
            rows = Object.keys(node).map((key, index) => ({
                key: isList ? index : key, kind: itemKind,
                label: isMap ? labels.get(key) ?? key : String(index + 1)
            }))
        } else {
            rows = Schema.fields(frame.kind, node)
        }
    }
    function options(kind) {
        if (kind === "ownerClass") return (fieldOptions.classId ?? []).filter(entry => entry.id !== "adept")
        if (["classId", "spellId", "skill", "featId", "itemId", "optionSetId"].includes(kind)) return fieldOptions[kind] ?? []
        if (kind === "baselineId")
            return (document.qualities ?? []).concat(document.standardFeatures ?? []).map(entry => ({id:entry.id, label:entry.name || entry.id}))
        if (kind === "featureId" || kind === "acquisitionId") {
            const features = category.kind === "class" ? document.features ?? [] : classFeatures(document.classType)
            if (kind === "featureId") return features.map(entry => ({id:entry.id, label:entry.name || entry.id}))
            const binding = frames.find(entry => entry.kind === "binding")?.value
            const entries = []
            function stages(list) {
                for (const stage of list ?? []) {
                    entries.push({id:stage.id, label:qsTr("Livello %1 · %2").arg(stage.level).arg(stage.id)})
                    for (const choice of stage.choices ?? [])
                        for (const option of choice.options ?? []) stages(option.progression)
                }
            }
            for (const feature of features)
                if (!binding?.featureId || binding.featureId === feature.id) stages(feature.progression)
            return entries
        }
        if (kind === "spellClass") {
            const names = new Map((fieldOptions.classId ?? []).map(entry =>
                [entry.id.replace(/([a-z])([A-Z])/g, "$1_$2").toUpperCase(), entry.label]))
            return Schema.enumValues.spellClass.split(" ").map(id => ({id, label:names.get(id) ?? id}))
        }
        if (["resource", "contributionResource", "target"].includes(kind)) {
            const choices = (fieldOptions[kind] ?? []).map(id => ({
                id, label: fieldOptions.featureParameterLabels?.[id] ?? Schema.resourceLabels[id] ?? Schema.valueLabels[id] ?? fieldOptions.skill?.find(entry => entry.id === id)?.label ?? id
            }))
            if (kind === "target") {
                if (frames.some(frame => ["classChoice", "sharedChoice"].includes(frame.kind) && frame.value.trackOptionLevel))
                    choices.unshift({id:"param.effectiveLevel", label:qsTr("Livello effettivo dell’opzione")})
                const feature = frames.find(frame => frame.kind === "classFeature")
                if (feature) choices.unshift({id:"classLevel", label:qsTr("Livello della classe")})
                for (const parameter of feature?.value.parameters ?? []) {
                    if (frame.kind === "featureParameter" && frame.value.id === parameter.id) continue
                    if (parameter.id) choices.unshift({id:"param." + parameter.id, label:parameter.name || parameter.id})
                }
            }
            return choices
        }
        return (Schema.enumValues[kind] ?? "").split(" ").filter(Boolean).map(id => ({
            id, label: Schema.valueLabels[id] ?? Schema.valueLabels[id.toLowerCase()] ?? id
        }))
    }
    function attachFrame() {
        for (let i = 1; i < frames.length; ++i) {
            const parent = frames[i - 1].value
            const child = frames[i]
            if (parent[child.key] !== child.value)
                Object.defineProperty(parent, child.key, {value:child.value, enumerable:true, configurable:true, writable:true})
        }
    }
    function setValue(key, value) {
        const node = frame.value
        if (Schema.own(node, key) && node[key] === value) return
        attachFrame()
        Object.defineProperty(node, key, {value, enumerable:true, configurable:true, writable:true})
        dirty = true
        if (Schema.isEffect(frame.kind) && node.type === "modifier" && key === "modifierType") {
            if (value === "penalty") delete node.bonusType
            else if (!node.bonusType) node.bonusType = "generic"
            refresh()
        } else if (frame.kind === "sharedChoice" && key === "optionSet" && fieldOptions.optionSetId?.length) refresh()
    }
    function chooseMapKey(key) {
        setValue(key, Schema.blank(itemKind, 1))
        refresh()
    }
    function remove(key) {
        if (isList) frame.value.splice(key, 1)
        else delete frame.value[key]
        dirty = true
        refresh()
    }
    function move(from, to) {
        const list = frame.value
        list.splice(to, 0, list.splice(from, 1)[0])
        dirty = true
        refresh()
    }
    function goUp() {
        if (frames.length < 2) return false
        frames = frames.slice(0, -1)
        refresh()
        scroll.contentItem.contentY = 0
        return true
    }
    function openGroup(row) {
        const item = frame.value[row.key] ?? Schema.blank(row.kind, 1)
        const label = Schema.isEffect(row.kind) ? Schema.effects[item.type][0] : row.label
        frames = frames.concat([{kind: row.kind, key: row.key, label, value: item}])
        refresh()
        scroll.contentItem.contentY = 0
    }
    function append(value) {
        const key = frame.value.length
        attachFrame()
        frame.value.push(value)
        dirty = true
        refresh()
        if (Schema.isGroup(itemKind)) openGroup(rows[key])
    }
    function addEntry() {
        if (mapKeyKind) {
            const remaining = options(mapKeyKind).filter(entry => !Schema.own(frame.value, entry.id))
            picker.selectFrom(qsTr("Scegli una voce"), remaining, chooseMapKey)
        } else if (isMap) {
            newKey.clear()
            keyDialog.open()
            newKey.forceActiveFocus()
        } else if (Schema.isEffect(itemKind)) {
            const entries = Object.keys(Schema.effects)
                .filter(type => itemKind !== "benefit" || !["favoredClassBonus", "favoredClassGrant"].includes(type))
                .map(id => ({id, label: Schema.effects[id][0]}))
            picker.selectFrom(qsTr("Tipo di effetto"), entries, type => append(newItem(type)))
        } else if (Schema.enumValues[itemKind] || ["featId", "spellId", "classId", "skill", "itemId", "baselineId", "featureId", "acquisitionId"].includes(itemKind)) {
            picker.selectFrom(qsTr("Scegli una voce"), options(itemKind), id => append(id))
        } else append(newItem(""))
    }
    function newItem(type) {
        let n = frame.value.length + 1
        let value = Schema.blank(itemKind, n, type)
        while (value?.id && frame.value.some(entry => entry.id === value.id))
            value = Schema.blank(itemKind, ++n, type)
        if (itemKind === "binding") value.classType = document.type
        return value
    }
    function groupText(row) {
        const value = frame.value[row.key]
        if (row.kind.startsWith("list.") || row.kind.startsWith("map."))
            return row.label + "  (" + Object.keys(value ?? {}).length + ")"
        return (isList || isMap ? "" : row.label + "  ·  ") + (Schema.summary(value) || qsTr("Configura"))
    }
    function setText(key, value) {
        if (!isList && !isMap && value === "") {
            if (Schema.own(frame.value, key)) {
                delete frame.value[key]
                dirty = true
            }
        } else setValue(key, value)
    }

    RowLayout {
        Layout.fillWidth: true
        visible: root.frames.length > 1
        Button { text: "‹"; Accessible.name: qsTr("Torna al livello superiore"); onClicked: root.goUp() }
        Label {
            Layout.fillWidth: true
            text: root.frames.map(f => f.label).join("  ›  ")
            wrapMode: Text.Wrap
            font.weight: Font.DemiBold
            color: "#315b83"
        }
    }
    ScrollView {
        id: scroll
        Layout.fillWidth: true
        Layout.fillHeight: true
        contentWidth: availableWidth
        clip: true
        ColumnLayout {
            width: scroll.availableWidth
            spacing: 10
            Repeater {
                model: root.rows
                delegate: ColumnLayout {
                    id: field
                    required property var modelData
                    readonly property var key: modelData.key
                    readonly property string kind: modelData.kind
                    readonly property var initial: root.frame.value[key]
                    readonly property bool group: Schema.isGroup(kind)
                    readonly property bool enumerated: !!Schema.enumValues[kind] || (["skill", "classId", "ownerClass", "optionSetId"].includes(kind) && root.options(kind).length > 0)
                    Layout.fillWidth: true
                    spacing: 2
                    Label {
                        visible: !field.group && !root.isList
                        text: field.modelData.label
                        font.weight: Font.DemiBold
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        Loader {
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
                            sourceComponent: field.group ? groupButton : field.enumerated ? enumField
                                : field.kind === "boolean" ? boolField : field.kind === "multiline" ? longField : shortField
                        }
                        ToolButton {
                            visible: root.isList
                            enabled: Number(field.key) > 0
                            text: "↑"
                            Accessible.name: qsTr("Sposta su")
                            onClicked: root.move(field.key, field.key - 1)
                        }
                        ToolButton {
                            visible: root.isList
                            enabled: Number(field.key) + 1 < root.rows.length
                            text: "↓"
                            Accessible.name: qsTr("Sposta giù")
                            onClicked: root.move(field.key, field.key + 1)
                        }
                        ToolButton {
                            visible: root.isList || root.isMap || (field.group && field.initial !== undefined)
                            text: "×"
                            Accessible.name: qsTr("Rimuovi %1").arg(field.modelData.label)
                            onClicked: root.remove(field.key)
                        }
                    }
                    Component {
                        id: groupButton
                        Button {
                            objectName: "catalogGroup_" + field.key
                            text: root.groupText(field.modelData)
                            onClicked: root.openGroup(field.modelData)
                        }
                    }
                    Component {
                        id: enumField
                        ComboBox {
                            readonly property var entries: [{id:"", label:qsTr("Non impostato")}].concat(root.options(field.kind))
                            objectName: "catalogField_" + field.key
                            model: entries
                            enabled: !(root.frame.kind === "binding" && field.key === "classType")
                            valueRole: "id"
                            textRole: "label"
                            currentIndex: entries.findIndex(e => e.id === (field.initial ?? ""))
                            Accessible.name: field.modelData.label
                            onActivated: {
                                if (currentValue === "" && !root.isList) root.remove(field.key)
                                else root.setValue(field.key, currentValue)
                            }
                        }
                    }
                    Component {
                        id: boolField
                        ComboBox {
                            model: [qsTr("Predefinito"), qsTr("Sì"), qsTr("No")]
                            currentIndex: field.initial === undefined ? 0 : field.initial ? 1 : 2
                            Accessible.name: field.modelData.label
                            onActivated: {
                                if (!currentIndex) root.remove(field.key)
                                else root.setValue(field.key, currentIndex === 1)
                            }
                        }
                    }
                    Component {
                        id: longField
                        TextArea {
                            objectName: "catalogField_" + field.key
                            text: field.initial ?? ""
                            textFormat: TextEdit.PlainText
                            wrapMode: TextEdit.Wrap
                            selectByMouse: true
                            Accessible.name: field.modelData.label
                            onTextChanged: if (activeFocus) root.setText(field.key, text)
                        }
                    }
                    Component {
                        id: shortField
                        RowLayout {
                            TextField {
                                id: input
                                objectName: "catalogField_" + field.key
                                Layout.fillWidth: true
                                Layout.minimumWidth: 0
                                readOnly: root.existing && root.frames.length === 1 && (field.key === "id" || field.key === "type")
                                text: field.initial ?? ""
                                selectByMouse: true
                                placeholderText: field.key === "expression" ? qsTr("Per esempio 2 oppure @level")
                                    : root.frame.kind === "archetype" && field.key === "id" ? qsTr("Per esempio sorcerer.archetype.nome") : ""
                                Accessible.name: field.modelData.label
                                validator: field.kind !== "integer" ? null : root.mapKeyKind === "spellClass" ? spellLevelValidator : intValidator
                                RegularExpressionValidator { id: spellLevelValidator; regularExpression: /[0-9]/ }
                                RegularExpressionValidator { id: intValidator; regularExpression: /-?[0-9]+/ }
                                onTextEdited: {
                                    if (field.kind === "integer" && text !== "") {
                                        const number = Number(text)
                                        root.setValue(field.key, Number.isSafeInteger(number) ? number : text)
                                    } else root.setText(field.key, text)
                                }
                            }
                            Button {
                                objectName: "catalogChoose_" + field.key
                                readonly property bool formula: field.key === "expression" || String(field.key).endsWith("Expression")
                                visible: formula || ["resource", "contributionResource", "target", "featId", "spellId", "itemId", "optionSetId", "featureId", "acquisitionId", "baselineId"].includes(field.kind)
                                text: formula ? qsTr("Inserisci valore…") : qsTr("Scegli…")
                                onClicked: {
                                    const position = input.cursorPosition
                                    if (formula) {
                                        picker.selectFrom(qsTr("Valore della scheda"), root.options("target"), id => {
                                            input.insert(position, "@" + id)
                                            root.setValue(field.key, input.text)
                                        })
                                    } else picker.selectFrom(field.modelData.label, root.options(field.kind), id => {
                                        input.text = id
                                        root.setValue(field.key, id)
                                    })
                                }
                            }
                        }
                    }
                }
            }
            Button {
                visible: root.frames.length > 1 && (root.isList || root.isMap) && root.rows.length === 0 &&
                    root.frames[root.frames.length - 2].value[root.frame.key] == null
                text: qsTr("Imposta elenco vuoto")
                onClicked: { root.attachFrame(); root.dirty = true; root.refresh() }
            }
            Button {
                objectName: "catalogAddEntry"
                visible: root.isList || root.isMap
                text: Schema.isEffect(root.itemKind) ? qsTr("Aggiungi effetto") : qsTr("Aggiungi voce")
                onClicked: root.addEntry()
            }
        }
    }
    CatalogPicker { id: picker }
    Dialog {
        id: keyDialog
        parent: Overlay.overlay
        anchors.centerIn: parent
        modal: true
        title: qsTr("Identificativo della voce")
        footer: DialogButtonBox {
            Button { text: qsTr("Annulla"); DialogButtonBox.buttonRole: DialogButtonBox.RejectRole }
            Button {
                text: qsTr("Aggiungi")
                DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
                enabled: newKey.text.trim().length > 0 && !Schema.own(root.frame.value, newKey.text.trim())
            }
        }
        contentItem: TextField { id: newKey; placeholderText: qsTr("Identificativo") }
        onAccepted: {
            root.chooseMapKey(newKey.text.trim())
        }
    }
}
