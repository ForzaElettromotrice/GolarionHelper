# Dizionario delle strutture del modulo

[Manuale](README.md) · [Effetti](indice-effetti.md) · [Vocabolario](vocabolario.md)

Ogni titolo è una struttura: non inserire il nome della struttura come chiave supplementare. Un elenco diventa un array JSON, una mappa un oggetto con chiavi dinamiche. `list.list` indica un elenco di elenchi. I tipi qui descrivono i controlli dell’editor: la presenza di un campo non implica che sia obbligatorio per ogni variante. Per i casi ammessi e i campi alternativi leggi [le sette categorie](definizioni.md). Se il campo è opzionale, omettilo invece di scrivere una stringa vuota.

### feat

Per una procedura con prerequisiti, opzioni e comportamento alla revoca vedi [Talenti](definizioni.md#5-talenti-accesso-attivazione-scelte). I nomi delle strutture di questo capitolo sono nomi di **moduli**, non necessariamente tipi da scrivere in JSON.

| Campo JSON | Significato nel modulo | Valore |
| --- | --- | --- |
| `name` | Nome | testo |
| `id` | Identificativo | testo |
| `description` | Descrizione | testo libero |
| `types` | Tipi | elenco di [featType](vocabolario.md#feattype) |
| `repeatability` | Ripetibilità | [repeatability](vocabolario.md#repeatability) |
| `requirements` | Prerequisiti | elenco di [requirement](#requirement) |
| `effects` | Effetti | elenco di [effetto](indice-effetti.md) |
| `choices` | Scelte | elenco di [choice](#choice) |

### requirement

| Campo JSON | Significato nel modulo | Valore |
| --- | --- | --- |
| `description` | Descrizione | testo libero |
| `expression` | Formula | testo |
| `feat` | Talento richiesto | [dependency](#dependency) |

### dependency

| Campo JSON | Significato nel modulo | Valore |
| --- | --- | --- |
| `id` | Identificativo | `featId` |
| `matchingChoices` | Corrispondenze tra scelte | mappa ID → testo |

### choice

| Campo JSON | Significato nel modulo | Valore |
| --- | --- | --- |
| `id` | Identificativo | testo |
| `prompt` | Domanda | testo |
| `selectionCount` | Numero di opzioni da scegliere | numero intero |
| `options` | Opzioni | elenco di [option](#option) |

### option

| Campo JSON | Significato nel modulo | Valore |
| --- | --- | --- |
| `name` | Nome | testo |
| `id` | Identificativo | testo |
| `requirements` | Prerequisiti | elenco di [requirement](#requirement) |
| `effects` | Effetti | elenco di [effetto](indice-effetti.md) |

### featFilter

| Campo JSON | Significato nel modulo | Valore |
| --- | --- | --- |
| `kind` | Criterio | [filterKind](vocabolario.md#filterkind) |
| `featType` | Tipo di talento | [featType](vocabolario.md#feattype) |
| `featIds` | Talenti | elenco di `featId` |
| `allowedOptions` | Opzioni ammesse | mappa ID → mappa ID → elenco di testo |

### ruleRequirement

| Campo JSON | Significato nel modulo | Valore |
| --- | --- | --- |
| `expression` | Formula | testo |
| `failureReason` | Motivo del mancato requisito | testo |

### movementSelector

| Campo JSON | Significato nel modulo | Valore |
| --- | --- | --- |
| `movementType` | Tipo di movimento | [movementType](vocabolario.md#movementtype) |
| `grantId` | Concessione | testo |
| `affectedByArmorOnly` | Solo movimenti influenzati dall’armatura | vero/falso |
| `affectedByLoadOnly` | Solo movimenti influenzati dal carico | vero/falso |

### defenseSelector

| Campo JSON | Significato nel modulo | Valore |
| --- | --- | --- |
| `grantId` | Concessione | testo |
| `anyTags` | Una di queste etichette | elenco di testo |
| `excludedGrantIds` | Concessioni escluse | elenco di testo |

### energySelector

| Campo JSON | Significato nel modulo | Valore |
| --- | --- | --- |
| `grantId` | Concessione | testo |
| `energy` | Energia | [energy](vocabolario.md#energy) |
| `anyTags` | Una di queste etichette | elenco di testo |
| `excludedGrantIds` | Concessioni escluse | elenco di testo |

### actionSelector

| Campo JSON | Significato nel modulo | Valore |
| --- | --- | --- |
| `actionId` | Azione | testo |
| `categoryId` | Gruppo | testo |
| `cost` | Costo | [cost](vocabolario.md#cost) |
| `requiredTags` | Etichette richieste | elenco di testo |

### strikeSelector

| Campo JSON | Significato nel modulo | Valore |
| --- | --- | --- |
| `allowedModes` | Modalità ammesse | elenco di [attackMode](vocabolario.md#attackmode) |
| `requiredTags` | Etichette richieste | elenco di [attackTag](vocabolario.md#attacktag) |
| `forbiddenTags` | Etichette vietate | elenco di [attackTag](vocabolario.md#attacktag) |
| `allowedGrantIds` | Concessioni ammesse | elenco di testo |

### dice

| Campo JSON | Significato nel modulo | Valore |
| --- | --- | --- |
| `diceCount` | Numero di dadi | numero intero |
| `dieSize` | Facce del dado | numero intero |

### damageComponent

| Campo JSON | Significato nel modulo | Valore |
| --- | --- | --- |
| `id` | Identificativo | testo |
| `role` | Ruolo | [role](vocabolario.md#role) |
| `dice` | Dadi | [dice](#dice) |
| `types` | Tipi | elenco di [damageType](vocabolario.md#damagetype) |
| `typeMode` | Combinazione dei tipi | [typeMode](vocabolario.md#typemode) |
| `criticalRule` | Regola del critico | [criticalRule](vocabolario.md#criticalrule) |
| `traits` | Tratti | elenco di [damageTrait](vocabolario.md#damagetrait) |

### reach

| Campo JSON | Significato nel modulo | Valore |
| --- | --- | --- |
| `minimumUnits` | Distanza minima in unità | numero intero |
| `maximumUnits` | Distanza massima in unità | numero intero |

### range

| Campo JSON | Significato nel modulo | Valore |
| --- | --- | --- |
| `incrementUnits` | Incremento di gittata in unità | numero intero |
| `maximumIncrements` | Numero massimo di incrementi | numero intero |
| `penaltyPerAdditionalIncrement` | Penalità per incremento aggiuntivo | numero intero |

### routineSlot

| Campo JSON | Significato nel modulo | Valore |
| --- | --- | --- |
| `id` | Identificativo | testo |
| `name` | Nome | testo |
| `selector` | Criteri di applicazione | [strikeSelector](#strikeselector) |
| `selectionMode` | Modalità di selezione | [selectionMode](vocabolario.md#selectionmode) |
| `strikeUsage` | Uso dell’attacco | [strikeUsage](vocabolario.md#strikeusage) |
| `baseAttackBonusAdjustmentExpression` | Formula di modifica del BAB | testo |
| `assignmentRequired` | Assegnazione obbligatoria | vero/falso |
| `progressions` | Progressioni | elenco di [progression](#progression) |
| `damageAbilityRule` | Caratteristica ai danni | [damageAbilityRule](vocabolario.md#damageabilityrule) |
| `handUsage` | Impugnatura | [handUsage](vocabolario.md#handusage) |
| `handRole` | Mano | [handRole](vocabolario.md#handrole) |

### progression

| Campo JSON | Significato nel modulo | Valore |
| --- | --- | --- |
| `kind` | Criterio | [progressionKind](vocabolario.md#progressionkind) |
| `countExpression` | Formula del numero di attacchi | testo |
| `attackBonusAdjustmentExpression` | Formula del bonus di attacco | testo |

### assignment

| Campo JSON | Significato nel modulo | Valore |
| --- | --- | --- |
| `slotId` | Slot | testo |
| `strikeGrantId` | Attacco concesso | testo |
| `requiredTag` | Etichetta richiesta | [attackTag](vocabolario.md#attacktag) |
| `weaponWeight` | Categoria di peso dell’arma | [weaponWeight](vocabolario.md#weaponweight) |
| `purpose` | Ambito | [purpose](vocabolario.md#purpose) |

### spellCapacity

| Campo JSON | Significato nel modulo | Valore |
| --- | --- | --- |
| `level` | Livello | numero intero |
| `capacity` | Capacità | numero intero |

### spellReplacement

| Campo JSON | Significato nel modulo | Valore |
| --- | --- | --- |
| `spellId` | Incantesimo | `spellId` |
| `level` | Livello | numero intero |

### spellFilter

| Campo JSON | Significato nel modulo | Valore |
| --- | --- | --- |
| `spellIds` | Incantesimi | elenco di `spellId` |
| `schools` | Scuole | elenco di [school](vocabolario.md#school) |

### spellUsage

| Campo JSON | Significato nel modulo | Valore |
| --- | --- | --- |
| `type` | Tipo | [usageKind](vocabolario.md#usagekind) |
| `capacity` | Capacità | numero intero |
| `poolId` | Riserva di utilizzi | testo |
| `cost` | Costo | numero intero |

### race

| Campo JSON | Significato nel modulo | Valore |
| --- | --- | --- |
| `name` | Nome | testo |
| `id` | Identificativo | testo |
| `qualities` | Qualità razziali | elenco di [racialElement](#racialelement) |
| `standardFeatures` | Tratti razziali standard | elenco di [racialElement](#racialelement) |
| `alternateFeatures` | Tratti razziali alternativi | elenco di [alternateElement](#alternateelement) |

### racialElement

| Campo JSON | Significato nel modulo | Valore |
| --- | --- | --- |
| `name` | Nome | testo |
| `id` | Identificativo | testo |
| `description` | Descrizione | testo libero |
| `effects` | Effetti | elenco di [effetto](indice-effetti.md) |
| `choices` | Scelte | elenco di [racialChoice](#racialchoice) |
| `enhancement` | Potenziamento attivabile | [racialEnhancement](#racialenhancement) |

### alternateElement

| Campo JSON | Significato nel modulo | Valore |
| --- | --- | --- |
| `name` | Nome | testo |
| `id` | Identificativo | testo |
| `description` | Descrizione | testo libero |
| `effects` | Effetti | elenco di [effetto](indice-effetti.md) |
| `choices` | Scelte | elenco di [racialChoice](#racialchoice) |
| `enhancement` | Potenziamento attivabile | [racialEnhancement](#racialenhancement) |
| `replaces` | Sostituisce | elenco di `baselineId` |

### racialChoice

| Campo JSON | Significato nel modulo | Valore |
| --- | --- | --- |
| `id` | Identificativo | testo |
| `prompt` | Domanda | testo |
| `selectionCount` | Numero di opzioni da scegliere | numero intero |
| `blocksAdvancement` | Richiede una scelta per avanzare | vero/falso |
| `options` | Opzioni | elenco di [racialOption](#racialoption) |

### racialOption

| Campo JSON | Significato nel modulo | Valore |
| --- | --- | --- |
| `name` | Nome | testo |
| `id` | Identificativo | testo |
| `effects` | Effetti | elenco di [effetto](indice-effetti.md) |

### racialEnhancement

| Campo JSON | Significato nel modulo | Valore |
| --- | --- | --- |
| `name` | Nome | testo |
| `startsInactive` | Inizialmente disattivato | vero/falso, predefinito falso |
| `effects` | Effetti | elenco di [effetto](indice-effetti.md) |

### abilityEnhancement

| Campo JSON | Significato nel modulo | Valore |
| --- | --- | --- |
| `name` | Nome | testo |
| `effects` | Effetti | elenco di [effetto](indice-effetti.md) |

### class

| Campo JSON | Significato nel modulo | Valore |
| --- | --- | --- |
| `name` | Nome | testo |
| `type` | Tipo | testo |
| `description` | Descrizione | testo libero |
| `hitDie` | Dado Vita | numero intero |
| `skillRanksPerLevel` | Gradi di abilità per livello | numero intero |
| `classSkills` | Abilità di classe | elenco di `skill` |
| `progression` | Progressione | elenco di [classLevel](#classlevel) |
| `features` | Privilegi di classe | elenco di [classFeature](#classfeature) |
| `bindings` | Scelte assegnate ai privilegi | elenco di [binding](#binding) |

### classLevel

| Campo JSON | Significato nel modulo | Valore |
| --- | --- | --- |
| `level` | Livello | numero intero |
| `baseAttackBonus` | Bonus di attacco base | numero intero |
| `baseSavingThrows` | Tiri salvezza base | [baseSaves](#basesaves) |

### baseSaves

| Campo JSON | Significato nel modulo | Valore |
| --- | --- | --- |
| `fortitude` | Tempra | numero intero |
| `reflex` | Riflessi | numero intero |
| `will` | Volontà | numero intero |

### classFeature

| Campo JSON | Significato nel modulo | Valore |
| --- | --- | --- |
| `name` | Nome | testo |
| `id` | Identificativo | testo |
| `description` | Descrizione | testo libero |
| `progression` | Progressione | elenco di [acquisition](#acquisition) |

### acquisition

| Campo JSON | Significato nel modulo | Valore |
| --- | --- | --- |
| `id` | Identificativo | testo |
| `level` | Livello | numero intero |
| `replaces` | Sostituisce | elenco di testo |
| `effects` | Effetti | elenco di [effetto](indice-effetti.md) |
| `enhancement` | Potenziamento attivabile | [abilityEnhancement](#abilityenhancement) |
| `choices` | Scelte | elenco di [classChoice](#classchoice) |

### classChoice

| Campo JSON | Significato nel modulo | Valore |
| --- | --- | --- |
| `id` | Identificativo | testo |
| `prompt` | Domanda | testo |
| `selectionCount` | Numero di opzioni da scegliere | numero intero |
| `blocksAdvancement` | Richiede una scelta per avanzare | vero/falso |
| `options` | Opzioni | elenco di [classOption](#classoption) |

### classOption

| Campo JSON | Significato nel modulo | Valore |
| --- | --- | --- |
| `name` | Nome | testo |
| `id` | Identificativo | testo |
| `description` | Descrizione | testo libero |
| `progression` | Progressione | elenco di [acquisition](#acquisition) |

### archetype

| Campo JSON | Significato nel modulo | Valore |
| --- | --- | --- |
| `name` | Nome | testo |
| `id` | Identificativo | testo |
| `classType` | Classe di appartenenza | `ownerClass` |
| `description` | Descrizione | testo libero |
| `affectedFeatures` | Privilegi modificati | elenco di [featureChange](#featurechange) |
| `removedFeatureIds` | Privilegi rimossi | elenco di `featureId` |
| `removedAcquisitionIds` | Acquisizioni rimosse | elenco di `acquisitionId` |
| `addedFeatures` | Privilegi aggiunti | elenco di [classFeature](#classfeature) |

### featureChange

| Campo JSON | Significato nel modulo | Valore |
| --- | --- | --- |
| `featureId` | Privilegio di classe | `featureId` |
| `type` | Tipo | [featureChangeType](vocabolario.md#featurechangetype) |

### binding

| Campo JSON | Significato nel modulo | Valore |
| --- | --- | --- |
| `id` | Identificativo | testo |
| `classType` | Classe di appartenenza | `ownerClass` |
| `featureId` | Privilegio di classe | `featureId` |
| `acquisitionIds` | Acquisizioni interessate | elenco di `acquisitionId` |
| `retainEarlierAcquisitions` | Mantieni le acquisizioni precedenti | vero/falso |
| `choice` | Scelta | [sharedChoice](#sharedchoice) |

### optionSet

| Campo JSON | Significato nel modulo | Valore |
| --- | --- | --- |
| `name` | Nome | testo |
| `id` | Identificativo | testo |
| `description` | Descrizione | testo libero |
| `options` | Opzioni | elenco di [sharedOption](#sharedoption) |

### sharedChoice

| Campo JSON | Significato nel modulo | Valore |
| --- | --- | --- |
| `id` | Identificativo | testo |
| `prompt` | Domanda | testo |
| `selectionCount` | Numero di opzioni da scegliere | numero intero |
| `blocksAdvancement` | Richiede una scelta per avanzare | vero/falso |
| `optionSet` | Gruppo di opzioni condivise | `optionSetId` |
| `options` | Opzioni | elenco di [sharedOption](#sharedoption) |

### sharedOption

| Campo JSON | Significato nel modulo | Valore |
| --- | --- | --- |
| `name` | Nome | testo |
| `id` | Identificativo | testo |
| `description` | Descrizione | testo libero |
| `progression` | Progressione | elenco di [sharedAcquisition](#sharedacquisition) |

### sharedAcquisition

| Campo JSON | Significato nel modulo | Valore |
| --- | --- | --- |
| `id` | Identificativo | testo |
| `level` | Livello | numero intero |
| `replaces` | Sostituisce | elenco di testo |
| `effects` | Effetti | elenco di [effetto](indice-effetti.md) |
| `enhancement` | Potenziamento attivabile | [abilityEnhancement](#abilityenhancement) |
| `choices` | Scelte | elenco di [sharedChoice](#sharedchoice) |

### spell

| Campo JSON | Significato nel modulo | Valore |
| --- | --- | --- |
| `name` | Nome | testo |
| `id` | Identificativo | testo |
| `description` | Descrizione | testo libero |
| `school` | Scuola | [spellSchool](vocabolario.md#spellschool) |
| `subschool` | Sottoscuola | [spellSubschool](vocabolario.md#spellsubschool) |
| `descriptors` | Descrittori | elenco di [spellDescriptor](vocabolario.md#spelldescriptor) |
| `spellLevelByClass` | Livelli per classe | mappa ID → numero intero |
| `spellLevelByDomain` | Livelli per dominio e sottodominio | [domainLevels](#domainlevels) |
| `spellLevelByBloodline` | Livelli per stirpe | mappa ID → numero intero |
| `castingTimeCategory` | Tempo di lancio | [castingTimeCategory](vocabolario.md#castingtimecategory) |
| `castingTimeDescription` | Descrizione del tempo di lancio | testo libero |
| `components` | Componenti | elenco di [spellComponent](vocabolario.md#spellcomponent) |
| `materialComponentDescription` | Componente materiale | testo libero |
| `materialComponentCostInGoldPieces` | Costo della componente materiale (mo) | numero intero |
| `focusComponentDescription` | Focus | testo libero |
| `rangeType` | Categoria di raggio di azione | [rangeType](vocabolario.md#rangetype) |
| `rangeDescription` | Raggio di azione | testo libero |
| `target` | Bersaglio | testo |
| `effect` | Effetto | testo libero |
| `area` | Area | testo |
| `durationType` | Tipo di durata | [durationType](vocabolario.md#durationtype) |
| `durationDescription` | Durata | testo libero |
| `dismissible` | Interrompibile | vero/falso |
| `savingThrows` | Tiri salvezza | elenco di [spellSave](#spellsave) |
| `spellResistanceType` | Resistenza agli incantesimi | [spellResistanceType](vocabolario.md#spellresistancetype) |
| `spellResistanceDescription` | Descrizione della resistenza agli incantesimi | testo libero |
| `maxTargetsExpression` | Formula del numero massimo di bersagli | testo |
| `effects` | Effetti | elenco di [effetto](indice-effetti.md) |

### spellSave

| Campo JSON | Significato nel modulo | Valore |
| --- | --- | --- |
| `savingThrowType` | Tiro salvezza | [savingThrowType](vocabolario.md#savingthrowtype) |
| `effect` | Effetto | [spellSaveEffect](vocabolario.md#spellsaveeffect) |
| `description` | Descrizione | testo libero |

### domainLevels

| Campo JSON | Significato nel modulo | Valore |
| --- | --- | --- |
| `domain` | Domini | mappa ID → numero intero |
| `subdomain` | Sottodomini | mappa ID → numero intero |

### item

| Campo JSON | Significato nel modulo | Valore |
| --- | --- | --- |
| `name` | Nome | testo |
| `id` | Identificativo | testo |
| `description` | Descrizione | testo libero |
| `weightGrams` | Peso (g) | numero intero |
| `volumeMilliliters` | Volume (ml) | numero intero |
| `tags` | Etichette | elenco di testo |
| `coinDenomination` | Taglio della moneta | [coinDenomination](vocabolario.md#coindenomination) |
| `slot` | Slot di equipaggiamento | [equipmentSlot](vocabolario.md#equipmentslot) |
| `container` | Contenitore | [itemContainer](#itemcontainer) |
| `effects` | Effetti | elenco di effetto con `activation` |
| `choices` | Scelte | elenco di [itemChoice](#itemchoice) |
| `usagePools` | Riserve di utilizzi | elenco di [usagePool](#usagepool) |

### itemChoice

| Campo JSON | Significato nel modulo | Valore |
| --- | --- | --- |
| `id` | Identificativo | testo |
| `prompt` | Domanda | testo |
| `selectionCount` | Numero di opzioni da scegliere | numero intero |
| `options` | Opzioni | elenco di [itemOption](#itemoption) |

### itemOption

| Campo JSON | Significato nel modulo | Valore |
| --- | --- | --- |
| `name` | Nome | testo |
| `id` | Identificativo | testo |
| `effects` | Effetti | elenco di effetto con `activation` |

### usagePool

| Campo JSON | Significato nel modulo | Valore |
| --- | --- | --- |
| `id` | Identificativo | testo |
| `capacity` | Capacità | numero intero |

### itemContainer

| Campo JSON | Significato nel modulo | Valore |
| --- | --- | --- |
| `maximumContentsWeightGrams` | Peso massimo del contenuto (g) | numero intero |
| `maximumContentsVolumeMilliliters` | Volume massimo del contenuto (ml) | numero intero |
| `ignoresContentsWeight` | Ignora il peso del contenuto | vero/falso |
| `ignoresContentsVolume` | Ignora il volume del contenuto | vero/falso |
| `allowsPossessionEffects` | Consente gli effetti da possesso | vero/falso |
| `acceptedItems` | Oggetti ammessi | [itemSelector](#itemselector) |
| `quantityLimits` | Limiti di quantità | elenco di [quantityLimit](#quantitylimit) |

### itemSelector

| Campo JSON | Significato nel modulo | Valore |
| --- | --- | --- |
| `definitionIds` | Oggetti del catalogo | elenco di `itemId` |
| `tags` | Etichette | elenco di testo |

### quantityLimit

| Campo JSON | Significato nel modulo | Valore |
| --- | --- | --- |
| `maximumQuantity` | Quantità massima | numero intero |
| `selector` | Criteri di applicazione | [itemSelector](#itemselector) |
