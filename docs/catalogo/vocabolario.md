# Valori ammessi nei menu e nel JSON

[Manuale](README.md) · [Strutture](strutture.md)

Scrivi la chiave fra apici inversi, non la traduzione. Occhio al contesto: la scuola di una **definizione di incantesimo** è `EVOCATION`, quella di un **filtro di lancio** è `evocation`. La classe nel privilegio è `sorcerer`, la chiave nella mappa dei livelli dell’incantesimo è `SORCERER`. Non tutti i valori di un menu sono legali in ogni combinazione: una verga, ad esempio, richiede la fase di lancio, una riserva e costo di slot esentato.

### featType

`general` (Generale) · `combat` (Combattimento) · `critical` (Critico) · `itemCreation` (Creazione oggetto) · `metamagic` (Metamagia) · `teamwork` (Squadra) · `style` (Stile) · `achievement` (Impresa) · `channeling` (Incanalare) · `grit` (Grinta) · `panache` (Eleganza) · `performance` (Esibizione) · `racial` (Razziale) · `story` (Storia) · `mythic` (Mitico) · `monster` (Mostruoso) · `stare` (Occhiata) · `heroPoint` (Punto eroe) · `alignment` (Allineamento)

### repeatability

`once` (Una volta) · `differentChoices` (Con scelte diverse) · `unlimited` (Illimitata)

### modifierType

`bonus` (Bonus) · `penalty` (Penalità)

### bonusType

`generic` (Senza tipo) · `alchemical` (Alchemico) · `armor` (Armatura) · `naturalArmor` (Armatura naturale) · `circumstance` (Circostanza) · `insight` (Cognitivo) · `competence` (Competenza) · `deflection` (Deviazione) · `luck` (Fortuna) · `inherent` (Intrinseco) · `morale` (Morale) · `enhancement` (Potenziamento) · `profane` (Profano) · `racial` (Razziale) · `resistance` (Resistenza) · `sacred` (Sacro) · `dodge` (Schivare) · `shield` (Scudo) · `size` (Taglia)

### skillRankBudget

`included` (Incluso) · `excluded` (Escluso)

### ability

`str` (Forza) · `dex` (Destrezza) · `con` (Costituzione) · `int` (Intelligenza) · `wis` (Saggezza) · `cha` (Carisma)

### stage

`base` (Base) · `final` (Finale)

### savingThrow

`fortitude` (Tempra) · `reflex` (Riflessi) · `will` (Volontà)

### weaponCategory

`simple` (Semplice) · `martial` (Da guerra) · `exotic` (Esotica)

### armorCategory

`light` (Leggera) · `medium` (Media) · `heavy` (Pesante) · `shield` (Scudo) · `towerShield` (Scudo torre)

### weaponWeight

`light` (Leggera) · `oneHanded` (A una mano) · `twoHanded` (A due mani)

### purpose

`general` (Generale) · `twoWeaponFighting` (Combattere con due armi)

### handUsage

`oneHanded` (A una mano) · `twoHanded` (A due mani)

### handRole

`primary` (Primario) · `offHand` (Secondaria)

### naturalAttackClassification

`primary` (Primario) · `secondary` (Secondario)

### attackMode

`melee` (Mischia) · `ranged` (A distanza)

### attackTag

`weapon` (Arma) · `thrown` (Da lancio) · `projectile` (Da proiettile) · `natural` (Naturale) · `unarmed` (Senz’armi)

### strikeUsage

`default` (Predefinito) · `naturalSecondary` (Naturale secondario) · `singleNatural` (Unico attacco naturale) · `naturalSecondaryWhenCombined` (Secondario in combinazione)

### damageAbilityRule

`none` (Nessuno) · `full` (Intero) · `halfPositiveFullPenalty` (Metà bonus, penalità intera) · `oneAndHalfPositiveFullPenalty` (Una volta e mezza il bonus, penalità intera) · `penaltyOnly` (Solo penalità)

### damageOrigin

`any` (Qualsiasi) · `intrinsic` (Intrinseca) · `externalGrant` (Concessione esterna)

### role

`base` (Base) · `additional` (Aggiuntivo)

### typeMode

`all` (Tutti) · `choice` (A scelta)

### criticalRule

`multiplied` (Moltiplicato) · `notMultiplied` (Non moltiplicato) · `criticalOnly` (Solo sul critico)

### damageTrait

`precision` (Precisione) · `bleed` (Sanguinamento) · `nonLethal` (Non letale)

### damageType

`bludgeoning` (Contundente) · `piercing` (Perforante) · `slashing` (Tagliente) · `acid` (Acido) · `cold` (Freddo) · `electricity` (Elettricità) · `fire` (Fuoco) · `sonic` (Sonoro) · `force` (Forza) · `positiveEnergy` (Energia positiva) · `negativeEnergy` (Energia negativa) · `untyped` (Senza tipo)

### energy

`acid` (Acido) · `cold` (Freddo) · `electricity` (Elettricità) · `fire` (Fuoco) · `sonic` (Sonoro) · `force` (Forza) · `positiveEnergy` (Energia positiva) · `negativeEnergy` (Energia negativa)

### elementalEnergy

`acid` (Acido) · `cold` (Freddo) · `electricity` (Elettricità) · `fire` (Fuoco)

### bypassTrait

`bludgeoning` (Contundente) · `piercing` (Perforante) · `slashing` (Tagliente) · `magic` (Magico) · `epic` (Epico) · `adamantine` (Adamantio) · `silver` (Argento) · `coldIron` (Ferro freddo) · `good` (Buono) · `evil` (Malvagio) · `lawful` (Legale) · `chaotic` (Caotico)

### defense

`normal` (Normale) · `touch` (Contatto) · `flatFooted` (Impreparato)

### cause

`other` (Altro) · `flatFooted` (Impreparato) · `invisibleAttacker` (Attaccante invisibile) · `feint` (Finta) · `pinned` (Immobilizzato)

### retentionCause

`flatFooted` (Impreparato) · `invisibleAttacker` (Attaccante invisibile)

### limitType

`armor` (Armatura) · `shield` (Scudo) · `load` (Carico) · `other` (Altro)

### sense

`lowLightVision` (Visione crepuscolare) · `darkvision` (Scurovisione) · `scent` (Fiuto) · `tremorsense` (Percezione tellurica) · `blindsense` (Percezione cieca) · `blindsight` (Vista cieca)

### languageOrigin

`intelligence` (Intelligenza) · `linguistics` (Linguistica)

### size

`fine` (Piccolissima) · `diminutive` (Minuscola) · `tiny` (Minuta) · `small` (Piccola) · `medium` (Media) · `large` (Grande) · `huge` (Enorme) · `gargantuan` (Mastodontica) · `colossal` (Colossale)

### bodyType

`biped` (Bipede) · `quadruped` (Quadrupede)

### movementType

`land` (Terra) · `climb` (Scalare) · `swim` (Nuotare) · `burrow` (Scavare) · `fly` (Volare)

### maneuverability

`clumsy` (Maldestra) · `poor` (Scarsa) · `average` (Media) · `good` (Buono) · `perfect` (Perfetta)

### movementAdjustment

`speedMultiplier` (Moltiplicatore di velocità) · `reducedByArmorOrLoad` (Riduzione per armatura o carico) · `speedLimit` (Limite di velocità) · `maneuverabilityChange` (Cambio di manovrabilità) · `block` (Blocco)

### runAdjustment

`increase` (Aumento) · `penalty` (Penalità) · `replacement` (Sostituzione) · `block` (Blocco)

### diceAdjustment

`progressionSteps` (Passi di progressione) · `diceCountMultiplier` (Moltiplicatore del numero di dadi) · `set` (Imposta)

### distanceAdjustment

`multiplier` (Moltiplicatore) · `minimum` (Minimo) · `maximum` (Massimo)

### criticalAdjustment

`threatRangeMultiplier` (Moltiplicatore dell’intervallo di minaccia) · `threatMinimum` (Soglia di minaccia) · `multiplierIncrease` (Aumento del moltiplicatore) · `multiplierSet` (Imposta il moltiplicatore)

### cost

`standard` (Standard) · `move` (Movimento) · `fullRound` (Round completo) · `swift` (Veloce) · `immediate` (Immediata) · `free` (Gratuita) · `replacesAttack` (Sostituisce un attacco) · `notAnAction` (Nessuna azione)

### selectionMode

`chooseOne` (Scegli uno) · `allMatching` (Tutti quelli compatibili)

### progressionKind

`fixed` (Fissa) · `baseAttackBonusIteratives` (Attacchi iterativi da BAB)

### filterKind

`any` (Qualsiasi) · `type` (Per tipo) · `ids` (Elenco di identificativi)

### favoredBonus

`hitPoint` (Punto ferita) · `skillRank` (Grado di abilità)

### castingMode

`prepared` (Preparato) · `spontaneous` (Spontaneo) · `flexible` (Flessibile)

### pool

`casting` (Lancio) · `preparation` (Preparazione)

### phase

`preparation` (Preparazione) · `casting` (Lancio)

### usageKind

`limited` (Limitato) · `atWill` (A volontà) · `constant` (Costante) · `sharedPool` (Riserva condivisa)

### metamagic

`empower` (Potenziare) · `enlarge` (Ingrandire) · `extend` (Estendere) · `heighten` (Intensificare il livello) · `maximize` (Massimizzare) · `quicken` (Rapidizzare) · `silent` (Silenzioso) · `still` (Immobile) · `widen` (Ampliare) · `elemental` (Elementale) · `reach` (Portata) · `intensified` (Intensificare i danni) · `selective` (Selettivo)

### school

`abjuration` (Abiurazione) · `conjuration` (Evocazione) · `divination` (Divinazione) · `enchantment` (Ammaliamento) · `evocation` (Invocazione) · `illusion` (Illusione) · `necromancy` (Necromanzia) · `transmutation` (Trasmutazione) · `universal` (Universale)

### slotCost

`standard` (Standard) · `waived` (Azzerato)

### rodGrade

`lesser` (Minore) · `normal` (Normale) · `greater` (Maggiore)

### castingScope

`anyCast` (Qualsiasi lancio) · `spontaneousConversionOnly` (Solo conversione spontanea)

### featureChangeType

`alter` (Modifica) · `replace` (Sostituisce)

### activation

`possessed` (In possesso) · `equipped` (Equipaggiato)

### coinDenomination

`copper` (Rame) · `silver` (Argento) · `gold` (Oro) · `platinum` (Platino)

### equipmentSlot

`ring` (Anello) · `armor` (Armatura) · `belt` (Cintura) · `neck` (Collo) · `body` (Corpo) · `headband` (Fascia) · `hands` (Mani) · `eyes` (Occhi) · `feet` (Piedi) · `wrists` (Polsi) · `shield` (Scudo) · `shoulders` (Spalle) · `head` (Testa) · `chest` (Torace)

### spellSchool

`ABJURATION` · `CONJURATION` · `DIVINATION` · `ENCHANTMENT` · `EVOCATION` · `ILLUSION` · `NECROMANCY` · `TRANSMUTATION` · `UNIVERSAL` · `VARIABLE` (Variabile)

### spellSubschool

`CALLING` (Richiamo) · `CHARM` (Charme) · `COMPULSION` (Compulsione) · `CREATION` (Creazione) · `FIGMENT` (Finzione) · `GLAMER` (Mascheramento) · `HEALING` (Guarigione) · `PATTERN` (Trama) · `PHANTASM` (Allucinazione) · `POLYMORPH` (Metamorfosi) · `SCRYING` (Scrutamento) · `SHADOW` (Ombra) · `SUMMONING` (Convocazione) · `TELEPORTATION` (Teletrasporto)

### spellDescriptor

`ACID` · `AIR` (Aria) · `CHAOTIC` · `COLD` · `CURSE` (Maledizione) · `DARKNESS` (Oscurità) · `DEATH` (Morte) · `DISEASE` (Malattia) · `EARTH` (Terra) · `ELECTRICITY` · `EMOTION` (Emozione) · `EVIL` · `FEAR` (Paura) · `FIRE` · `FORCE` · `GOOD` · `LANGUAGE_DEPENDENT` (Dipendente dal linguaggio) · `LAWFUL` · `LIGHT` (Luce) · `MIND_AFFECTING` (Influenza mentale) · `PAIN` (Dolore) · `POISON` (Veleno) · `SHADOW` (Ombra) · `SONIC` · `WATER` (Acqua) · `RUSE` (Inganno)

### castingTimeCategory

`SWIFT_ACTION` (Azione veloce) · `IMMEDIATE_ACTION` (Azione immediata) · `STANDARD_ACTION` (Azione standard) · `FULL_ROUND_ACTION` (Azione di round completo) · `ROUND` (Round) · `MINUTE` (Minuti) · `HOUR` (Ore) · `DAY` (Giorno) · `SPECIAL` (Speciale)

### spellComponent

`VERBAL` (Verbale) · `SOMATIC` (Somatica) · `MATERIAL` (Materiale) · `FOCUS` (Focus) · `DIVINE_FOCUS` (Focus divino) · `MATERIAL_OR_DIVINE_FOCUS` (Materiale o focus divino) · `FOCUS_OR_DIVINE_FOCUS` (Focus o focus divino) · `VERBAL_OR_SOMATIC` (Verbale o somatica) · `VERBAL_OR_FOCUS` (Verbale o focus)

### rangeType

`PERSONAL` (Personale) · `TOUCH` (Contatto) · `CLOSE` (Vicino) · `MEDIUM` (Medio) · `LONG` (Lungo) · `UNLIMITED` (Illimitato) · `OTHER` (Altro)

### durationType

`INSTANTANEOUS` (Istantanea) · `PERMANENT` (Permanente) · `CONCENTRATION` (Concentrazione) · `ROUND` (Round) · `MINUTE` (Minuti) · `HOUR` (Ore) · `DAY` (Giorno) · `OTHER` (Altro)

### spellResistanceType

`YES` (Sì) · `NO` (No) · `SEE_TEXT` (Vedi testo)

### spellSaveEffect

`NEGATES` (Nega) · `PARTIAL` (Parziale) · `HALF` (Dimezza) · `SEE_TEXT` (Vedi testo) · `HARMLESS` (Innocuo) · `OBJECT` (Oggetto) · `DISBELIEF` (Dubitare)

### spellDomain

`AIR` (Aria) · `ANIMAL` (Animale) · `ARTIFICE` (Artificio) · `CHAOS` (Caos) · `CHARM` (Charme) · `COMMUNITY` (Comunità) · `DARKNESS` (Oscurità) · `DEATH` (Morte) · `DESTRUCTION` (Distruzione) · `EARTH` (Terra) · `EVIL` · `FIRE` · `GLORY` (Gloria) · `GOOD` · `HEALING` (Guarigione) · `KNOWLEDGE` (Conoscenza) · `LAW` (Legge) · `LIBERATION` (Liberazione) · `LUCK` (Fortuna) · `MADNESS` (Follia) · `MAGIC` · `NOBILITY` (Nobiltà) · `PLANT` (Vegetale) · `PROTECTION` (Protezione) · `REPTILE` (Rettile) · `REPOSE` (Riposo) · `RUNE` (Rune) · `STRENGTH` (Forza) · `SUN` (Sole) · `TRAVEL` (Viaggio) · `TRICKERY` (Inganno) · `WAR` (Guerra) · `WATER` (Acqua) · `WEATHER` (Tempo atmosferico) · `VOID` (Vuoto)

### spellSubdomain

`AGATHION` (Agathion) · `ALIENATION` (Alienazione) · `ANCESTORS` (Antenati) · `ARCANE` (Arcano) · `ARCHON` (Arconte) · `ASH` (Cenere) · `ASSASSINATION` (Assassinio) · `AZATA` (Azata) · `BLOOD` (Sangue) · `CATASTROPHE` (Catastrofe) · `CAVES` (Caverne) · `CLOUDS` (Nubi) · `COMMERCE` (Commercio) · `CONSTRUCT` (Costrutti) · `CURSE` (Maledizione) · `DARK_TAPESTRY` (Oscuro Arazzo) · `DAEMON` (Daemon) · `DAY` (Giorno) · `DECAY` (Decomposizione) · `DEFENSE` (Difesa) · `DEMON` (Demone) · `DEVIL` (Diavolo) · `DIVINE` (Divino) · `EXPLORATION` (Esplorazione) · `FAMILY` (Famiglia) · `FATE` (Fato) · `FEATHER` (Piume) · `FEROCITY` (Ferocia) · `FUR` (Pelliccia) · `GROWTH` (Crescita) · `HEALING` (Guarigione) · `HEROISM` (Eroismo) · `HOME` (Casa) · `HONOR` (Onore) · `ICE` (Ghiaccio) · `INEVITABLES` (Inevitabili) · `INTERDICTIONS` (Interdizioni) · `ISOLATION` (Isolamento) · `LANGUAGE` (Linguaggio) · `LEADERSHIP` (Comando) · `LIBERATION` (Liberazione) · `LIGHT` (Luce) · `LOSS` (Perdita) · `LOYALTY` (Lealtà) · `LOVE` (Amore) · `LUST` (Lussuria) · `MARTYRDOM` (Martirio) · `MEMORY` (Memoria) · `METAL` (Metallo) · `MOON` (Luna) · `NIGHT` (Notte) · `NIGHTMARE` (Incubo) · `OCEANS` (Oceani) · `PROTEAN` (Protean) · `PURITY` (Purezza) · `RAGE` (Ira) · `RESOLUTION` (Risolutezza) · `RESURRECTION` (Resurrezione) · `REVOLUTION` (Rivoluzione) · `RIVERS` (Fiumi) · `SEASONS` (Stagioni) · `SMOKE` (Fumo) · `SOULS` (Anime) · `STARS` (Stelle) · `STORMS` (Tempeste) · `SUBTERFUGE` (Sotterfugio) · `TACTICS` (Tattica) · `THEFT` (Furto) · `THOUGHT` (Pensiero) · `UNDEATH` (Non morte) · `WHIMSY` (Capriccio) · `WIND` (Vento)

### spellBloodline

`ABERRANT` (Aberrante) · `ABYSSAL` (Abissale) · `ACCURSED` (Maledetta) · `AQUATIC` (Acquatica) · `ARCANE` (Arcano) · `CELESTIAL` (Celestiale) · `DESTINED` (Predestinata) · `DRACONIC` (Draconica) · `EARTH` (Terra) · `ELEMENTAL` (Elementale) · `FEY` (Fatata) · `IMPOSSIBLE` (Impossibile) · `INFERNAL` (Infernale) · `MARID` (Marid) · `ONI` (Oni) · `PHOENIX` (Fenice) · `PESTILENCE` (Pestilenza) · `PROTEAN` (Protean) · `PSYCHIC` (Psichica) · `SERPENTINE` (Serpentina) · `SHADOW` (Ombra) · `STARSOUL` (Stellare) · `STORMBORN` (Nata dalla tempesta) · `UNDEAD` (Non morta) · `VERMIN` (Parassiti)

### spellClass

`BARBARIAN` · `ADEPT` · `BARD` · `CLERIC` · `DRUID` · `FIGHTER` · `ROGUE` · `WIZARD` · `MONK` · `PALADIN` · `RANGER` · `SORCERER` · `ALCHEMIST` · `CAVALIER` · `SUMMONER` · `WITCH` · `INQUISITOR` · `MAGUS` · `SHIFTER` · `ORACLE` · `GUNSLINGER` · `VIGILANTE` · `ANTIPALADIN` · `NINJA` · `SAMURAI` · `ARCANIST` · `BRAWLER` · `HUNTER` · `SWASHBUCKLER` · `INVESTIGATOR` · `BLOODRAGER` · `SLAYER` · `WARPRIEST` · `SKALD` · `SHAMAN` · `KINETICIST` · `MEDIUM` (Medio) · `MESMERIST` · `OCCULTIST` · `PSYCHIC` (Psichica) · `SPIRITUALIST` · `UNCHAINED_BARBARIAN` · `UNCHAINED_SUMMONER` · `UNCHAINED_ROGUE` · `UNCHAINED_MONK`

### savingThrowType

`FORTITUDE` · `REFLEX` · `WILL`
