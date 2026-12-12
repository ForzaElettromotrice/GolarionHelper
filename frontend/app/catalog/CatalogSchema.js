.pragma library
.import "CatalogDefinitions.js" as Definitions

// Field names are the catalog codec's keys. A suffix selects a control or a nested form.
var effects = {
    modifier: ["Modificatore", "resource:resource description modifierType bonusType expression condition skillRankBudget"],
    bonusTypeExclusion: ["Escludi un tipo di bonus", "bonusType"],
    reminder: ["Promemoria", "message"],
    contribution: ["Contributo", "resource:contributionResource expression"],
    featGrant: ["Talento concesso", "featId:featId"],
    featSlotGrant: ["Slot talento", "filter:featFilter minimumCharacterLevel"],
    featPrerequisiteAlternative: ["Prerequisito alternativo", "target expression filter:featFilter"],
    proficiencyGrant: ["Competenza", "weaponId weaponCategory armorCategory"],
    creatureTypeGrant: ["Tipo di creatura", "creatureType classificationScope"],
    creatureSubtypeGrant: ["Sottotipo di creatura", "creatureType creatureSubtype classificationScope"],
    senseGrant: ["Senso", "sense rangeUnits condition"],
    languageGrant: ["Lingua", "languageId"],
    languageOptions: ["Lingue selezionabili", "origin:languageOrigin languageIds:list.text"],
    skillRankGrant: ["Gradi di abilità", "skill expression specializationId"],
    classSkillGrant: ["Abilità di classe", "resource"],
    abilityReplacement: ["Sostituzione di caratteristica", "ability stage expression requirements:list.ruleRequirement"],
    skillAbilityReplacement: ["Caratteristica di un’abilità", "resource ability"],
    initiativeAbilityReplacement: ["Caratteristica dell’iniziativa", "ability"],
    savingThrowAbilityReplacement: ["Caratteristica di un tiro salvezza", "savingThrow ability"],
    combatManeuverAbilityReplacement: ["Caratteristica di una manovra", "resource ability"],
    combatManeuverDexteritySuppression: ["Soppressione della Destrezza alla DMC", ""],
    armorClassAbilityReplacement: ["Caratteristica della CA", "ability"],
    armorClassAbilitySuppression: ["Soppressione della caratteristica alla CA", "cause"],
    armorClassDexterityRetention: ["Mantenimento della Destrezza alla CA", "causes:list.retentionCause"],
    maximumDexterityLimit: ["Limite di Destrezza", "limitType expression"],
    armorCheckPenalty: ["Penalità di armatura alla prova", "expression armorCategory"],
    sizeBase: ["Taglia base", "category:size"],
    sizeReplacement: ["Sostituzione della taglia", "category:size acceptsAdjustments"],
    sizeAdjustment: ["Variazione di taglia", "steps"],
    carryingBodyType: ["Corporatura per il carico", "bodyType"],
    carryingCapacityMultiplier: ["Moltiplicatore del carico", "stackingGroup numerator denominator"],
    movementGrant: ["Movimento", "movementType baseSpeedExpression maneuverability affectedByArmor affectedByLoad supportsRunning"],
    movementAdjustment: ["Modifica del movimento", "description adjustment:movementAdjustment selector:movementSelector expression condition"],
    runAdjustment: ["Modifica della corsa", "description adjustment:runAdjustment stackingGroup selector:movementSelector expression condition"],
    movementBoundedBonus: ["Bonus limitato al movimento", "description selector:movementSelector bonusType expression maximumPercent"],
    immunity: ["Immunità", "targetId name applicability"],
    energyResistance: ["Resistenza all’energia", "energy expression tags:list.text"],
    energyResistanceAdjustment: ["Modifica della resistenza all’energia", "selector:energySelector expression stackingGroup"],
    energyVulnerability: ["Vulnerabilità all’energia", "energy applicability"],
    spellResistance: ["Resistenza agli incantesimi", "expression applicability canBeLowered tags:list.text"],
    spellResistanceAdjustment: ["Modifica della resistenza agli incantesimi", "selector:defenseSelector expression stackingGroup applicability"],
    fastHealing: ["Guarigione rapida", "expression applicability stackingGroup tags:list.text"],
    regeneration: ["Rigenerazione", "expression interruption applicability tags:list.text"],
    damageReduction: ["Riduzione del danno", "expression bypass:list.list.bypassTrait applicability tags:list.text stacksWithTags:list.text"],
    damageReductionAdjustment: ["Modifica della riduzione del danno", "selector:defenseSelector expression stackingGroup"],
    temporaryHitPoints: ["Punti ferita temporanei", "expression durationRounds"],
    conditionEntry: ["Condizione", "conditionId severity contributesToEscalation stackingGroup parameter"],
    actionCategory: ["Gruppo di azioni", "name"],
    actionGrant: ["Azione", "categoryId categoryName name description cost tags:list.text"],
    actionNote: ["Nota di un’azione", "actionId text"],
    actionCostReplacement: ["Costo di un’azione", "actionId cost"],
    actionInhibition: ["Inibizione di un’azione", "selector:actionSelector reason"],
    strikeGrant: ["Attacco", "name mode:attackMode usageChannels:list.text preferredForChannel tags:list.attackTag naturalAttackClassification weaponId weaponCategory weaponWeight ability damageAbilityRule criticalThreatMinimum criticalMultiplier defense reach range damageComponents:list.damageComponent requirements:list.ruleRequirement"],
    attackRoutine: ["Routine di attacco", "name actionId slots:list.routineSlot"],
    routineProgressionGrant: ["Progressione di una routine", "routineId slotId progression"],
    routineAttackBonusAdjustment: ["Bonus di attacco della routine", "routineId slotId expression requirements:list.assignment"],
    handUsagePermission: ["Impugnatura consentita", "strikeGrantId handUsage routineId slotId requirements:list.ruleRequirement"],
    strikeWeaponWeightAdjustment: ["Categoria di peso dell’arma", "resource purpose weaponWeight"],
    strikeUsageAdjustment: ["Uso dell’attacco", "resource usage:strikeUsage attackPenaltyExpression damageAbilityRule"],
    attackAbilityReplacement: ["Caratteristica al tiro per colpire", "resource ability"],
    damageAbilityReplacement: ["Caratteristica ai danni", "resource ability"],
    attackRequirement: ["Requisito di attacco", "resource expression failureReason condition"],
    attackDefenseReplacement: ["Difesa bersaglio dell’attacco", "resource defense condition"],
    attackDistanceAdjustment: ["Distanza dell’attacco", "resource adjustment:distanceAdjustment expression condition"],
    criticalAdjustment: ["Modifica del critico", "resource adjustment:criticalAdjustment expression maximumMultiplier condition"],
    damageComponentGrant: ["Componente di danno", "resource component:damageComponent requiredBaseComponentId"],
    damageDiceAdjustment: ["Modifica dei dadi di danno", "resource role origin:damageOrigin componentGrantId componentId adjustment:diceAdjustment expression dice condition"],
    favoredClassGrant: ["Classe preferita", "classes:list.classId additionalChoices allClasses"],
    favoredClassBonus: ["Bonus di classe preferita", "name description choiceGroup:text effectiveLevelChoice:text classes:list.classId effects:list.benefit replaces:list.favoredBonus selectionsPerBenefit"],
    spellcastingGrant: ["Sistema di lancio", "mode:castingMode spellListClass:classId castingAbility:ability casterLevelExpression"],
    spellGrant: ["Incantesimo concesso", "spellId casterLevelExpression usage:spellUsage"],
    abilityBonusSpellSlots: ["Slot bonus di caratteristica", "castingId spellLevel ability"],
    spellSlotGrant: ["Slot incantesimo", "castingId pool slots:list.spellCapacity allowedSpellIds:list.spellId"],
    spellRepertoireQuota: ["Quota di incantesimi conosciuti", "castingId quotas:list.spellCapacity allowedSpellIds:list.spellId"],
    spellRepertoireGrant: ["Incantesimi del repertorio", "castingId spellIds:list.spellId offListLevel"],
    spellRepertoireList: ["Lista degli incantesimi", "castingId"],
    arcaneFailureContribution: ["Fallimento arcano", "points armorCategory castingClass:classId contributionId"],
    arcaneFailureAdjustment: ["Modifica del fallimento arcano", "points armorCategory castingClass:classId contributionId"],
    arcaneFailureExemption: ["Esenzione dal fallimento arcano", "armorCategory castingClass:classId contributionId"],
    spellLevelOverride: ["Livello di un incantesimo", "castingId groupId spellId level"],
    preparationCost: ["Costo di preparazione", "castingId school requiredSlots"],
    preparationCostExemption: ["Esenzione dal costo di preparazione", "castingId ruleId"],
    preparationCheck: ["Prova di preparazione", "castingId filter:spellFilter expression"],
    preparationCheckExemption: ["Esenzione dalla prova di preparazione", "castingId checkId filter:spellFilter expression"],
    consumptionExemption: ["Esenzione dal consumo", "castingId filter:spellFilter expression"],
    spontaneousConversion: ["Conversione spontanea", "castingId preparedFilter:spellFilter groupIds:list.text replacements:list.spellReplacement"],
    metamagicGrant: ["Metamagia", "castingId phase metamagic filter:spellFilter elementalEnergy slotCost rodGrade castingScope poolId uses"],
    metamagicMixingPermission: ["Combinazione di metamagie", "castingId filter:spellFilter poolId uses"]
};

var forms = {
    feat: "name id description types:list.featType repeatability requirements:list.requirement effects:list.effect choices:list.choice",
    requirement: "description expression feat:dependency",
    dependency: "id:featId matchingChoices:map.text",
    choice: "id prompt selectionCount options:list.option",
    option: "name id requirements:list.requirement effects:list.effect",
    featFilter: "kind:filterKind featType featIds:list.featId allowedOptions:map.map.list.text",
    ruleRequirement: "expression failureReason",
    movementSelector: "movementType grantId affectedByArmorOnly affectedByLoadOnly",
    defenseSelector: "grantId anyTags:list.text excludedGrantIds:list.text",
    energySelector: "grantId energy anyTags:list.text excludedGrantIds:list.text",
    actionSelector: "actionId categoryId cost requiredTags:list.text",
    strikeSelector: "allowedModes:list.attackMode requiredTags:list.attackTag forbiddenTags:list.attackTag allowedGrantIds:list.text",
    dice: "diceCount dieSize",
    damageComponent: "id role dice types:list.damageType typeMode criticalRule traits:list.damageTrait",
    reach: "minimumUnits maximumUnits",
    range: "incrementUnits maximumIncrements penaltyPerAdditionalIncrement",
    routineSlot: "id name selector:strikeSelector selectionMode strikeUsage baseAttackBonusAdjustmentExpression assignmentRequired progressions:list.progression damageAbilityRule handUsage handRole",
    progression: "kind:progressionKind countExpression attackBonusAdjustmentExpression",
    assignment: "slotId strikeGrantId requiredTag:attackTag weaponWeight purpose",
    spellCapacity: "level capacity",
    spellReplacement: "spellId level",
    spellFilter: "spellIds:list.spellId schools:list.school",
    spellUsage: "type:usageKind capacity poolId cost:integer"
};

var enumValues = {
    featType: "general combat critical itemCreation metamagic teamwork style achievement channeling grit panache performance racial story mythic monster stare heroPoint alignment conduit itemMastery weaponMastery faction meditation shieldMastery armorMastery origin esoteric bloodHex familiar combination betrayal trick targeting damnation gathlainCourtTitle coven",
    repeatability: "once differentChoices unlimited",
    modifierType: "bonus penalty",
    bonusType: "generic alchemical armor naturalArmor circumstance insight competence deflection luck inherent morale enhancement profane racial resistance sacred dodge shield size",
    skillRankBudget: "included excluded",
    ability: "str dex con int wis cha", stage: "base final", savingThrow: "fortitude reflex will",
    weaponCategory: "simple martial exotic", armorCategory: "light medium heavy shield towerShield",
    weaponWeight: "light oneHanded twoHanded", purpose: "general twoWeaponFighting",
    handUsage: "oneHanded twoHanded", handRole: "primary offHand", naturalAttackClassification: "primary secondary",
    attackMode: "melee ranged", attackTag: "weapon thrown projectile natural unarmed",
    strikeUsage: "default naturalSecondary singleNatural naturalSecondaryWhenCombined",
    damageAbilityRule: "none full halfPositiveFullPenalty oneAndHalfPositiveFullPenalty penaltyOnly",
    damageOrigin: "any intrinsic externalGrant", role: "base additional", typeMode: "all choice",
    criticalRule: "multiplied notMultiplied criticalOnly", damageTrait: "precision bleed nonLethal",
    damageType: "bludgeoning piercing slashing acid cold electricity fire sonic force positiveEnergy negativeEnergy untyped",
    energy: "acid cold electricity fire sonic force positiveEnergy negativeEnergy", elementalEnergy: "acid cold electricity fire",
    bypassTrait: "bludgeoning piercing slashing magic epic adamantine silver coldIron good evil lawful chaotic",
    defense: "normal touch flatFooted", cause: "other flatFooted invisibleAttacker feint pinned",
    retentionCause: "flatFooted invisibleAttacker", limitType: "armor shield load other",
    creatureType: "aberration animal construct dragon fey humanoid magicalBeast monstrousHumanoid ooze outsider plant undead vermin",
    creatureSubtype: "native extraplanar human elf dwarf gnome halfling orc goblinoid reptilian giant aquatic android",
    classificationScope: "actual countsAs",
    sense: "lowLightVision darkvision scent tremorsense blindsense blindsight", languageOrigin: "intelligence linguistics",
    size: "fine diminutive tiny small medium large huge gargantuan colossal", bodyType: "biped quadruped",
    movementType: "land climb swim burrow fly", maneuverability: "clumsy poor average good perfect",
    movementAdjustment: "speedMultiplier reducedByArmorOrLoad speedLimit maneuverabilityChange block",
    runAdjustment: "increase penalty replacement block", diceAdjustment: "progressionSteps diceCountMultiplier set",
    distanceAdjustment: "multiplier minimum maximum", criticalAdjustment: "threatRangeMultiplier threatMinimum multiplierIncrease multiplierSet",
    cost: "standard move fullRound swift immediate free replacesAttack notAnAction",
    selectionMode: "chooseOne allMatching", progressionKind: "fixed baseAttackBonusIteratives",
    filterKind: "any type ids", favoredBonus: "hitPoint skillRank", castingMode: "prepared spontaneous flexible",
    pool: "casting preparation", phase: "preparation casting", usageKind: "limited atWill constant sharedPool",
    metamagic: "empower enlarge extend heighten maximize quicken silent still widen elemental reach intensified selective",
    school: "abjuration conjuration divination enchantment evocation illusion necromancy transmutation universal",
    slotCost: "standard waived", rodGrade: "lesser normal greater", castingScope: "anyCast spontaneousConversionOnly"
};

var valueLabels = {
    general:"Generale", combat:"Combattimento", critical:"Critico", itemCreation:"Creazione oggetto", metamagic:"Metamagia",
    teamwork:"Squadra", style:"Stile", achievement:"Impresa", channeling:"Incanalare", grit:"Grinta", panache:"Eleganza",
    performance:"Esibizione", racial:"Razziale", story:"Storia", mythic:"Mitico", monster:"Mostruoso", stare:"Occhiata",
    origin:"Origine", conduit:"Condotto", itemMastery:"Padronanza degli oggetti", weaponMastery:"Padronanza delle armi", faction:"Fazione", meditation:"Meditazione", shieldMastery:"Padronanza degli scudi", armorMastery:"Padronanza delle armature", esoteric:"Esoterico", bloodHex:"Fattura di sangue", familiar:"Famiglio", combination:"Combinazione", betrayal:"Tradimento", trick:"Trucco", targeting:"Mira", damnation:"Dannazione", gathlainCourtTitle:"Titolo di corte dei gathlain", coven:"Congrega",
    heroPoint:"Punto eroe", alignment:"Allineamento", once:"Una volta", differentChoices:"Con scelte diverse", unlimited:"Illimitata",
    bonus:"Bonus", penalty:"Penalità", generic:"Senza tipo", alchemical:"Alchemico", armor:"Armatura", naturalArmor:"Armatura naturale",
    circumstance:"Circostanza", insight:"Cognitivo", competence:"Competenza", deflection:"Deviazione", luck:"Fortuna",
    inherent:"Intrinseco", morale:"Morale", enhancement:"Potenziamento", profane:"Profano", resistance:"Resistenza",
    sacred:"Sacro", dodge:"Schivare", shield:"Scudo", size:"Taglia", included:"Incluso", excluded:"Escluso",
    str:"Forza", dex:"Destrezza", con:"Costituzione", int:"Intelligenza", wis:"Saggezza", cha:"Carisma",
    fortitude:"Tempra", reflex:"Riflessi", will:"Volontà", light:"Leggera", medium:"Media", heavy:"Pesante",
    aberration:"Aberrazione", animal:"Animale", construct:"Costrutto", dragon:"Drago", fey:"Folletto", humanoid:"Umanoide", magicalBeast:"Bestia magica", monstrousHumanoid:"Umanoide mostruoso", ooze:"Melma", outsider:"Esterno", plant:"Vegetale", undead:"Non morto", vermin:"Parassita",
    native:"Nativo", extraplanar:"Extraplanare", human:"Umano", elf:"Elfo", dwarf:"Nano", gnome:"Gnomo", halfling:"Halfling", orc:"Orco", goblinoid:"Goblinoide", reptilian:"Rettile", giant:"Gigante", aquatic:"Acquatico", android:"Androide",
    actual:"Effettivo", countsAs:"Per effetti e prerequisiti",
    simple:"Semplice", martial:"Da guerra", exotic:"Esotica", towerShield:"Scudo torre", lowLightVision:"Visione crepuscolare",
    darkvision:"Scurovisione", scent:"Fiuto", tremorsense:"Percezione tellurica", blindsense:"Percezione cieca", blindsight:"Vista cieca",
    abjuration:"Abiurazione", acid:"Acido", adamantine:"Adamantio", additional:"Aggiuntivo", all:"Tutti",
    allMatching:"Tutti quelli compatibili", any:"Qualsiasi", anyCast:"Qualsiasi lancio", atWill:"A volontà",
    average:"Media", base:"Base", baseAttackBonusIteratives:"Attacchi iterativi da BAB", biped:"Bipede",
    bleed:"Sanguinamento", block:"Blocco", bludgeoning:"Contundente", burrow:"Scavare", casting:"Lancio",
    chaotic:"Caotico", choice:"A scelta", chooseOne:"Scegli uno", climb:"Scalare", clumsy:"Maldestra",
    cold:"Freddo", coldIron:"Ferro freddo", colossal:"Colossale", conjuration:"Evocazione", constant:"Costante",
    criticalOnly:"Solo sul critico", default:"Predefinito", diceCountMultiplier:"Moltiplicatore del numero di dadi",
    diminutive:"Minuscola", divination:"Divinazione", electricity:"Elettricità", elemental:"Elementale",
    empower:"Potenziare", enchantment:"Ammaliamento", enlarge:"Ingrandire", epic:"Epico", evil:"Malvagio",
    evocation:"Invocazione", extend:"Estendere", externalGrant:"Concessione esterna", feint:"Finta",
    final:"Finale", fine:"Piccolissima", fire:"Fuoco", fixed:"Fissa", flatFooted:"Impreparato",
    flexible:"Flessibile", fly:"Volare", force:"Forza", free:"Gratuita", full:"Intero", fullRound:"Round completo",
    gargantuan:"Mastodontica", good:"Buono", greater:"Maggiore", halfPositiveFullPenalty:"Metà bonus, penalità intera",
    heighten:"Intensificare il livello", hitPoint:"Punto ferita", huge:"Enorme", ids:"Elenco di identificativi",
    illusion:"Illusione", immediate:"Immediata", increase:"Aumento", intelligence:"Intelligenza",
    intensified:"Intensificare i danni", intrinsic:"Intrinseca", invisibleAttacker:"Attaccante invisibile",
    land:"Terra", large:"Grande", lawful:"Legale", lesser:"Minore", limited:"Limitato", linguistics:"Linguistica",
    load:"Carico", magic:"Magico", maneuverabilityChange:"Cambio di manovrabilità", maximize:"Massimizzare",
    maximum:"Massimo", melee:"Mischia", minimum:"Minimo", move:"Movimento", multiplied:"Moltiplicato",
    multiplier:"Moltiplicatore", multiplierIncrease:"Aumento del moltiplicatore", multiplierSet:"Imposta il moltiplicatore",
    natural:"Naturale", naturalSecondary:"Naturale secondario", naturalSecondaryWhenCombined:"Secondario in combinazione",
    necromancy:"Necromanzia", negativeEnergy:"Energia negativa", nonLethal:"Non letale", none:"Nessuno",
    normal:"Normale", notAnAction:"Nessuna azione", notMultiplied:"Non moltiplicato", offHand:"Secondaria",
    oneAndHalfPositiveFullPenalty:"Una volta e mezza il bonus, penalità intera", oneHanded:"A una mano",
    other:"Altro", penaltyOnly:"Solo penalità", perfect:"Perfetta", piercing:"Perforante", pinned:"Immobilizzato",
    poor:"Scarsa", positiveEnergy:"Energia positiva", precision:"Precisione", preparation:"Preparazione",
    prepared:"Preparato", primary:"Primario", progressionSteps:"Passi di progressione", projectile:"Da proiettile",
    quadruped:"Quadrupede", quicken:"Rapidizzare", ranged:"A distanza", reach:"Portata",
    reducedByArmorOrLoad:"Riduzione per armatura o carico", replacement:"Sostituzione", replacesAttack:"Sostituisce un attacco",
    secondary:"Secondario", selective:"Selettivo", set:"Imposta", sharedPool:"Riserva condivisa", silent:"Silenzioso",
    silver:"Argento", singleNatural:"Unico attacco naturale", skillRank:"Grado di abilità", slashing:"Tagliente",
    small:"Piccola", sonic:"Sonoro", speedLimit:"Limite di velocità", speedMultiplier:"Moltiplicatore di velocità",
    spontaneous:"Spontaneo", spontaneousConversionOnly:"Solo conversione spontanea", standard:"Standard",
    still:"Immobile", swift:"Veloce", swim:"Nuotare", threatMinimum:"Soglia di minaccia",
    threatRangeMultiplier:"Moltiplicatore dell’intervallo di minaccia", thrown:"Da lancio", tiny:"Minuta",
    touch:"Contatto", transmutation:"Trasmutazione", twoHanded:"A due mani", twoWeaponFighting:"Combattere con due armi",
    type:"Per tipo", unarmed:"Senz’armi", universal:"Universale", untyped:"Senza tipo", waived:"Azzerato",
    weapon:"Arma", widen:"Ampliare"
};

var fieldLabels = {
    name:"Nome", id:"Identificativo", description:"Descrizione", types:"Tipi", repeatability:"Ripetibilità",
    requirements:"Prerequisiti", effects:"Effetti", choices:"Scelte", prompt:"Domanda", selectionCount:"Numero di opzioni da scegliere",
    options:"Opzioni", feat:"Talento richiesto", matchingChoices:"Corrispondenze tra scelte", expression:"Formula",
    resource:"Bersaglio", modifierType:"Operazione", bonusType:"Tipo di bonus", condition:"Condizione", skillRankBudget:"Calcolo dei gradi di abilità",
    message:"Testo del promemoria", type:"Tipo", target:"Bersaglio", filter:"Filtro", ability:"Caratteristica", featId:"Talento",
    featIds:"Talenti", featType:"Tipo di talento", spellId:"Incantesimo", spellIds:"Incantesimi", level:"Livello", category:"Taglia",
    minimumCharacterLevel:"Livello minimo del personaggio", allowedOptions:"Opzioni ammesse", languageId:"Lingua", languageIds:"Lingue",
    creatureType:"Tipo di creatura", creatureSubtype:"Sottotipo", classificationScope:"Validità",
    specializationId:"Specializzazione", skill:"Abilità", sense:"Senso", rangeUnits:"Portata in unità", movementType:"Tipo di movimento",
    energy:"Energia", armorCategory:"Categoria di armatura", weaponCategory:"Categoria di arma", weaponId:"Arma",
    applicability:"Quando si applica", stackingGroup:"Gruppo di cumulabilità", savingThrow:"Tiro salvezza", reason:"Motivo",
    failureReason:"Motivo del mancato requisito", kind:"Criterio", text:"Testo", castingId:"Sistema di lancio",
    damageComponents:"Componenti del danno", categoryId:"Gruppo", castingAbility:"Caratteristica di lancio",
    school:"Scuola", slots:"Slot", mode:"Modalità", cost:"Costo", capacity:"Capacità", tags:"Etichette", classes:"Classi",
    allClasses:"Tutte le classi", affectedByArmor:"Influenzato dall’armatura", affectedByLoad:"Influenzato dal carico",
    supportsRunning:"Consente la corsa", baseSpeedExpression:"Formula della velocità base", durationRounds:"Durata in round",
    acceptsAdjustments:"Accetta variazioni di taglia", actionId:"Azione", additionalChoices:"Scelte aggiuntive",
    adjustment:"Tipo di modifica", affectedByArmorOnly:"Solo movimenti influenzati dall’armatura",
    affectedByLoadOnly:"Solo movimenti influenzati dal carico", allowedGrantIds:"Concessioni ammesse",
    allowedModes:"Modalità ammesse", allowedSpellIds:"Incantesimi ammessi", anyTags:"Una di queste etichette",
    assignmentRequired:"Assegnazione obbligatoria", attackBonusAdjustmentExpression:"Formula del bonus di attacco",
    attackPenaltyExpression:"Formula della penalità di attacco", baseAttackBonusAdjustmentExpression:"Formula di modifica del BAB",
    bodyType:"Corporatura", bypass:"Alternative per superare la riduzione", canBeLowered:"Può essere abbassata",
    casterLevelExpression:"Formula del livello dell’incantatore", castingClass:"Classe incantatrice", castingScope:"Lanci interessati",
    categoryName:"Nome del gruppo", cause:"Causa", causes:"Cause", checkId:"Prova", component:"Componente di danno",
    componentGrantId:"Concessione della componente", componentId:"Componente", conditionId:"Condizione",
    contributesToEscalation:"Contribuisce all’aggravamento", contributionId:"Contributo interessato",
    countExpression:"Formula del numero di attacchi", criticalMultiplier:"Moltiplicatore del critico",
    criticalRule:"Regola del critico", criticalThreatMinimum:"Soglia di minaccia", damageAbilityRule:"Caratteristica ai danni",
    defense:"Difesa bersaglio", denominator:"Denominatore", dice:"Dadi", diceCount:"Numero di dadi", dieSize:"Facce del dado",
    elementalEnergy:"Energia elementale", excludedGrantIds:"Concessioni escluse", forbiddenTags:"Etichette vietate",
    grantId:"Concessione", groupId:"Gruppo", groupIds:"Gruppi", handRole:"Mano", handUsage:"Impugnatura",
    incrementUnits:"Incremento di gittata in unità", interruption:"Interruzione", limitType:"Tipo di limite",
    maneuverability:"Manovrabilità", maximumIncrements:"Numero massimo di incrementi", maximumMultiplier:"Moltiplicatore massimo",
    maximumPercent:"Percentuale massima", maximumUnits:"Distanza massima in unità", metamagic:"Metamagia",
    minimumUnits:"Distanza minima in unità", naturalAttackClassification:"Classificazione dell’attacco naturale",
    numerator:"Numeratore", offListLevel:"Livello fuori lista", origin:"Origine", parameter:"Parametro",
    penaltyPerAdditionalIncrement:"Penalità per incremento aggiuntivo", phase:"Fase", points:"Punti percentuali",
    pool:"Riserva", poolId:"Riserva di utilizzi", preferredForChannel:"Preferito per il canale",
    preparedFilter:"Filtro delle preparazioni", progression:"Progressione", progressions:"Progressioni", purpose:"Ambito",
    quotas:"Quote", range:"Gittata", reach:"Portata", replacements:"Sostituzioni", replaces:"Sostituisce",
    requiredBaseComponentId:"Componente base richiesta", requiredSlots:"Slot richiesti", requiredTag:"Etichetta richiesta",
    requiredTags:"Etichette richieste", rodGrade:"Grado della verga", role:"Ruolo", routineId:"Routine",
    ruleId:"Regola", schools:"Scuole", selectionMode:"Modalità di selezione", selectionsPerBenefit:"Scelte per beneficio", choiceGroup:"Gruppo di scelta",
    selector:"Criteri di applicazione", severity:"Gravità", slotCost:"Costo in slot", slotId:"Slot",
    spellLevel:"Livello dell’incantesimo", spellListClass:"Lista di classe", stacksWithTags:"Cumulabile con le etichette",
    stage:"Fase della sostituzione", steps:"Passi", strikeGrantId:"Attacco concesso", strikeUsage:"Uso dell’attacco",
    targetId:"Bersaglio", traits:"Tratti", typeMode:"Combinazione dei tipi", usage:"Utilizzo", usageChannels:"Canali di utilizzo",
    uses:"Utilizzi", weaponWeight:"Categoria di peso dell’arma"
};

var integers = ("minimumCharacterLevel rangeUnits steps numerator denominator maximumPercent durationRounds severity criticalThreatMinimum " +
    "criticalMultiplier maximumMultiplier diceCount dieSize minimumUnits maximumUnits incrementUnits maximumIncrements penaltyPerAdditionalIncrement " +
    "additionalChoices selectionsPerBenefit selectionCount spellLevel offListLevel points level requiredSlots uses capacity").split(" ");
var booleans = ("acceptsAdjustments affectedByArmor affectedByLoad supportsRunning canBeLowered contributesToEscalation preferredForChannel " +
    "allClasses affectedByArmorOnly affectedByLoadOnly assignmentRequired").split(" ");

var resourceLabels = {
    "spellcasting.concentration":"Concentrazione", "spellcasting.spellPenetration":"Prove contro la resistenza agli incantesimi",
    initiative:"Iniziativa", "hp.max":"Punti ferita massimi", baseAttackBonus:"Bonus di attacco base",
    "savingThrow.all":"Tutti i tiri salvezza", "savingThrow.fortitude":"Tempra", "savingThrow.reflex":"Riflessi", "savingThrow.will":"Volontà",
    "armorClass.all":"Classe Armatura", "attack.all":"Tutti i tiri per colpire", "damage.all":"Tutti i tiri per i danni",
    "skill.ranks.max":"Gradi di abilità disponibili", level:"Livello del personaggio", bab:"Bonus di attacco base"
};

Object.assign(forms, Definitions.forms);
Object.assign(enumValues, Definitions.enumValues);
Object.assign(fieldLabels, Definitions.fieldLabels);
Object.assign(valueLabels, Definitions.valueLabels);

var categories = Definitions.categories;
var mapKeys = Definitions.mapKeys;
function isEffect(kind) { return kind === "effect" || kind === "benefit" || kind === "itemEffect"; }
function own(object, key) { return Object.prototype.hasOwnProperty.call(object, key); }
function fieldKind(key) {
    if (["skill", "spellId", "target"].includes(key)) return key;
    if (own(enumValues, key) || own(forms, key)) return key;
    if (integers.includes(key)) return "integer";
    if (booleans.includes(key)) return "boolean";
    if (["description", "message", "text"].includes(key)) return "multiline";
    return "text";
}

function fields(kind, value) {
    const spec = isEffect(kind) ? (kind === "itemEffect" ? "id activation " : "id ") + effects[value.type][1] : forms[kind];
    const result = spec.trim().split(/\s+/).filter(Boolean).map(token => {
        const [key, override] = token.split(":");
        return {key, kind: override || fieldKind(key), label: fieldLabels[key] || key};
    });
    if (kind === "sharedChoice")
        return result.filter(entry => !(entry.key === "options" && value.optionSet) && !(entry.key === "optionSet" && value.options));
    if (isEffect(kind) && value.type === "modifier" && value.modifierType === "penalty")
        return result.filter(entry => entry.key !== "bonusType");
    return result;
}

function blank(kind, index, effectType) {
    const definition = Definitions.blank(kind, index);
    if (definition !== undefined) return definition;
    switch (kind) {
    case "itemEffect": return Object.assign({activation:"equipped"}, blank("effect", index, effectType));
    case "feat": return {id:"", name:"", description:"", types:["general"], repeatability:"once", requirements:[], effects:[], choices:[]};
    case "effect":
    case "benefit":
        if (effectType === "modifier")
            return {id:"effect" + index, type:effectType, modifierType:"bonus", bonusType:"generic", expression:"1"};
        return {id:"effect" + index, type:effectType};
    case "choice": return {id:"choice" + index, prompt:"", selectionCount:1, options:[]};
    case "option": return {id:"option" + index, name:""};
    case "integer": return 0;
    case "boolean": return false;
    }
    if (kind.startsWith("list.")) return [];
    if (kind.startsWith("map.") || own(forms, kind)) return {};
    return "";
}

function isGroup(kind) {
    return kind.startsWith("list.") || kind.startsWith("map.") || own(forms, kind) || isEffect(kind);
}

function summary(value) {
    if (Array.isArray(value)) return value.length + " voci";
    if (typeof value !== "object" || !value) return String(value ?? "");
    const typeLabel = own(effects, value.type) ? effects[value.type][0] : "";
    return value.name || value.prompt || value.description || value.message || typeLabel || (value.level !== undefined ? "Livello " + value.level + (value.id ? " · " + value.id : "") : "") || value.id || value.featureId || value.expression || "";
}
