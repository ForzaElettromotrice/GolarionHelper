# Risorse, espressioni e cumulo

[Manuale](README.md) · [Effetti](indice-effetti.md)

**Scrivere e leggere sono operazioni diverse.** In un effetto `modifier` il campo `resource` è il destinatario senza chiocciola, per esempio `savingThrow.all`. In `expression`, `@conMod` legge il modificatore di Costituzione al momento del calcolo. Non si può dedurre che esista `@savingThrow.all` solo perché la risorsa riceve bonus. Una terza famiglia, le *collezioni*, riceve oggetti strutturati: per una nuova velocità si usa `movementGrant`, non una formula che scrive nell’elenco dei movimenti.

## Formule ammesse

Il valore nel JSON è una **stringa**: `"1 + @bab / 4"`, non codice JavaScript. Il risultato è intero. Sono disponibili parentesi, segni unari + e −, negazione `!`, moltiplicazione, divisione intera (tronca verso zero), addizione e sottrazione, confronti `< <= > >= == !=`, congiunzione `&&`, disgiunzione `||`. Questa è anche la precedenza, dalle operazioni unarie a quelle logiche. I confronti valgono 1 o 0. I due operandi logici vengono analizzati e valutati: non usare una guardia logica per proteggere una divisione per zero. Non sono previsti decimali, percentuale/modulo, ternario, funzioni come min/max o lanci di dadi. Per i dadi d’arma usa i campi strutturati. Overflow, formule malformate, divisioni per zero, target mancanti e dipendenze circolari non rappresentano «bonus zero» affidabili.

| Obiettivo | Formula | Verifica |
| --- | --- | --- |
| Prerequisito Forza 13 e BAB +1 | `@str >= 13 && @bab >= 1` | Vera con 13 e 1, falsa con 12 o con BAB 0. |
| Aumento a scaglioni | `1 + @bab / 4` | BAB 3 → 1; BAB 4 → 2. |
| Privilegio di una classe | `@classLevel >= 3` | Nel contesto di quella classe, es. 2 livelli da mago + 1 da guerriero **non** sono 3 livelli da mago. |
| Effetto del lancio | `@casterLevel` | Usabile quando il lancio fornisce un livello dell’incantatore; non presumere che ogni incantesimo concesso ne abbia uno. |

## Cumulo e condizioni

Con `modifierType: "bonus"` è necessario un `bonusType`; con `penalty` va **omesso**. Per una penalità di 2 scrivi l’entità positiva come nel talento [Attacco Poderoso](../../core/sheet/resources/feat-library/p/powerAttack.json): il motore la sottrae. Il tipo non è cosmetico. Nel motore attuale `generic`, `racial`, `dodge` si sommano; `circumstance` distingue le fonti; degli altri bonus dello stesso tipo prevale il maggiore, con tetto 5 per `inherent`. Il fatto che il JSON accetti una categoria non dimostra che la regola la conceda su quella risorsa: scegli il tipo previsto dalla fonte. Per esempio un nuovo mantello resistenza +1 non rende +3 due oggetti da +1 e +2: il contributo effettivo di quel tipo resta +2.

`condition` è una dicitura, per esempio «Contro i non morti»: il totale normale non deve incorporarla. Le variazioni situazionali si leggono nel contesto della prova. Una condizione non verifica automaticamente se il nemico è un non morto. Mantieni identica la dicitura delle fonti che descrivono davvero la stessa situazione. Non usare una condizione al posto di un requisito numerico o di una scelta obbligatoria.

## Destinatari che ricevono contributi

- `baseAttackBonus`: base del bonus di attacco.
- `hp.max`: incremento del massimo PF, non guarigione.
- `savingThrow.fortitude.base`: contributo al valore base del tiro salvezza indicato.
- `savingThrow.reflex.base`: contributo al valore base del tiro salvezza indicato.
- `savingThrow.will.base`: contributo al valore base del tiro salvezza indicato.
- `skill.ranks.max`: budget di gradi investibili, non gradi in una specifica abilità.

## Variabili leggibili su una scheda appena creata

- `@armor.proficiency.heavy`: stato di competenza nella categoria indicata.
- `@armor.proficiency.light`: stato di competenza nella categoria indicata.
- `@armor.proficiency.medium`: stato di competenza nella categoria indicata.
- `@armor.proficiency.shield`: stato di competenza nella categoria indicata.
- `@armor.proficiency.towerShield`: stato di competenza nella categoria indicata.
- `@bab`: bonus di attacco base.
- `@cha`: punteggio della caratteristica.
- `@chaMod`: modificatore del punteggio corrispondente.
- `@con`: punteggio della caratteristica.
- `@conMod`: modificatore del punteggio corrispondente.
- `@dex`: punteggio della caratteristica.
- `@dexMod`: modificatore del punteggio corrispondente.
- `@int`: punteggio della caratteristica.
- `@intMod`: modificatore del punteggio corrispondente.
- `@intPermanent`: Intelligenza senza i modificatori temporanei.
- `@intPermanentMod`: modificatore permanente usato, tra l’altro, per le lingue.
- `@intSkillRanks`: Intelligenza rilevante per il budget dei gradi.
- `@intSkillRanksMod`: modificatore di Intelligenza per il budget, dopo le esclusioni previste.
- `@level`: somma dei livelli nelle classi.
- `@size.stepsFromMedium`: scostamento dalla taglia Media.
- `@str`: punteggio della caratteristica.
- `@strMod`: modificatore del punteggio corrispondente.
- `@wis`: punteggio della caratteristica.
- `@wisMod`: modificatore del punteggio corrispondente.

## Destinatari dei modificatori: elenco della scheda di base

Rilevazione tramite i tre metodi pubblici di una CharacterSheet vuota; **non è una whitelist universale**. Un attacco, una specializzazione o un sistema di magia può registrare altri nomi quando viene creato. Il selettore dell’editor parte da una scheda vuota e integra le due risorse magiche generali `spellcasting.concentration` e `spellcasting.spellPenetration`. Per nomi dipendenti dall’istanza controlla la scheda nella configurazione interessata. Non tradurre le chiavi e non confondere ciò che il menu consente di scrivere con ciò che il regolamento consente di sommare.

### abilityCheck

Prove di caratteristica, diverse dal punteggio stesso.

`abilityCheck.all` · `abilityCheck.cha` · `abilityCheck.con` · `abilityCheck.dex` · `abilityCheck.int` · `abilityCheck.str` · `abilityCheck.wis`

### armorClass

CA, componenti e limiti di Destrezza. Scegli la variante che deve cambiare; controlla normale, contatto e impreparato.

`armorClass.all` · `armorClass.flatFooted` · `armorClass.maxDex.all` · `armorClass.maxDex.armor` · `armorClass.maxDex.load` · `armorClass.maxDex.other` · `armorClass.maxDex.shield` · `armorClass.normal` · `armorClass.reflexive` · `armorClass.solid` · `armorClass.touch`

### attack

Tiro per colpire, generale o per famiglia di attacco. Non sono danni.

`attack.all` · `attack.melee` · `attack.natural` · `attack.projectile` · `attack.ranged` · `attack.thrown` · `attack.unarmed` · `attack.weapon`

### attackRange

Incremento di gittata per la famiglia indicata.

`attackRange.increment.all` · `attackRange.increment.melee` · `attackRange.increment.natural` · `attackRange.increment.projectile` · `attackRange.increment.ranged` · `attackRange.increment.thrown` · `attackRange.increment.unarmed` · `attackRange.increment.weapon` · `attackRange.maximumIncrements.all` · `attackRange.maximumIncrements.melee` · `attackRange.maximumIncrements.natural` · `attackRange.maximumIncrements.projectile` · `attackRange.maximumIncrements.ranged` · `attackRange.maximumIncrements.thrown` · `attackRange.maximumIncrements.unarmed` · `attackRange.maximumIncrements.weapon` · `attackRange.penaltyPerAdditionalIncrement.all` · `attackRange.penaltyPerAdditionalIncrement.melee` · `attackRange.penaltyPerAdditionalIncrement.natural` · `attackRange.penaltyPerAdditionalIncrement.projectile` · `attackRange.penaltyPerAdditionalIncrement.ranged` · `attackRange.penaltyPerAdditionalIncrement.thrown` · `attackRange.penaltyPerAdditionalIncrement.unarmed` · `attackRange.penaltyPerAdditionalIncrement.weapon`

### attackReach

Portata per la famiglia indicata.

`attackReach.maximum.all` · `attackReach.maximum.melee` · `attackReach.maximum.natural` · `attackReach.maximum.projectile` · `attackReach.maximum.ranged` · `attackReach.maximum.thrown` · `attackReach.maximum.unarmed` · `attackReach.maximum.weapon` · `attackReach.minimum.all` · `attackReach.minimum.melee` · `attackReach.minimum.natural` · `attackReach.minimum.projectile` · `attackReach.minimum.ranged` · `attackReach.minimum.thrown` · `attackReach.minimum.unarmed` · `attackReach.minimum.weapon`

### carryingCapacity

Capacità di trasporto, non peso attuale dell’inventario.

`carryingCapacity.strength`

### cha

Punteggio di caratteristica: diverso dal bonus alla sola prova.

`cha`

### combatManeuver

Bonus e difesa delle manovre; distingue all e manovre specifiche.

`combatManeuver.bonus.all` · `combatManeuver.bonus.bullRush` · `combatManeuver.bonus.dirtyTrick` · `combatManeuver.bonus.disarm` · `combatManeuver.bonus.drag` · `combatManeuver.bonus.grapple` · `combatManeuver.bonus.overrun` · `combatManeuver.bonus.reposition` · `combatManeuver.bonus.steal` · `combatManeuver.bonus.sunder` · `combatManeuver.bonus.trip` · `combatManeuver.defense.all` · `combatManeuver.defense.bullRush` · `combatManeuver.defense.dirtyTrick` · `combatManeuver.defense.disarm` · `combatManeuver.defense.drag` · `combatManeuver.defense.grapple` · `combatManeuver.defense.overrun` · `combatManeuver.defense.reposition` · `combatManeuver.defense.steal` · `combatManeuver.defense.sunder` · `combatManeuver.defense.trip`

### con

Punteggio di caratteristica: diverso dal bonus alla sola prova.

`con`

### criticalConfirmation

Tiro di conferma; non altera la minaccia né il moltiplicatore.

`criticalConfirmation.all` · `criticalConfirmation.melee` · `criticalConfirmation.natural` · `criticalConfirmation.projectile` · `criticalConfirmation.ranged` · `criticalConfirmation.thrown` · `criticalConfirmation.unarmed` · `criticalConfirmation.weapon`

### damage

Totale dei danni per la famiglia, distinto dai dadi e dal tiro per colpire.

`damage.all` · `damage.melee` · `damage.natural` · `damage.projectile` · `damage.ranged` · `damage.thrown` · `damage.unarmed` · `damage.weapon` · `damage.weaponRoll`

### dex

Punteggio di caratteristica: diverso dal bonus alla sola prova.

`dex`

### initiative

Modificatori all’iniziativa.

`initiative`

### int

Punteggio di caratteristica: diverso dal bonus alla sola prova.

`int`

### intelligence

Canali permanente e temporaneo dei modificatori di Intelligenza.

`intelligence.permanent` · `intelligence.temporary`

### savingThrow

TS generali o del tipo indicato, non le basi di classe.

`savingThrow.all` · `savingThrow.fortitude` · `savingThrow.reflex` · `savingThrow.will`

### skill

Bonus alla singola abilità o specializzazione.

`skill.acrobatics` · `skill.all` · `skill.appraise` · `skill.armorCheckPenalty` · `skill.bluff` · `skill.climb` · `skill.craft` · `skill.craft.alchemy` · `skill.craft.armor` · `skill.craft.baskets` · `skill.craft.books` · `skill.craft.bows` · `skill.craft.calligraphy` · `skill.craft.carpentry` · `skill.craft.cloth` · `skill.craft.clothing` · `skill.craft.glass` · `skill.craft.jewelry` · `skill.craft.leather` · `skill.craft.locks` · `skill.craft.paintings` · `skill.craft.pottery` · `skill.craft.sculptures` · `skill.craft.ships` · `skill.craft.shoes` · `skill.craft.stonemasonry` · `skill.craft.traps` · `skill.craft.weapons` · `skill.diplomacy` · `skill.disableDevice` · `skill.disguise` · `skill.escapeArtist` · `skill.fly` · `skill.handleAnimal` · `skill.heal` · `skill.intimidate` · `skill.knowledge` · `skill.knowledge.arcana` · `skill.knowledge.dungeoneering` · `skill.knowledge.engineering` · `skill.knowledge.geography` · `skill.knowledge.history` · `skill.knowledge.local` · `skill.knowledge.nature` · `skill.knowledge.nobility` · `skill.knowledge.planes` · `skill.knowledge.religion` · `skill.linguistics` · `skill.perception` · `skill.perform` · `skill.perform.acting` · `skill.perform.comedy` · `skill.perform.dance` · `skill.perform.keyboardInstruments` · `skill.perform.oratory` · `skill.perform.percussionInstruments` · `skill.perform.singing` · `skill.perform.stringInstruments` · `skill.perform.windInstruments` · `skill.profession` · `skill.profession.accountant` · `skill.profession.animalBreeder` · `skill.profession.architect` · `skill.profession.baker` · `skill.profession.boatman` · `skill.profession.brewer` · `skill.profession.butcher` · `skill.profession.caravaner` · `skill.profession.constable` · `skill.profession.cook` · `skill.profession.courtier` · `skill.profession.engineer` · `skill.profession.farmer` · `skill.profession.fisherman` · `skill.profession.forester` · `skill.profession.gambler` · `skill.profession.gardener` · `skill.profession.guide` · `skill.profession.herbalist` · `skill.profession.hunter` · `skill.profession.innkeeper` · `skill.profession.lawyer` · `skill.profession.librarian` · `skill.profession.merchant` · `skill.profession.midwife` · `skill.profession.miller` · `skill.profession.miner` · `skill.profession.pharmacist` · `skill.profession.sailor` · `skill.profession.scribe` · `skill.profession.shepherd` · `skill.profession.soldier` · `skill.profession.stableMaster` · `skill.profession.steward` · `skill.profession.tanner` · `skill.profession.woodcutter` · `skill.ride` · `skill.senseMotive` · `skill.sleightOfHand` · `skill.spellcraft` · `skill.stealth` · `skill.survival` · `skill.swim` · `skill.useMagicDevice`

### skillCheck

Bonus comuni alle prove di abilità.

`skillCheck.cha` · `skillCheck.con` · `skillCheck.dex` · `skillCheck.int` · `skillCheck.str` · `skillCheck.wis`

### speed

Modificatori di velocità, anche per singola modalità.

`speed.all` · `speed.burrow` · `speed.climb` · `speed.fly` · `speed.land` · `speed.swim`

### spellcasting

Calcoli magici comuni registrati dalla scheda.

`spellcasting.concentration` · `spellcasting.spellPenetration`

### str

Punteggio di caratteristica: diverso dal bonus alla sola prova.

`str`

### wis

Punteggio di caratteristica: diverso dal bonus alla sola prova.

`wis`
