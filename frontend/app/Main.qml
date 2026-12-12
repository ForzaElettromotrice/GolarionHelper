pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Golarion.App
import Golarion.Sheet

ApplicationWindow {
    id: window

    required property SessionController sessionController
    required property SheetController sheetController
    property var catalogEditor
    property var profileController: null
    readonly property string localPlayerName: profileController?.displayName ?? "Franco"
    readonly property bool inSession: sessionController.activeName.length > 0
    readonly property bool hosting: sessionController.hostingPort > 0
    readonly property SessionPage sessionPage: navigation.currentItem as SessionPage

    onHostingChanged: if (hosting) enlargeForSession()

    function enlargeForSession() {
        if (!screen)
            return
        const targetWidth = Math.floor(0.9 * Math.min(screen.width, screen.desktopAvailableWidth))
        const targetHeight = Math.floor(0.9 * Math.min(screen.height, screen.desktopAvailableHeight))
        // Wayland can report a floating window as maximized even at its small client size.
        const smallWaylandWindow = Qt.platform.pluginName.startsWith("wayland")
            && visibility === Window.Maximized && width < targetWidth && height < targetHeight
        if (visibility !== Window.Windowed && !smallWaylandWindow)
            return
        if (smallWaylandWindow) {
            // A plain resize can update Qt's geometry without changing the displayed surface.
            releaseMinimum.previousWidth = minimumWidth
            releaseMinimum.previousHeight = minimumHeight
            minimumWidth = targetWidth
            minimumHeight = targetHeight
            releaseMinimum.restart()
        }
        width = Math.max(width, targetWidth)
        height = Math.max(height, targetHeight)
    }

    width: 1100
    Timer {
        id: releaseMinimum
        property int previousWidth
        property int previousHeight
        interval: 350
        onTriggered: { window.minimumWidth = previousWidth; window.minimumHeight = previousHeight }
    }
    height: 760
    minimumWidth: 360
    minimumHeight: 240
    visible: true
    title: qsTr("Golarion Helper")
    onClosing: event => {
        if (navigation.currentItem instanceof CatalogPage && navigation.currentItem.confirmWindowClose(() => window.close()))
            event.accepted = false
    }
    color: "#f7f8fa"
    font.pixelSize: 14
    palette.windowText: "#222831"
    palette.buttonText: "#222831"
    palette.button: "#eef1f4"
    palette.highlight: "#315b83"

    header: ToolBar {
        padding: 12
        leftPadding: 20
        rightPadding: 20

        background: Rectangle {
            color: "#ffffff"

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: 1
                color: "#e1e5ea"
            }
        }

        contentItem: GridLayout {
            columns: window.sessionController.hostedCampaignOpen && window.width < (window.hosting ? 800 : 540) ? 1 : 2
            columnSpacing: 16
            rowSpacing: 6

            RowLayout {
                Layout.fillWidth: true
                Layout.minimumHeight: window.sessionController.hostedCampaignOpen ? 40 : 0
                spacing: 12

                Button {
                    Layout.minimumHeight: 34
                    leftPadding: 14
                    rightPadding: 14
                    visible: navigation.depth > 1 &&
                             (!window.inSession || (window.sessionController.hostedCampaignOpen && !window.hosting))
                    enabled: !window.sessionController.busy && !window.sheetController.opening
                    objectName: "navigateBack"
                    text: qsTr("Indietro")
                    onClicked: {
                        window.sessionController.clearError()
                        if (window.sessionController.hostedCampaignOpen)
                            window.sessionController.closeHostedCampaign()
                        else if (!(navigation.currentItem instanceof CatalogPage) || !navigation.currentItem.goBack())
                            navigation.pop(navigation.get(navigation.depth - 2), StackView.Immediate)
                    }
                }


                Label {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    visible: window.inSession
                    text: window.sessionController.activeName
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    font.pixelSize: 22
                    font.weight: Font.DemiBold
                }

                RowLayout {
                    visible: window.hosting
                    spacing: 6
                    Label {
                        visible: addressSelector.count === 1
                        text: addressSelector.currentText
                        Accessible.name: qsTr("IP e porta: %1").arg(text)
                    }
                    ComboBox {
                        id: addressSelector
                        visible: count > 1
                        model: window.sessionController.inviteEndpoints
                        implicitContentWidthPolicy: ComboBox.WidestText
                        Accessible.name: qsTr("IP e porta")
                    }
                    Button {
                        visible: addressSelector.count > 0
                        text: qsTr("Copia indirizzo")
                        onClicked: window.sessionController.copyInvitationText(addressSelector.currentText)
                    }
                }
            }

            RowLayout {
                Layout.alignment: Qt.AlignRight
                spacing: 8

                ToolButton {
                    objectName: "profileButton"
                    visible: !!window.profileController
                    text: qsTr("Profilo: %1").arg(window.profileController?.name ?? "")
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Clic per cambiare profilo; clic destro per aprirlo in un’altra finestra.")
                    onClicked: picker.showProfiles(false)
                    TapHandler { acceptedButtons: Qt.RightButton; onTapped: picker.showProfiles(true) }
                }

                Label {
                    visible: window.sessionController.hostedCampaignOpen
                    text: qsTr("Codice %1").arg(window.sessionController.inviteCode)
                    font.weight: Font.DemiBold
                    Accessible.name: qsTr("Codice d’invito %1").arg(window.sessionController.inviteCode)
                }

                Button {
                    visible: window.sessionController.hostedCampaignOpen
                    implicitWidth: Math.max(60, implicitContentWidth + leftPadding + rightPadding)
                    text: qsTr("Copia")
                    Accessible.name: qsTr("Copia codice d’invito")
                    onClicked: window.sessionController.copyInvitationText(window.sessionController.inviteCode)
                }

                Button {
                    visible: window.inSession
                    enabled: !window.sessionController.busy &&
                             (!window.sessionController.hostedCampaignOpen || window.hosting ||
                              (window.sessionPage !== null && window.sessionPage.portValid))
                    text: {
                        if (!window.sessionController.hostedCampaignOpen)
                            return qsTr("Disconnetti")
                        if (window.hosting)
                            return qsTr("Ferma hosting")
                        return window.sessionController.busy ? qsTr("Avvio in corso…") : qsTr("Avvia hosting")
                    }
                    onClicked: {
                        if (window.hosting)
                            window.sessionController.stopHosting()
                        else if (window.sessionController.hostedCampaignOpen && window.sessionPage !== null)
                            window.sessionPage.startHosting()
                        else
                            window.sessionController.disconnectSession()
                    }
                }
            }
        }
    }

    StackView {
        id: navigation

        anchors.fill: parent
        initialItem: ColumnLayout {
            spacing: 0
            RowLayout {
                spacing: 0
                uniformCellSizes: true
                Layout.fillWidth: true
                Layout.fillHeight: true
                HomeTile {
                    text: qsTr("Sessioni")
                    onClicked: navigation.push(sessionsPage, StackView.Immediate)
                }
                HomeTile {
                    text: qsTr("Schede")
                    onClicked: navigation.push(savedSheetsPage, StackView.Immediate)
                }
            }
            HomeTile {
                objectName: "openWiki"
                enabled: !!window.catalogEditor
                Layout.fillHeight: false
                Layout.preferredHeight: 72
                text: qsTr("Wiki")
                onClicked: navigation.push(wikiPage, StackView.Immediate)
            }
            HomeTile {
                objectName: "openCatalogEditor"
                enabled: !!window.catalogEditor
                Layout.fillHeight: false
                Layout.preferredHeight: 72
                text: qsTr("Aggiungi al catalogo")
                onClicked: navigation.push(catalogPage, StackView.Immediate)
            }
        }
    }

    Component {
        id: wikiPage
        Page {
            padding: width < 500 ? 12 : 24
            ColumnLayout {
                anchors.fill: parent
                Label { text: qsTr("Wiki"); font.pixelSize: 24; font.bold: true }
                HomeTile {
                    objectName: "openWikiRaces"
                    text: qsTr("Razze")
                    Layout.fillHeight: false
                    Layout.preferredHeight: 72
                    onClicked: navigation.push(wikiIndexPage, {category: "race"}, StackView.Immediate)
                }
                HomeTile {
                    objectName: "openWikiClasses"
                    text: qsTr("Classi")
                    Layout.fillHeight: false
                    Layout.preferredHeight: 72
                    onClicked: navigation.push(wikiIndexPage, {category: "class"}, StackView.Immediate)
                }
                HomeTile {
                    objectName: "openWikiArchetypes"
                    text: qsTr("Archetipi")
                    Layout.fillHeight: false
                    Layout.preferredHeight: 72
                    onClicked: navigation.push(wikiIndexPage, {category: "wikiArchetype"}, StackView.Immediate)
                }
                HomeTile {
                    objectName: "openWikiSpells"
                    text: qsTr("Incantesimi")
                    Layout.fillHeight: false
                    Layout.preferredHeight: 72
                    onClicked: navigation.push(wikiIndexPage, {category: "spell"}, StackView.Immediate)
                }
                HomeTile {
                    objectName: "openWikiFeats"
                    text: qsTr("Talenti")
                    Layout.fillHeight: false
                    Layout.preferredHeight: 72
                    onClicked: navigation.push(wikiIndexPage, {category: "feat"}, StackView.Immediate)
                }
                Item { Layout.fillHeight: true }
            }
        }
    }

    Component {
        id: wikiIndexPage
        Page {
            id: articleIndex
            required property string category
            readonly property bool archetypes: category === "wikiArchetype"
            readonly property bool classes: category === "class"
            readonly property bool feats: category === "feat"
            readonly property bool spells: category === "spell"
            readonly property string prefix: archetypes ? "wikiArchetype" : feats ? "wikiFeat" : spells ? "wikiSpell" : classes ? "wikiClass" : "wikiRace"
            readonly property var catalog: window.catalogEditor.entries(category)
            readonly property var articles: (catalog.entries ?? []).filter(entry => archetypes || category === "race" || entry.hasWikiArticle)
            readonly property string query: search.text.trim().toLocaleLowerCase()
            readonly property var matches: query.length
                ? articles.filter(entry => entry.name.toLocaleLowerCase().includes(query) || (archetypes && [entry.sourceName, entry.className].some(value => value.toLocaleLowerCase().includes(query)))) : articles
            padding: width < 500 ? 16 : 32
            ColumnLayout {
                anchors.horizontalCenter: parent.horizontalCenter
                width: Math.min(parent.width, 760)
                height: parent.height
                spacing: 12
                Label { text: articleIndex.archetypes ? qsTr("Archetipi") : articleIndex.feats ? qsTr("Talenti") : articleIndex.spells ? qsTr("Incantesimi") : articleIndex.classes ? qsTr("Classi") : qsTr("Razze"); font.pixelSize: 28; font.weight: Font.DemiBold }
                TextField {
                    id: search
                    objectName: articleIndex.prefix + "Search"
                    Layout.fillWidth: true
                    visible: articleIndex.articles.length > 0
                    placeholderText: articleIndex.archetypes ? qsTr("Cerca un archetipo o una classe…") : articleIndex.feats ? qsTr("Cerca un talento…") : articleIndex.spells ? qsTr("Cerca un incantesimo…") : articleIndex.classes ? qsTr("Cerca una classe…") : qsTr("Cerca una razza…")
                    Accessible.name: placeholderText
                }
                Label {
                    Layout.fillWidth: true
                    text: articleIndex.catalog.error || articleIndex.catalog.warning || ""
                    visible: text.length > 0
                    wrapMode: Text.Wrap
                    textFormat: Text.PlainText
                }
                Label {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    objectName: articleIndex.prefix + "Empty"
                    visible: !articleList.count && !articleIndex.catalog.error
                    text: articleIndex.archetypes ? qsTr("Nessun archetipo corrisponde alla ricerca.") : articleIndex.feats ? (articleIndex.articles.length ? qsTr("Nessun talento corrisponde alla ricerca.") : qsTr("Nessun talento nella Wiki."))
                             : articleIndex.spells ? (articleIndex.articles.length ? qsTr("Nessun incantesimo corrisponde alla ricerca.") : qsTr("Nessun incantesimo nella Wiki."))
                             : articleIndex.classes ? (articleIndex.articles.length ? qsTr("Nessuna classe corrisponde alla ricerca.") : qsTr("Nessuna classe nella Wiki."))
                             : articleIndex.articles.length ? qsTr("Nessuna razza corrisponde alla ricerca.")
                                                : qsTr("Nessuna razza nel catalogo.")
                }
                ListView {
                    id: articleList
                    objectName: articleIndex.prefix + "List"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    visible: count > 0
                    clip: true
                    spacing: 2
                    model: articleIndex.matches
                    ScrollBar.vertical: ScrollBar {}
                    delegate: Column {
                        required property int index
                        required property var modelData
                        readonly property string initial: modelData.name.charAt(0).toLocaleUpperCase()
                        width: articleList.width - 12
                        Label {
                            visible: index === 0 || initial !== articleIndex.matches[index - 1]?.name.charAt(0).toLocaleUpperCase()
                            text: initial
                            color: "#315b83"
                            font.weight: Font.Bold
                            padding: 6
                        }
                        ItemDelegate {
                            objectName: articleIndex.prefix + "_" + (articleIndex.archetypes ? modelData.classId + "_" : "") + modelData.id
                            width: parent.width
                            padding: 12
                            text: articleIndex.archetypes ? modelData.name + " · " + modelData.className : modelData.name
                            onClicked: articleIndex.archetypes
                                ? navigation.push(wikiArchetypeDetail, {classId: modelData.classId, archetypeId: modelData.id}, StackView.Immediate)
                                : articleIndex.spells || articleIndex.feats
                                ? navigation.push(wikiRulesDetail, {category: articleIndex.category, entryId: modelData.id, featArticles: articleIndex.feats ? articleIndex.articles : []}, StackView.Immediate)
                                : articleIndex.classes
                                ? navigation.push(wikiClassDetail, {classId: modelData.id}, StackView.Immediate)
                                : navigation.push(wikiRaceDetail, {raceId: modelData.id}, StackView.Immediate)
                            contentItem: Label {
                                text: parent.text
                                textFormat: Text.PlainText
                                wrapMode: Text.Wrap
                            }
                            background: Rectangle {
                                radius: 5
                                color: parent.hovered || parent.visualFocus ? "#e7edf4" : "#ffffff"
                                border.color: "#e1e5ea"
                            }
                        }
                    }
                }
            }
        }
    }

    Component {
        id: wikiRulesDetail
        WikiRulesArticlePage {
            editor: window.catalogEditor
            onFeatRequested: (featId, english) => navigation.push(wikiRulesDetail, {
                category: "feat", entryId: featId, initiallyEnglish: english, featArticles: featArticles
            }, StackView.Immediate)
        }
    }

    Component {
        id: wikiArchetypeDetail
        WikiArchetypePage {
            editor: window.catalogEditor
            onFeatureRequested: featureId => {
                const previous = navigation.depth > 1 ? navigation.get(navigation.depth - 2) : null
                if (previous && previous.classId === classId && typeof previous.jumpToFeature === "function") {
                    navigation.pop(StackView.Immediate)
                    Qt.callLater(() => previous.jumpToFeature(featureId))
                } else {
                    const owner = navigation.push(wikiClassDetail, {classId: classId, initiallyEnglish: english}, StackView.Immediate)
                    Qt.callLater(() => owner.jumpToFeature(featureId))
                }
            }
        }
    }

    Component {
        id: wikiClassDetail
        WikiClassPage {
            editor: window.catalogEditor
            onRelatedClassRequested: relatedId => navigation.push(wikiClassDetail, {classId: relatedId, initiallyEnglish: english}, StackView.Immediate)
            onArchetypeRequested: archetypeId => navigation.push(wikiArchetypeDetail, {
                classId: classId, archetypeId: archetypeId, initiallyEnglish: english, classDocument: definition
            }, StackView.Immediate)
            onOptionSetRequested: setId => navigation.push(wikiOptionSetDetail, {setId}, StackView.Immediate)
        }
    }

    Component {
        id: wikiOptionSetDetail
        WikiOptionSetPage {
            editor: window.catalogEditor
            onOptionSetRequested: nextId => navigation.push(wikiOptionSetDetail, {setId: nextId}, StackView.Immediate)
        }
    }

    Component {
        id: wikiRaceDetail
        WikiRacePage { editor: window.catalogEditor }
    }

    Component {
        id: catalogPage
        CatalogPage { editor: window.catalogEditor }
    }

    Component {
        id: savedSheetsPage
        SavedSheetsPage { controller: window.sheetController }
    }

    Component {
        id: sheetPage
        ControlledSheet { controller: window.sheetController }
    }

    property var sessionWindows: new Map()
    Component {
        id: sessionSheetWindow
        ApplicationWindow {
            id: remote
            required property string sheetId
            required property SheetController presenter
            objectName: "sessionSheetWindow"
            width: 1100
            height: 760
            visible: true
            title: presenter.identity.name || qsTr("Scheda di partita")
            header: Label {
                padding: 8
                text: remote.presenter.errorMessage || (remote.presenter.sessionWritable
                    ? qsTr("Scheda di partita · Modifiche sincronizzate con l’host")
                    : qsTr("Scheda di partita · Sola lettura"))
            }
            ControlledSheet {
                anchors.fill: parent
                controller: remote.presenter
                writable: remote.presenter.sessionWritable
            }
            onClosing: event => {
                event.accepted = false
                window.sessionController.closeSessionSheet(sheetId)
            }
        }
    }

    Connections {
        target: window.sessionController
        function onSessionSheetReady(id, presenter) {
            let item = window.sessionWindows.get(id)
            if (!item) {
                item = sessionSheetWindow.createObject(window, {sheetId: id, presenter: presenter})
                if (!item) return
                window.sessionWindows.set(id, item)
            }
            item.show()
            item.raise()
            item.requestActivate()
        }
        function onSessionSheetRemoved(id) {
            const item = window.sessionWindows.get(id)
            if (item) { window.sessionWindows.delete(id); item.hide(); item.destroy() }
        }
    }

    Connections {
        target: window.sheetController
        function onSheetOpened() {
            if (navigation.currentItem instanceof SavedSheetsPage)
                navigation.push(sheetPage, StackView.Immediate)
        }
    }

    Component {
        id: sessionsPage

        CampaignsPage {
            controller: window.sessionController
            localName: window.localPlayerName
        }
    }

    ProfilePicker {
        id: picker
        controller: window.profileController
        onChosen: (id, separate) => {
            const open = () => window.profileController.openProfile(id, separate)
            if (separate) { open(); return }
            if (navigation.currentItem instanceof CatalogPage && navigation.currentItem.confirmWindowClose(open)) return
            if (window.inSession) { leaveProfile.nextId = id; leaveProfile.open(); return }
            open()
        }
    }
    Dialog {
        id: leaveProfile
        property string nextId
        anchors.centerIn: parent
        title: qsTr("Cambiare profilo?")
        modal: true
        standardButtons: Dialog.Yes | Dialog.No
        Label { text: window.hosting ? qsTr("La partita in hosting verrà fermata.") : qsTr("La sessione corrente verrà chiusa.") }
        onAccepted: window.profileController.openProfile(nextId, false)
    }
    Dialog {
        id: profileError
        anchors.centerIn: parent
        title: qsTr("Profili")
        modal: true
        standardButtons: Dialog.Ok
        Label { id: profileErrorText }
    }
    Connections {
        target: window.profileController
        function onError(message) { profileErrorText.text = message; profileError.open() }
        function onSwitching() {
            permissionsDialog.close()
            if (window.hosting) window.sessionController.stopHosting()
            else if (window.sessionController.hostedCampaignOpen) window.sessionController.closeHostedCampaign()
            else if (window.inSession) window.sessionController.disconnectSession()
            if (navigation.depth > 1) navigation.pop(null, StackView.Immediate)
        }
    }

    ParticipantPermissionsDialog {
        id: permissionsDialog
        controller: window.sessionController
        canEditDelegation: window.hosting
    }

    Connections {
        target: window.sessionController

        function onSessionOpened() {
            navigation.push(activeSessionPage, StackView.Immediate)
            if (!window.sessionController.hostedCampaignOpen) window.enlargeForSession()
        }

        function onSessionClosed() {
            permissionsDialog.close()
            navigation.pop(navigation.get(navigation.depth - 2), StackView.Immediate)
        }
    }

    Component {
        id: activeSessionPage

        SessionPage {
            paletteProfile: window.profileController
            controller: window.sessionController
            localName: window.localPlayerName
            onPermissionsRequested: (userId, displayName) => permissionsDialog.openFor(userId, displayName)
        }
    }


    component HomeTile: Button {
        id: tile

        Layout.fillWidth: true
        Layout.fillHeight: true
        font.pixelSize: 22
        font.weight: Font.DemiBold
        palette.button: "#ffffff"

        background: Rectangle {
            color: tile.down ? "#e7edf4" : tile.palette.button
            border.color: tile.visualFocus || tile.hovered ? tile.palette.highlight : "#e1e5ea"
            border.width: tile.visualFocus ? 2 : 1
        }
    }
}
