.pragma library

var categories = [
    {kind:"race", name:"Razza", plural:"Razze", create:"Nuova razza", edit:"Modifica razza"},
    {kind:"class", name:"Classe", plural:"Classi", edit:"Modifica classe"},
    {kind:"feat", name:"Talento", plural:"Talenti", create:"Nuovo talento", edit:"Modifica talento"},
    {kind:"spell", name:"Incantesimo", plural:"Incantesimi", create:"Nuovo incantesimo", edit:"Modifica incantesimo"},
    {kind:"item", name:"Oggetto", plural:"Oggetti", create:"Nuovo oggetto", edit:"Modifica oggetto"},
    {kind:"archetype", name:"Archetipo", plural:"Archetipi", create:"Nuovo archetipo", edit:"Modifica archetipo"},
    {kind:"optionSet", name:"Gruppo di opzioni di classe", plural:"Gruppi di opzioni di classe", create:"Nuovo gruppo", edit:"Modifica gruppo"}
];

var racialFields = "name id description sourceName sourceDescription effects:list.effect choices:list.racialChoice enhancement:racialEnhancement";
var acquisitionFields = "id level replaces:list.text effects:list.effect enhancement:abilityEnhancement";
var choiceFields = "id prompt selectionCount blocksAdvancement:boolean";
var forms = {
    race: "name id description sourceDescription sources:list.text raceDetails:list.raceArticleEntry heritages:list.raceArticleEntry favoredClassDescriptions:list.raceArticleEntry qualities:list.racialElement standardFeatures:list.racialElement alternateFeatures:list.alternateElement",
    raceArticleEntry: "name description sourceName sourceDescription",
    racialElement: racialFields,
    alternateElement: racialFields + " replaces:list.baselineId replacementText sourceReplacementText",
    racialChoice: choiceFields + " options:list.racialOption",
    racialOption: "name id effects:list.effect",
    abilityEnhancement: "name effects:list.effect",
    racialEnhancement: "name startsInactive:boolean effects:list.effect",
    "class": "name type:text description hitDie:integer skillRanksPerLevel:integer classSkills:list.skill progression:list.classLevel features:list.classFeature bindings:list.binding",
    classLevel: "level baseAttackBonus:integer baseSavingThrows:baseSaves",
    baseSaves: "fortitude:integer reflex:integer will:integer",
    featureParameter: "name id baseExpression minimum:integer",
    classFeature: "name id description parameters:list.featureParameter progression:list.acquisition",
    acquisition: acquisitionFields + " choices:list.classChoice",
    classChoice: choiceFields + " trackOptionLevel:boolean options:list.classOption",
    classOption: "name id description progression:list.acquisition",
    archetype: "name id classType:ownerClass description affectedFeatures:list.featureChange removedFeatureIds:list.featureId removedAcquisitionIds:list.acquisitionId addedFeatures:list.classFeature",
    featureChange: "featureId:featureId type:featureChangeType",
    binding: "id classType:ownerClass featureId:featureId acquisitionIds:list.acquisitionId retainEarlierAcquisitions:boolean choice:sharedChoice",
    optionSet: "name id description options:list.sharedOption",
    sharedChoice: choiceFields + " trackOptionLevel:boolean optionSet:optionSetId options:list.sharedOption",
    sharedOption: "name id description sourceDescription progression:list.sharedAcquisition",
    sharedAcquisition: acquisitionFields + " choices:list.sharedChoice",
    spell: "name id description school:spellSchool subschool:spellSubschool descriptors:list.spellDescriptor spellLevelByClass:map.integer " +
        "spellLevelByDomain:domainLevels spellLevelByBloodline:map.integer castingTimeCategory castingTimeDescription:multiline components:list.spellComponent " +
        "materialComponentDescription:multiline materialComponentCostInGoldPieces:integer focusComponentDescription:multiline rangeType rangeDescription:multiline " +
        "target:text effect:multiline area durationType durationDescription:multiline dismissible:boolean savingThrows:list.spellSave " +
        "spellResistanceType spellResistanceDescription:multiline maxTargetsExpression effects:list.effect",
    spellSave: "savingThrowType effect:spellSaveEffect description",
    domainLevels: "domain:map.integer subdomain:map.integer",
    item: "name id description weightGrams:integer volumeMilliliters:integer tags:list.text coinDenomination slot:equipmentSlot container:itemContainer " +
        "effects:list.itemEffect choices:list.itemChoice usagePools:list.usagePool",
    itemChoice: "id prompt selectionCount options:list.itemOption",
    itemOption: "name id effects:list.itemEffect",
    usagePool: "id capacity",
    itemContainer: "maximumContentsWeightGrams:integer maximumContentsVolumeMilliliters:integer ignoresContentsWeight:boolean " +
        "ignoresContentsVolume:boolean allowsPossessionEffects:boolean acceptedItems:itemSelector quantityLimits:list.quantityLimit",
    itemSelector: "definitionIds:list.itemId tags:list.text",
    quantityLimit: "maximumQuantity:integer selector:itemSelector"
};

var enumValues = {
    featureChangeType: "alter replace",
    activation: "possessed equipped",
    coinDenomination: "copper silver gold platinum",
    equipmentSlot: "ring armor belt neck body headband hands eyes feet wrists shield shoulders head chest",
    spellSchool: "ABJURATION CONJURATION DIVINATION ENCHANTMENT EVOCATION ILLUSION NECROMANCY TRANSMUTATION UNIVERSAL VARIABLE",
    spellSubschool: "CALLING CHARM COMPULSION CREATION FIGMENT GLAMER HEALING PATTERN PHANTASM POLYMORPH SCRYING SHADOW SUMMONING TELEPORTATION",
    spellDescriptor: "ACID AIR CHAOTIC COLD CURSE DARKNESS DEATH DISEASE EARTH ELECTRICITY EMOTION EVIL FEAR FIRE FORCE GOOD LANGUAGE_DEPENDENT LAWFUL LIGHT MIND_AFFECTING PAIN POISON SHADOW SONIC WATER RUSE",
    castingTimeCategory: "SWIFT_ACTION IMMEDIATE_ACTION STANDARD_ACTION FULL_ROUND_ACTION ROUND MINUTE HOUR DAY SPECIAL",
    spellComponent: "VERBAL SOMATIC MATERIAL FOCUS DIVINE_FOCUS MATERIAL_OR_DIVINE_FOCUS FOCUS_OR_DIVINE_FOCUS VERBAL_OR_SOMATIC VERBAL_OR_FOCUS",
    rangeType: "PERSONAL TOUCH CLOSE MEDIUM LONG UNLIMITED OTHER",
    durationType: "INSTANTANEOUS PERMANENT CONCENTRATION ROUND MINUTE HOUR DAY OTHER",
    spellResistanceType: "YES NO SEE_TEXT",
    spellSaveEffect: "NEGATES PARTIAL HALF SEE_TEXT HARMLESS OBJECT DISBELIEF",
    spellDomain: "AIR ANIMAL ARTIFICE CHAOS CHARM COMMUNITY DARKNESS DEATH DESTRUCTION EARTH EVIL FIRE GLORY GOOD HEALING KNOWLEDGE LAW LIBERATION LUCK MADNESS MAGIC NOBILITY PLANT PROTECTION REPTILE REPOSE RUNE STRENGTH SUN TRAVEL TRICKERY WAR WATER WEATHER VOID",
    spellSubdomain: "AGATHION ALIENATION ANCESTORS ARCANE ARCHON ASH ASSASSINATION AZATA BLOOD CATASTROPHE CAVES CLOUDS COMMERCE CONSTRUCT CURSE DARK_TAPESTRY DAEMON DAY DECAY DEFENSE DEMON DEVIL DIVINE EXPLORATION FAMILY FATE FEATHER FEROCITY FUR GROWTH HEALING HEROISM HOME HONOR ICE INEVITABLES INTERDICTIONS ISOLATION LANGUAGE LEADERSHIP LIBERATION LIGHT LOSS LOYALTY LOVE LUST MARTYRDOM MEMORY METAL MOON NIGHT NIGHTMARE OCEANS PROTEAN PURITY RAGE RESOLUTION RESURRECTION REVOLUTION RIVERS SEASONS SMOKE SOULS STARS STORMS SUBTERFUGE TACTICS THEFT THOUGHT UNDEATH WHIMSY WIND",
    spellBloodline: "ABERRANT ABYSSAL ACCURSED AQUATIC ARCANE CELESTIAL DESTINED DRACONIC EARTH ELEMENTAL FEY IMPOSSIBLE INFERNAL MARID ONI PHOENIX PESTILENCE PROTEAN PSYCHIC SERPENTINE SHADOW STARSOUL STORMBORN UNDEAD VERMIN",
    spellClass: "BARBARIAN ADEPT BARD CLERIC DRUID FIGHTER ROGUE WIZARD MONK PALADIN RANGER SORCERER ALCHEMIST CAVALIER SUMMONER WITCH INQUISITOR MAGUS SHIFTER ORACLE GUNSLINGER VIGILANTE ANTIPALADIN NINJA SAMURAI ARCANIST BRAWLER HUNTER SWASHBUCKLER INVESTIGATOR BLOODRAGER SLAYER WARPRIEST SKALD SHAMAN KINETICIST MEDIUM MESMERIST OCCULTIST PSYCHIC SPIRITUALIST UNCHAINED_BARBARIAN UNCHAINED_SUMMONER UNCHAINED_ROGUE UNCHAINED_MONK",
    savingThrowType: "FORTITUDE REFLEX WILL",
};

var mapKeys = {spellLevelByClass:"spellClass", spellLevelByBloodline:"spellBloodline", domain:"spellDomain", subdomain:"spellSubdomain"};

var fieldLabels = {
    sourceName:"Nome originale", sourceDescription:"Descrizione originale", sources:"Fonti", raceDetails:"Approfondimenti", heritages:"Varianti e retaggi", favoredClassDescriptions:"Opzioni di classe preferita (testo)", replacementText:"Tratti sostituiti (testo)", sourceReplacementText:"Tratti sostituiti (originale)",
    qualities:"Qualità razziali", standardFeatures:"Tratti razziali standard", alternateFeatures:"Tratti razziali alternativi",
    startsInactive:"Inizialmente disattivato", enhancement:"Potenziamento attivabile", blocksAdvancement:"Richiede una scelta per avanzare",
    hitDie:"Dado Vita", skillRanksPerLevel:"Gradi di abilità per livello", classSkills:"Abilità di classe",
    baseAttackBonus:"Bonus di attacco base", baseSavingThrows:"Tiri salvezza base", fortitude:"Tempra", reflex:"Riflessi", will:"Volontà",
    features:"Privilegi di classe", bindings:"Scelte assegnate ai privilegi", classType:"Classe di appartenenza",
    trackOptionLevel:"Livello effettivo per opzione", effectiveLevelChoice:"ID della scelta di classe da potenziare", baseExpression:"Formula di base", minimum:"Valore minimo", parameters:"Parametri del privilegio", featureId:"Privilegio di classe", acquisitionIds:"Acquisizioni interessate", retainEarlierAcquisitions:"Mantieni le acquisizioni precedenti",
    choice:"Scelta", optionSet:"Gruppo di opzioni condivise", affectedFeatures:"Privilegi modificati",
    removedFeatureIds:"Privilegi rimossi", removedAcquisitionIds:"Acquisizioni rimosse", addedFeatures:"Privilegi aggiunti",
    subschool:"Sottoscuola", descriptors:"Descrittori", spellLevelByClass:"Livelli per classe", spellLevelByDomain:"Livelli per dominio e sottodominio",
    spellLevelByBloodline:"Livelli per stirpe", domain:"Domini", subdomain:"Sottodomini", castingTimeCategory:"Tempo di lancio",
    castingTimeDescription:"Descrizione del tempo di lancio", components:"Componenti", materialComponentDescription:"Componente materiale",
    materialComponentCostInGoldPieces:"Costo della componente materiale (mo)", focusComponentDescription:"Focus",
    rangeType:"Categoria di raggio di azione", rangeDescription:"Raggio di azione", effect:"Effetto", area:"Area", durationType:"Tipo di durata",
    durationDescription:"Durata", dismissible:"Interrompibile", savingThrows:"Tiri salvezza", savingThrowType:"Tiro salvezza",
    spellResistanceType:"Resistenza agli incantesimi", spellResistanceDescription:"Descrizione della resistenza agli incantesimi",
    maxTargetsExpression:"Formula del numero massimo di bersagli", weightGrams:"Peso (g)", volumeMilliliters:"Volume (ml)",
    coinDenomination:"Taglio della moneta", slot:"Slot di equipaggiamento", container:"Contenitore", usagePools:"Riserve di utilizzi",
    maximumContentsWeightGrams:"Peso massimo del contenuto (g)", maximumContentsVolumeMilliliters:"Volume massimo del contenuto (ml)",
    ignoresContentsWeight:"Ignora il peso del contenuto", ignoresContentsVolume:"Ignora il volume del contenuto",
    allowsPossessionEffects:"Consente gli effetti da possesso", acceptedItems:"Oggetti ammessi", quantityLimits:"Limiti di quantità",
    maximumQuantity:"Quantità massima", definitionIds:"Oggetti del catalogo", activation:"Quando è attivo"
};

var valueLabels = {
    effectiveLevel:"Livello effettivo",
    alter:"Modifica", replace:"Sostituisce", possessed:"In possesso", equipped:"Equipaggiato",
    copper:"Rame", gold:"Oro", platinum:"Platino", ring:"Anello", belt:"Cintura", neck:"Collo", body:"Corpo",
    headband:"Fascia", hands:"Mani", eyes:"Occhi", feet:"Piedi", wrists:"Polsi", shoulders:"Spalle", head:"Testa", chest:"Torace",
    VARIABLE:"Variabile", CALLING:"Richiamo", CHARM:"Charme", COMPULSION:"Compulsione", CREATION:"Creazione", FIGMENT:"Finzione",
    GLAMER:"Mascheramento", HEALING:"Guarigione", PATTERN:"Trama", PHANTASM:"Allucinazione", POLYMORPH:"Metamorfosi",
    SCRYING:"Scrutamento", SHADOW:"Ombra", SUMMONING:"Convocazione", TELEPORTATION:"Teletrasporto",
    SWIFT_ACTION:"Azione veloce", IMMEDIATE_ACTION:"Azione immediata", STANDARD_ACTION:"Azione standard", FULL_ROUND_ACTION:"Azione di round completo",
    ROUND:"Round", MINUTE:"Minuti", HOUR:"Ore", DAY:"Giorno", SPECIAL:"Speciale",
    VERBAL:"Verbale", SOMATIC:"Somatica", MATERIAL:"Materiale", FOCUS:"Focus", DIVINE_FOCUS:"Focus divino",
    MATERIAL_OR_DIVINE_FOCUS:"Materiale o focus divino", FOCUS_OR_DIVINE_FOCUS:"Focus o focus divino",
    VERBAL_OR_SOMATIC:"Verbale o somatica", VERBAL_OR_FOCUS:"Verbale o focus",
    PERSONAL:"Personale", TOUCH:"Contatto", CLOSE:"Vicino", MEDIUM:"Medio", LONG:"Lungo", UNLIMITED:"Illimitato", OTHER:"Altro",
    INSTANTANEOUS:"Istantanea", PERMANENT:"Permanente", CONCENTRATION:"Concentrazione", YES:"Sì", NO:"No", SEE_TEXT:"Vedi testo",
    NEGATES:"Nega", PARTIAL:"Parziale", HALF:"Dimezza", HARMLESS:"Innocuo", OBJECT:"Oggetto", DISBELIEF:"Dubitare",
    AIR:"Aria", CURSE:"Maledizione", DARKNESS:"Oscurità", DEATH:"Morte", DISEASE:"Malattia", EARTH:"Terra", EMOTION:"Emozione",
    FEAR:"Paura", LANGUAGE_DEPENDENT:"Dipendente dal linguaggio", LIGHT:"Luce", MIND_AFFECTING:"Influenza mentale", PAIN:"Dolore",
    POISON:"Veleno", WATER:"Acqua", RUSE:"Inganno", ANIMAL:"Animale", ARTIFICE:"Artificio", CHAOS:"Caos", COMMUNITY:"Comunità",
    DESTRUCTION:"Distruzione", GLORY:"Gloria", KNOWLEDGE:"Conoscenza", LAW:"Legge", LIBERATION:"Liberazione", LUCK:"Fortuna",
    MADNESS:"Follia", NOBILITY:"Nobiltà", PLANT:"Vegetale", PROTECTION:"Protezione", REPTILE:"Rettile", REPOSE:"Riposo", RUNE:"Rune",
    STRENGTH:"Forza", SUN:"Sole", TRAVEL:"Viaggio", TRICKERY:"Inganno", WAR:"Guerra", WEATHER:"Tempo atmosferico", VOID:"Vuoto",
    AGATHION:"Agathion", ALIENATION:"Alienazione", ANCESTORS:"Antenati", ARCANE:"Arcano", ARCHON:"Arconte", ASH:"Cenere",
    ASSASSINATION:"Assassinio", AZATA:"Azata", BLOOD:"Sangue", CATASTROPHE:"Catastrofe", CAVES:"Caverne", CLOUDS:"Nubi",
    COMMERCE:"Commercio", CONSTRUCT:"Costrutti", DARK_TAPESTRY:"Oscuro Arazzo", DAEMON:"Daemon", DECAY:"Decomposizione", DEFENSE:"Difesa",
    DEMON:"Demone", DEVIL:"Diavolo", DIVINE:"Divino", EXPLORATION:"Esplorazione", FAMILY:"Famiglia", FATE:"Fato", FEATHER:"Piume",
    FEROCITY:"Ferocia", FUR:"Pelliccia", GROWTH:"Crescita", HEROISM:"Eroismo", HOME:"Casa", HONOR:"Onore", ICE:"Ghiaccio",
    INEVITABLES:"Inevitabili", INTERDICTIONS:"Interdizioni", ISOLATION:"Isolamento", LANGUAGE:"Linguaggio", LEADERSHIP:"Comando",
    LOSS:"Perdita", LOYALTY:"Lealtà", LOVE:"Amore", LUST:"Lussuria", MARTYRDOM:"Martirio", MEMORY:"Memoria", METAL:"Metallo",
    MOON:"Luna", NIGHT:"Notte", NIGHTMARE:"Incubo", OCEANS:"Oceani", PROTEAN:"Protean", PURITY:"Purezza", RAGE:"Ira",
    RESOLUTION:"Risolutezza", RESURRECTION:"Resurrezione", REVOLUTION:"Rivoluzione", RIVERS:"Fiumi", SEASONS:"Stagioni",
    SMOKE:"Fumo", SOULS:"Anime", STARS:"Stelle", STORMS:"Tempeste", SUBTERFUGE:"Sotterfugio", TACTICS:"Tattica", THEFT:"Furto",
    THOUGHT:"Pensiero", UNDEATH:"Non morte", WHIMSY:"Capriccio", WIND:"Vento",
    ABERRANT:"Aberrante", ABYSSAL:"Abissale", ACCURSED:"Maledetta", AQUATIC:"Acquatica", CELESTIAL:"Celestiale", DESTINED:"Predestinata",
    DRACONIC:"Draconica", ELEMENTAL:"Elementale", FEY:"Fatata", IMPOSSIBLE:"Impossibile", INFERNAL:"Infernale", MARID:"Marid",
    ONI:"Oni", PHOENIX:"Fenice", PESTILENCE:"Pestilenza", PSYCHIC:"Psichica", SERPENTINE:"Serpentina", STARSOUL:"Stellare",
    STORMBORN:"Nata dalla tempesta", UNDEAD:"Non morta", VERMIN:"Parassiti"
};

function blank(kind, index) {
    switch (kind) {
    case "raceArticleEntry": return {name:"", description:""};
    case "race": return {id:"", name:"", description:"", qualities:[], standardFeatures:[], alternateFeatures:[]};
    case "spell": return {id:"", name:"", school:"ABJURATION", castingTimeCategory:"STANDARD_ACTION", castingTimeDescription:"",
        rangeType:"PERSONAL", rangeDescription:"", durationType:"INSTANTANEOUS", durationDescription:"",
        spellResistanceType:"NO", spellResistanceDescription:"", description:""};
    case "item": return {id:"", name:"", weightGrams:0, volumeMilliliters:0, tags:[]};
    case "archetype": return {id:"", classType:"", name:"", description:"", affectedFeatures:[], addedFeatures:[]};
    case "optionSet": return {id:"", name:"", description:"", options:[]};
    case "classLevel": return {level:index, baseAttackBonus:0, baseSavingThrows:{fortitude:0, reflex:0, will:0}};
    case "baseSaves": return {fortitude:0, reflex:0, will:0};
    case "racialElement": case "alternateElement": return {id:"feature" + index, name:"", description:""};
    case "featureParameter": return {id:"parameter" + index, name:"", baseExpression:"0"};
    case "classFeature": return {id:"feature" + index, name:"", description:"", progression:[]};
    case "acquisition": case "sharedAcquisition": return {id:"acquisition" + index, level:1};
    case "classChoice": case "racialChoice": case "itemChoice": return {id:"choice" + index, prompt:"", selectionCount:1, options:[]};
    case "sharedChoice": return {id:"choice" + index, prompt:"", selectionCount:1};
    case "classOption": case "sharedOption": return {id:"option" + index, name:"", description:"", progression:[]};
    case "racialOption": case "itemOption": return {id:"option" + index, name:"", effects:[]};
    case "binding": return {id:"binding" + index, acquisitionIds:[], choice:blank("sharedChoice", 1)};
    case "usagePool": return {id:"pool" + index, capacity:1};
    case "featureChange": return {featureId:"", type:"alter"};
    case "spellSave": return {savingThrowType:"WILL", effect:"NEGATES", description:""};
    case "racialEnhancement": case "abilityEnhancement": return {name:"", effects:[]};
    }
}
