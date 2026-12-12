pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs as Dialogs
import Golarion.App
import Golarion.Sheet
import "CatalogSchema.js" as CatalogSchema

SheetView {
    id: localSheet
    required property SheetController controller
    property bool writable: true
    identityEditingEnabled: writable
    extendedEditingEnabled: writable
    identity: localSheet.controller.identity
    portraitSource: localSheet.controller.portraitSource
    tokenSource: localSheet.controller.tokenSource
    onIdentityImageRequested: token => { imagePicker.forToken = token; imagePicker.open() }
    onIdentityImageRemovalRequested: token => localSheet.controller.clearIdentityImage(token)
    Dialogs.FileDialog {
        id: imagePicker
        property bool forToken
        title: forToken ? qsTr("Scegli il token") : qsTr("Scegli il ritratto")
        nameFilters: [qsTr("Immagini (*.png *.jpg *.jpeg *.webp)")]
        onAccepted: localSheet.controller.setIdentityImage(forToken, selectedFile)
    }
    combatEnabled: true
    abilityScoresData: localSheet.controller.abilityScores
    skillScoresData: localSheet.controller.skillScores
    savingThrowsData: localSheet.controller.savingThrows
    armorClassData: localSheet.controller.armorClass
    hitPointsData: localSheet.controller.hitPoints
    movementData: localSheet.controller.movement
    defensesData: localSheet.controller.defenses
    initiativeData: localSheet.controller.initiative
    activeConditionsData: localSheet.controller.activeConditions
    actionsData: localSheet.controller.actions
    attacksData: localSheet.controller.attacks
    baseAttackBonusData: localSheet.controller.baseAttackBonus
    combatManeuversData: localSheet.controller.combatManeuvers
    attackRoutinesData: localSheet.controller.attackRoutines
    enhancementsTabPage: Component {
        Column {
            spacing: 8
            Label {
                width: parent.width
                visible: text.length > 0
                text: localSheet.controller.errorMessage
                color: "#a13c2a"
                wrapMode: Text.Wrap
            }
            EnhancementsPanel {
                width: parent.width
                enhancements: localSheet.controller.enhancements
                resourceNames: {
                    const names = Object.assign({}, CatalogSchema.resourceLabels);
                    for (const skill of localSheet.skillScoresData.skills ?? [])
                        names[skill.resourceName] = skill.name;
                    return names;
                }
                expressionTargets: enhancements.expressionTargets ?? []
                effectResources: (enhancements.modifierResources ?? []).map(id => ({id, name: id,
                    kinds: [EnhancementsPanel.Bonus, EnhancementsPanel.Penalty]}))
                    .concat((enhancements.contributionResources ?? []).map(id => ({id, name: id,
                        kinds: [EnhancementsPanel.Contribution]})))
                    .sort((first, second) => first.id.localeCompare(second.id))
                bonusTypes: localSheet.controller.enhancementBonusTypes()
                onAddEnhancementGroupRequested: definition => localSheet.controller.addEnhancementGroup(definition)
                onAddEnhancementRequested: (groupId, definition) => localSheet.controller.addEnhancement(groupId, definition)
                onRemoveEnhancementRequested: (groupId, effectId) => localSheet.controller.removeEnhancement(groupId, effectId)
                onRemoveEnhancementGroupRequested: groupId => localSheet.controller.removeEnhancementGroup(groupId)
                onSetEnhancementGroupActiveRequested: (groupId, active) => localSheet.controller.setEnhancementGroupActive(groupId, active)
            }
        }
    }
    conditionsTabPage: Component {
        Column {
            spacing: 8
            Label {
                width: parent.width
                visible: text.length > 0
                text: localSheet.controller.errorMessage
                color: "#a13c2a"
                wrapMode: Text.Wrap
            }
            ConditionsPanel {
                width: parent.width
                conditions: localSheet.controller.conditions
                automaticConditionIds: conditions.automaticConditionIds ?? []
                onAddConditionRequested: definition => localSheet.controller.addCondition(definition)
                onRemoveConditionsRequested: ids => localSheet.controller.removeConditions(ids)
            }
        }
    }
    spellsTabPage: Component {
        Column {
            spacing: 24
            Label {
                width: parent.width
                visible: text.length > 0
                text: localSheet.controller.errorMessage
                color: "#a13c2a"
                wrapMode: Text.Wrap
            }
            SpellcastingsPanel {
                id: spellsPanel
                width: parent.width
                spellcastings: localSheet.controller.spellcastings
                spellNames: localSheet.controller.spellCatalogData.names ?? ({})
                spellCatalog: localSheet.controller.spellCatalogData.catalog ?? []
                spellLevelsByClass: localSheet.controller.spellCatalogData.levels ?? ({})
                metamagicDetails: [
                    {name: qsTr("Incantesimi Potenziati"), levelAdjustment: 2},
                    {name: qsTr("Incantesimi Ingranditi"), levelAdjustment: 1},
                    {name: qsTr("Incantesimi Estesi"), levelAdjustment: 1},
                    {name: qsTr("Incantesimi Intensificati")},
                    {name: qsTr("Incantesimi Massimizzati"), levelAdjustment: 3},
                    {name: qsTr("Incantesimi Rapidi"), levelAdjustment: 4},
                    {name: qsTr("Incantesimi Silenziosi"), levelAdjustment: 1},
                    {name: qsTr("Incantesimi Immobili"), levelAdjustment: 1},
                    {name: qsTr("Incantesimi Ampliati"), levelAdjustment: 3},
                    {name: qsTr("Incantesimi Elementali"), levelAdjustment: 1},
                    {name: qsTr("Incantesimi a Distanza")},
                    {name: qsTr("Incantesimi Intensificati (dadi)"), levelAdjustment: 1},
                    {name: qsTr("Incantesimi Selettivi"), levelAdjustment: 1}
                ]
                canPrepareSpell: (casting, slot, spellId, metamagic) =>
                    localSheet.controller.spellPreparationCount(casting.id, slot, spellId, metamagic ?? []) > 0
                preparationSlotCount: (casting, slot, spellId, metamagic) =>
                    localSheet.controller.spellPreparationCount(casting.id, slot, spellId, metamagic ?? [])
                preparationMetamagicOptions: (casting, slot, spellId) =>
                    localSheet.controller.spellMetamagicOptions(SheetController.Prepare, casting, slot, {spellId})
                castPreview: (casting, slot, input) => localSheet.controller.spellPreview(
                    !slot ? (casting.mode === SpellcastingsPanel.Flexible ? SheetController.CastFlexibleCantrip : SheetController.CastCantrip) : casting.mode === SpellcastingsPanel.Prepared ? SheetController.ConsumePrepared
                    : casting.mode === SpellcastingsPanel.Flexible ? SheetController.ConsumeFlexible : SheetController.ConsumeSpontaneous,
                    casting.id, slot ?? {}, input)
                canCastSpontaneousSpell: (casting, slot, spellId) =>
                    localSheet.controller.canConsumeSpell(slot ? SheetController.ConsumeSpontaneous : SheetController.CastCantrip, casting.id, slot ?? {}, {spellId})
                castingMetamagicOptions: (casting, entry, replacement) =>
                    localSheet.controller.spellMetamagicOptions(!entry.slot ? SheetController.CastCantrip : casting.mode === SpellcastingsPanel.Prepared
                        ? SheetController.ConsumePrepared : SheetController.ConsumeSpontaneous, casting, entry.slot ?? {},
                        {spellId: entry.spellId, replacement: replacement ?? null})
                conversionSpellOptions: (casting, entry) => localSheet.controller.spellConversionOptions(casting.id, entry.slot)
                canPrepareFlexibleSpell: (casting, slot, spellId) =>
                    localSheet.controller.spellPreparationCount(casting.id, slot, spellId, []) > 0
                flexiblePreparationMetamagicOptions: (casting, slot, spellId) =>
                    localSheet.controller.spellMetamagicOptions(SheetController.PrepareFlexible, casting, slot, {spellId})
                canCastFlexibleSpell: (casting, slot, preparation) =>
                    localSheet.controller.canConsumeSpell(slot ? SheetController.ConsumeFlexible : SheetController.CastFlexibleCantrip, casting.id, slot ?? {}, {preparation: preparation.preparationId})
                flexibleCastingMetamagicOptions: (casting, slot, preparation) =>
                    localSheet.controller.spellMetamagicOptions(slot ? SheetController.ConsumeFlexible : SheetController.CastFlexibleCantrip, casting, slot ?? {},
                        {preparation: preparation.preparationId})
                onPrepareSpellRequested: (id, slots, spellId, metamagic) =>
                    localSheet.controller.spellCommand(SheetController.Prepare, id, {slots, spellId, metamagic})
                onConsumeSpellRequested: (id, slot, metamagic, replacement) =>
                    localSheet.controller.spellCommand(SheetController.ConsumePrepared, id, {slot, metamagic, replacement})
                onCastSpontaneousSpellRequested: (id, slot, spellId, metamagic) =>
                    slot ? localSheet.controller.spellCommand(SheetController.ConsumeSpontaneous, id, {slot, spellId, metamagic})
                         : localSheet.controller.spellCommand(SheetController.CastCantrip, id, {spellId, metamagic})
                onPrepareFlexibleSpellRequested: (id, slot, spellId, metamagic) =>
                    localSheet.controller.spellCommand(SheetController.PrepareFlexible, id, {slot, spellId, metamagic})
                onCastFlexibleSpellRequested: (id, slot, preparation, metamagic, mixingPermissionId) =>
                    localSheet.controller.spellCommand(slot ? SheetController.ConsumeFlexible : SheetController.CastFlexibleCantrip, id, {slot, preparation, metamagic, mixingPermissionId})
                onClearFlexiblePreparationRequested: (id, slot) =>
                    localSheet.controller.spellCommand(SheetController.ClearPreparation, id, {slot})
                onClearSpellSlotRequested: (id, slot) =>
                    localSheet.controller.spellCommand(SheetController.ClearSlot, id, {slot})
                onResetSpellSlotsRequested: id => localSheet.controller.spellCommand(SheetController.ResetSlots, id, {})
                onAddSpellToRepertoireRequested: (id, spellId) =>
                    localSheet.controller.spellCommand(SheetController.AddToRepertoire, id, {spellId})
                onForgetSpellRequested: (id, spellId, selection) =>
                    localSheet.controller.spellCommand(selection ? SheetController.RemoveRepertoireSelection : SheetController.RemoveFromRepertoire,
                        id, selection ?? {spellId})
                onSelectRepertoireSpellRequested: (id, selection) =>
                    localSheet.controller.spellCommand(SheetController.SelectRepertoire, id, selection)
            }
            GrantedSpellsPanel {
                width: parent.width
                grantedSpells: localSheet.controller.grantedSpells.granted ?? []
                spellNames: localSheet.controller.spellCatalogData.names ?? ({})
                onRefillRequested: id => localSheet.controller.spellCommand(SheetController.RefillGranted, id, {})
                onCastGrantedSpellRequested: id => localSheet.controller.spellCommand(SheetController.ConsumeGranted, id, {})
            }
            Label {
                width: parent.width
                readonly property bool exportFailed: localSheet.controller.lastCast.exportFailed ?? false
                visible: exportFailed || Object.keys(localSheet.controller.lastCast.lastCast ?? {}).length > 0
                wrapMode: Text.Wrap
                text: exportFailed
                    ? qsTr("Incantesimo lanciato. Non è stato possibile calcolare i bersagli o gli effetti; le risorse spese non vengono restituite.")
                    : [qsTr("Incantesimo lanciato."), spellsPanel.casterLevelText(localSheet.controller.lastCast.lastCast), spellsPanel.saveText(localSheet.controller.lastCast.lastCast?.savingThrow),
                        spellsPanel.concentrationText(localSheet.controller.lastCast.lastCast?.concentration),
                        spellsPanel.spellPenetrationText(localSheet.controller.lastCast.lastCast?.spellPenetration)].filter(Boolean).join(" ")
            }
        }
    }
    featsTabPage: Component {
        Column {
            spacing: 8
            Label {
                width: parent.width
                visible: text.length > 0
                text: localSheet.controller.errorMessage
                color: "#a13c2a"
                wrapMode: Text.Wrap
            }
            TalentsTab {
                width: parent.width
                reminders: localSheet.controller.reminders.reminders
                tabForChoice: type => localSheet.tabForChoice(type)
                onOpenChoiceRequested: type => localSheet.openChoiceTab(type)
                languagesPage: Component {
                    Column {
                        property alias prominentHeading: languagesPanel.prominentHeading
                        spacing: 12
                        LanguagesPanel {
                            id: languagesPanel
                            width: parent.width
                            languages: localSheet.controller.languages.languages
                            languageNames: ({common: qsTr("Comune"), elven: qsTr("Elfico"), draconic: qsTr("Draconico"),
                                dwarven: qsTr("Nanico"), orc: qsTr("Orchesco"), sylvan: qsTr("Silvano"),
                                halfling: qsTr("Halfling"), gnome: qsTr("Gnomesco"), goblin: qsTr("Goblin"),
                                giant: qsTr("Gigante"), celestial: qsTr("Celestiale"), infernal: qsTr("Infernale"),
                                abyssal: qsTr("Abissale"), undercommon: qsTr("Sottocomune")})
                            extraLanguageIds: (languages?.options ?? []).reduce((ids, entry) => ids.concat(entry.languageIds), [])
                            onAddRequested: (id, origin) => localSheet.controller.addLanguage(id, origin)
                            onGrantRequested: id => localSheet.controller.addLanguage(id, LanguagesPanel.Extra)
                            onCustomGrantRequested: name => localSheet.controller.addLanguage(name, LanguagesPanel.Extra)
                            onCustomLearnRequested: name => localSheet.controller.addLanguage(name, LanguagesPanel.CustomLinguistics)
                            onRemoveRequested: id => localSheet.controller.removeLanguage(id)
                        }
                        SensesPanel {
                            width: parent.width
                            senses: localSheet.controller.senses.senses ?? []
                        }
                    }
                }
                featsPage: Component {
                    FeatsPanel {
                        id: liveFeats
                        feats: localSheet.controller.feats.feats

                        function openCatalog(slotId) {
                            picker.slotId = slotId;
                            picker.extra = !slotId;
                            picker.acquisitionLabel = slotId
                                ? (feats?.slots ?? []).find(slot => slot.id === slotId)?.source ?? ""
                                : qsTr("Talento extra · senza slot né prerequisiti");
                            picker.catalog = localSheet.controller.featCatalog(slotId);
                            picker.open();
                        }
                        function chooseFeat(slotId, featId) {
                            const feat = localSheet.controller.featDetail(featId, slotId);
                            if (!feat.id) return;
                            if (!feat.choices.length) {
                                localSheet.controller.selectFeat(slotId, featId, {});
                                return;
                            }
                            choiceDialog.slotId = slotId;
                            choiceDialog.feat = feat;
                            choiceDialog.draft = ({});
                            choiceDialog.open();
                        }

                        onSelectRequested: id => openCatalog(id)
                        onExtraRequested: openCatalog("")
                        onRemoveRequested: id => localSheet.controller.removeFeat(id, false)
                        onRemoveExtraSlotRequested: id => localSheet.controller.removeFeat(id, true)

                        FeatCatalogPanel {
                            id: picker
                            catalog: []
                            onAddRequested: (slotId, featId) => liveFeats.chooseFeat(slotId, featId)
                            onExtraRequested: featId => liveFeats.chooseFeat("", featId)
                        }
                        Dialog {
                            id: choiceDialog
                            parent: Overlay.overlay
                            anchors.centerIn: parent
                            modal: true
                            title: feat?.name ?? qsTr("Scelte del talento")
                            width: Math.min(520, (parent?.width ?? localSheet.width) - 24)
                            property string slotId: ""
                            property var feat: null
                            property var draft: ({})
                            readonly property bool complete: !!feat && feat.choices.every(choice =>
                                (draft[choice.id]?.length ?? 0) === choice.selectionCount)
                            function toggle(choiceId, optionId) {
                                const current = draft[choiceId] ?? [];
                                const selected = current.includes(optionId)
                                    ? current.filter(id => id !== optionId) : current.concat(optionId);
                                draft = Object.assign({}, draft, {[choiceId]: selected});
                            }
                            footer: DialogButtonBox {
                                Button { text: qsTr("Annulla"); onClicked: choiceDialog.reject() }
                                Button {
                                    text: qsTr("Conferma")
                                    enabled: choiceDialog.complete
                                    onClicked: choiceDialog.accept()
                                }
                            }
                            onAccepted: localSheet.controller.selectFeat(slotId, feat.id, draft)
                            contentItem: ScrollView {
                                id: featChoicesScroll
                                contentWidth: availableWidth
                                implicitHeight: Math.min(410, choiceGroups.implicitHeight)
                                clip: true
                                Column {
                                    id: choiceGroups
                                    width: featChoicesScroll.availableWidth
                                    spacing: 12
                                    Repeater {
                                        model: choiceDialog.feat?.choices ?? []
                                        delegate: Column {
                                            id: choiceGroup
                                            required property var modelData
                                            width: choiceGroups.width
                                            readonly property var selected: choiceDialog.draft[modelData.id] ?? []
                                            Label {
                                                width: parent.width
                                                text: qsTr("%1 (%2/%3)").arg(choiceGroup.modelData.prompt)
                                                    .arg(choiceGroup.selected.length).arg(choiceGroup.modelData.selectionCount)
                                                font.bold: true
                                                textFormat: Text.PlainText
                                                wrapMode: Text.Wrap
                                            }
                                            Label {
                                                visible: choiceGroup.modelData.options.length === 0
                                                text: qsTr("Nessuna opzione disponibile per questo talento.")
                                            }
                                            Repeater {
                                                model: choiceGroup.modelData.options
                                                delegate: CheckBox {
                                                    required property var modelData
                                                    text: modelData.name
                                                    checked: choiceGroup.selected.includes(modelData.id)
                                                    enabled: checked || choiceGroup.selected.length < choiceGroup.modelData.selectionCount
                                                    onClicked: choiceDialog.toggle(choiceGroup.modelData.id, modelData.id)
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    classesTabPage: Component {
        Column {
            id: classesPage
            readonly property var classCatalog: localSheet.controller.classCatalog()
            spacing: 8
            Label {
                width: parent.width
                visible: text.length > 0
                text: localSheet.controller.errorMessage
                color: "#a13c2a"
                wrapMode: Text.Wrap
            }
            ClassesPanel {
                width: parent.width
                classes: localSheet.controller.classes
                catalog: classesPage.classCatalog
                loadArchetypes: type => localSheet.controller.archetypeCatalog(type)
                loadArchetypeDescription: id => localSheet.controller.archetypeDescription(id)
                onAddLevelRequested: type => localSheet.controller.addClassLevel(type)
                onRemoveLevelRequested: type => localSheet.controller.removeClassLevel(type)
                onFavoredClassRequested: (type, favored) => localSheet.controller.setFavoredClass(type, favored)
                onHitDieResultRequested: (type, level, result) => localSheet.controller.setClassHitDieResult(type, level, result)
                onFavoredBonusRequested: (type, level, optionId) => localSheet.controller.selectFavoredClassBonus(type, level, optionId)
                onAddArchetypeRequested: (type, id) => localSheet.controller.setClassArchetype(type, id, true)
                onRemoveArchetypeRequested: (type, id) => localSheet.controller.setClassArchetype(type, id, false)
                onSelectOptionRequested: (type, acquisitionId, choiceId, optionId) =>
                    localSheet.controller.setClassOption(type, acquisitionId, choiceId, optionId, true)
                onUnselectOptionRequested: (type, acquisitionId, choiceId, optionId) =>
                    localSheet.controller.setClassOption(type, acquisitionId, choiceId, optionId, false)
            }
        }
    }
    raceTabPage: Component {
        Column {
            spacing: 8
            Label {
                width: parent.width
                visible: text.length > 0
                text: localSheet.controller.errorMessage
                color: "#a13c2a"
                wrapMode: Text.Wrap
            }
            RacePanel {
                width: parent.width
                classificationLabels: CatalogSchema.valueLabels
                race: localSheet.controller.race
                catalog: localSheet.controller.raceCatalog()
                alternateFeatures: race.alternateFeatures ?? []
                onSetRaceRequested: id => localSheet.controller.setRace(id)
                onSelectAlternateTraitRequested: id => localSheet.controller.selectAlternateRacialTrait(id)
                onRemoveAlternateTraitRequested: id => localSheet.controller.removeAlternateRacialTrait(id)
                onChangeChoiceRequested: (elementId, choiceId, optionIds) =>
                    localSheet.controller.setRacialChoice(elementId, choiceId, optionIds)
            }
        }
    }
    inventoryTabPage: Component {
        Column {
            spacing: 8

            Label {
                width: parent.width
                visible: text.length > 0
                text: localSheet.controller.errorMessage
                color: "#a13c2a"
                wrapMode: Text.Wrap
            }

            InventoryPanel {
                width: parent.width
                inventory: Object.assign({}, localSheet.controller.inventoryItems,
                    localSheet.controller.inventoryContainers, localSheet.controller.inventoryEquipment)
                encumbrance: localSheet.controller.encumbrance.encumbrance
                encumbranceBelowItems: true
                equipmentFooter: Component {
                    MoneyPanel {
                        money: localSheet.controller.inventoryMoney.money
                        containers: localSheet.controller.inventoryContainers.containers ?? []
                        onAddMoneyRequested: (denomination, quantity, containerId) =>
                            localSheet.controller.changeMoney(denomination, quantity, containerId)
                        onConvertMoneyRequested: (from, to, cost, proceeds, sourceId, destinationId) =>
                            localSheet.controller.convertMoney(from, to, cost, proceeds, sourceId, destinationId)
                    }
                }
                onAddContainerRequested: definition => localSheet.controller.addContainer(definition)
                onAddCatalogItemRequested: {
                    catalogPicker.entries = localSheet.controller.itemCatalog()
                    catalogPicker.open()
                }
                onAddCustomItemRequested: definition => localSheet.controller.addCustomItem(definition)
                onMoveItemRequested: (id, containerId) => localSheet.controller.moveItem(id, containerId)
                onItemQuantityChangeRequested: (id, quantity) => localSheet.controller.setItemQuantity(id, quantity)
                onRemoveItemRequested: id => localSheet.controller.removeItem(id)
                onMergeCoinStacksRequested: (sourceId, targetId) => localSheet.controller.mergeCoinStacks(sourceId, targetId)
                onSplitCoinStackRequested: (id, quantity) => localSheet.controller.splitCoinStack(id, quantity)
                onRestoreItemUsagePoolRequested: (id, poolId, amount) => localSheet.controller.restoreItemUsagePool(id, poolId, amount)
                onRefillItemUsagePoolRequested: (id, poolId) => localSheet.controller.refillItemUsagePool(id, poolId)
                onReorderItemRequested: (id, beforeId) => localSheet.controller.reorderItem(id, beforeId)
                onMoveAndReorderItemRequested: (id, containerId, beforeId) =>
                    localSheet.controller.moveAndReorderItem(id, containerId, beforeId)
                onEquipItemRequested: (id, replacedId) => localSheet.controller.equipItem(id, replacedId)
                onUnequipItemRequested: (id, containerId) => localSheet.controller.unequipItem(id, containerId)
            }

            Dialog {
                id: catalogPicker
                parent: Overlay.overlay
                anchors.centerIn: parent
                title: qsTr("Catalogo degli oggetti")
                modal: true
                width: Math.min(450, (parent?.width ?? localSheet.width) - 24)
                height: Math.min(480, (parent?.height ?? localSheet.height) - 24)
                standardButtons: Dialog.Close
                property var entries: []
                onOpened: {
                    itemSearch.clear()
                    itemSearch.forceActiveFocus()
                }

                contentItem: ColumnLayout {
                    TextField {
                        id: itemSearch
                        Layout.fillWidth: true
                        placeholderText: qsTr("Cerca un oggetto")
                    }
                    Label {
                        visible: catalogResults.count === 0
                        text: qsTr("Nessun oggetto trovato.")
                    }
                    ListView {
                        id: catalogResults
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        model: catalogPicker.entries.filter(entry => entry.name.toLocaleLowerCase()
                            .includes(itemSearch.text.trim().toLocaleLowerCase()))
                        delegate: ItemDelegate {
                            required property var modelData
                            width: catalogResults.width
                            text: modelData.name
                            onClicked: {
                                localSheet.controller.addCatalogItem(modelData.id)
                                catalogPicker.close()
                            }
                        }
                        ScrollBar.vertical: ScrollBar {}
                    }
                }
            }
        }
    }
    identityErrorMessage: localSheet.controller.errorMessage
    notes: localSheet.controller.notes
    onIdentityFieldChangeRequested: (field, value) => localSheet.controller.setIdentityField(field, value)
    onNotesChangeRequested: notes => localSheet.controller.setNotes(notes)
    hitPointEditingEnabled: writable
    statisticsEditingEnabled: writable
    onAbilityBaseChangeRequested: (type, value) => localSheet.controller.setAbilityBaseValue(type, value)
    onSkillRanksChangeRequested: (resourceName, ranks) => localSheet.controller.setSkillRanks(resourceName, ranks)
    onSkillSpecializationAddRequested: (type, name) => localSheet.controller.addSkillSpecialization(type, name)
    onSkillSpecializationRemoveRequested: (type, specializationId) => localSheet.controller.removeSkillSpecialization(type, specializationId)
    onClassSkillChangeRequested: (type, enabled) => localSheet.controller.setCustomClassSkill(type, enabled)
    onTemporaryAddRequested: (source, amount) => localSheet.controller.addTemporaryHitPoints(source, amount)
    onTemporaryRemoveRequested: source => localSheet.controller.removeTemporaryHitPoints(source)
    onDamageRequested: (amount, nonLethal) => localSheet.controller.damage(amount, nonLethal)
    onHealRequested: amount => localSheet.controller.heal(amount)
    onAttackRoutineAddRequested: routineId => localSheet.controller.addAttackRoutine(routineId)
    onAttackRoutineRemoveRequested: attackId => localSheet.controller.removeAttackRoutine(attackId)
    onAttackRoutineRenameRequested: (attackId, name) => localSheet.controller.renameAttackRoutine(attackId, name)
    onAttackRoutineReorderRequested: (attackId, beforeAttackId) => localSheet.controller.reorderAttackRoutine(attackId, beforeAttackId)
    onAttackStrikeAssignRequested: (attackId, slotId, strikeGrantId) => localSheet.controller.assignAttackStrike(attackId, slotId, strikeGrantId)
}
