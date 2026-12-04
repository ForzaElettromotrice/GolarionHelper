pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "CatalogSchema.js" as Schema

Page {
    id: page
    required property var editor
    enum Section { Categories, Browser, Definition }
    property var category: Schema.categories[0]
    property int section: CatalogPage.Categories
    property var entries: []
    property string query: ""
    property bool sourcesAvailable: false
    property var fieldOptions: null
    property var draft: null
    property var featureCache: null
    property string originalId: ""
    property string revision: ""
    property string errorMessage: ""
    property string savedMessage: ""
    property var afterDiscard: null
    property var closeAfterSave: null
    property bool saving: false
    padding: width < 500 ? 12 : 24

    function suffix(kind) { return kind[0].toUpperCase() + kind.slice(1) }
    function browse(kind) {
        if (kind) {
            category = Schema.categories.find(entry => entry.kind === kind)
            query = ""
        }
        const result = editor.entries(category.kind)
        errorMessage = result.error ?? result.warning ?? ""
        entries = result.entries ?? []
        sourcesAvailable = !result.error
        section = CatalogPage.Browser
        fieldOptions = null
    }
    function edit(id) {
        if (!id && !category.create) return
        const result = id ? editor.openDefinition(category.kind, id) : {}
        if (result.error) { errorMessage = result.error; return }
        originalId = id
        featureCache = null
        revision = result.revision ?? ""
        if (!fieldOptions) {
            const options = editor.fieldOptions()
            if (!options.error) fieldOptions = options
        }
        draft = result.document ? JSON.parse(result.document) : Schema.blank(category.kind)
        errorMessage = ""
        savedMessage = ""
        section = CatalogPage.Definition
    }
    function save() {
        if (saving) return
        saving = true
        errorMessage = ""
        savedMessage = ""
        editor.publish(category.kind, originalId, revision, JSON.stringify(draft, null, 2))
    }
    Connections {
        target: page.editor
        function onPublicationFinished(result) { if (page.saving) page.finishSave(result) }
    }
    function finishSave(result) {
        saving = false
        const close = closeAfterSave
        closeAfterSave = null
        errorMessage = result.error ? qsTr("Salvataggio non riuscito. %1").arg(result.error) : ""
        if (errorMessage) { savedMessage = ""; return }
        originalId = category.kind === "class" ? draft.type : draft.id
        revision = result.revision
        body.item.dirty = false
        savedMessage = result.warning || qsTr("Modifiche salvate. Le schede useranno il catalogo aggiornato al prossimo avvio.")
        if (close) close()
    }
    function classFeatures(type) {
        if (!type) return []
        if (featureCache?.type === type) return featureCache.features
        const result = editor.classFeatures(type)
        if (result.error) { errorMessage = result.error; return [] }
        featureCache = {type, features:result.features}
        return result.features
    }
    function confirmDiscard(callback) {
        afterDiscard = callback
        discard.open()
    }
    function confirmWindowClose(callback) {
        if (saving) { closeAfterSave = callback; return true }
        if (section !== CatalogPage.Definition || !body.item?.dirty) return false
        confirmDiscard(callback)
        return true
    }
    function goBack() {
        if (saving) return true
        if (section === CatalogPage.Definition) {
            if (body.item.goUp()) return true
            if (body.item.dirty) confirmDiscard(() => browse())
            else browse()
        } else if (section === CatalogPage.Browser) {
            errorMessage = ""
            section = CatalogPage.Categories
        } else return false
        return true
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 12
        Label {
            Layout.fillWidth: true
            text: page.section === CatalogPage.Categories ? qsTr("Aggiungi al catalogo")
                : page.section === CatalogPage.Browser ? page.category.plural
                : page.originalId ? page.category.edit : page.category.create
            font.pixelSize: 26
            font.weight: Font.DemiBold
            color: "#253947"
        }
        Loader {
            id: body
            enabled: !page.saving
            Layout.fillWidth: true
            Layout.fillHeight: true
            sourceComponent: page.section === CatalogPage.Categories ? categories
                : page.section === CatalogPage.Browser ? browser : form
        }
        Label {
            objectName: "catalogStatus"
            Layout.fillWidth: true
            visible: text.length > 0
            text: page.errorMessage || (page.section === CatalogPage.Definition && !body.item?.dirty ? page.savedMessage : "")
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            color: page.errorMessage ? "#a13c2a" : "#315b57"
        }
        Button {
            objectName: "saveCatalog" + page.suffix(page.category.kind)
            Layout.alignment: Qt.AlignRight
            visible: page.section === CatalogPage.Definition
            enabled: !page.saving
            text: page.saving ? qsTr("Salvataggio…") : qsTr("Salva")
            highlighted: true
            onClicked: page.save()
        }
    }
    Component {
        id: categories
        ScrollView {
            id: categoryScroll
            clip: true
            contentWidth: availableWidth
            GridLayout {
                width: categoryScroll.availableWidth
                columns: width >= 800 ? 3 : width >= 510 ? 2 : 1
                uniformCellWidths: true
                rowSpacing: 8
                columnSpacing: 8
                Repeater {
                    model: Schema.categories
                    delegate: Button {
                        required property var modelData
                        objectName: "catalog" + page.suffix(modelData.kind) + "Category"
                        Layout.fillWidth: true
                        Layout.preferredHeight: 54
                        text: modelData.name
                        onClicked: page.browse(modelData.kind)
                    }
                }
            }
        }
    }
    Component {
        id: browser
        ColumnLayout {
            RowLayout {
                Layout.fillWidth: true
                TextField {
                    id: search
                    text: page.query
                    onTextEdited: page.query = text
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    placeholderText: qsTr("Cerca per nome o identificativo")
                    Accessible.name: placeholderText
                }
                Button {
                    objectName: "newCatalog" + page.suffix(page.category.kind)
                    visible: !!page.category.create
                    enabled: page.sourcesAvailable
                    text: page.category.create ?? ""
                    onClicked: page.edit("")
                }
            }
            ListView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                Label {
                    anchors.centerIn: parent
                    visible: parent.count === 0 && page.sourcesAvailable
                    text: page.query ? qsTr("Nessuna corrispondenza") : qsTr("Nessuna voce in questa categoria")
                    color: "#536976"
                }
                model: {
                    const query = search.text.trim().toLowerCase()
                    return page.entries.filter(e => (e.name + " " + e.id).toLowerCase().includes(query))
                }
                ScrollBar.vertical: ScrollBar {}
                delegate: ItemDelegate {
                    id: entryRow
                    objectName: "catalogEntry_" + modelData.id
                    required property var modelData
                    width: ListView.view.width
                    contentItem: RowLayout {
                        Label {
                            Layout.fillWidth: true
                            text: entryRow.modelData.name
                            textFormat: Text.PlainText
                            elide: Text.ElideRight
                        }
                        Label {
                            Layout.maximumWidth: page.width * 0.4
                            text: entryRow.modelData.id
                            textFormat: Text.PlainText
                            color: "#536976"
                            elide: Text.ElideRight
                        }
                    }
                    Accessible.name: modelData.name
                    onClicked: page.edit(modelData.id)
                }
            }
        }
    }
    Component {
        id: form
        CatalogForm {
            document: page.draft
            existing: page.originalId.length > 0
            category: page.category
            classFeatures: page.classFeatures
            fieldOptions: page.fieldOptions ?? ({})
        }
    }
    Dialog {
        id: discard
        parent: Overlay.overlay
        anchors.centerIn: parent
        modal: true
        title: qsTr("Scartare le modifiche?")
        footer: DialogButtonBox {
            Button { text: qsTr("Continua a modificare"); DialogButtonBox.buttonRole: DialogButtonBox.RejectRole }
            Button { text: qsTr("Scarta"); DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole }
        }
        onAccepted: {
            body.item.dirty = false
            page.afterDiscard()
        }
    }
}
