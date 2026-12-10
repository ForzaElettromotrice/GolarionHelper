# Caratteristiche, competenze, talenti e lingue

[Manuale](README.md) · [Strutture annidate](strutture.md) · [Valori ammessi](vocabolario.md)

Ogni blocco è **un effetto**, non un documento da importare. Gli esempi di test presuppongono le risorse create nel test: sostituisci i riferimenti con quelli della tua fonte. I campi elencati sono quelli disponibili, non tutti obbligatori o combinabili. Un campo presente solo negli esempi degli oggetti, `activation`, appartiene al contesto di inventario.

<a id="modifier"></a>

### modifier — Modificatore

Aggiunge una componente numerica al totale. Scegli la risorsa destinataria e un tipo ammesso; la condizione è testo situazionale, non un interruttore automatico. Una penalità usa la propria convenzione di segno e non ha bonusType.

Un bonus di 1 su `untrained.skill.spellcraft` rende Sapienza Magica utilizzabile senza gradi. Il campo `condition` può limitare il permesso a una prova specifica. Per tutte le Conoscenze insieme usa `untrained.skill.knowledge`. Un bonus su `languages.linguistics.extraPerRank` concede lingue aggiuntive per ogni grado investito in Linguistica.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `description`, `expression`, `modifierType`, `resource`.

Campi del modulo: `resource` (Bersaglio; `resource`); `description` (Descrizione; `multiline`); `modifierType` (Operazione; `modifierType`); `bonusType` (Tipo di bonus; `bonusType`); `expression` (Formula; `text`); `condition` (Condizione; `text`); `skillRankBudget` (Calcolo dei gradi di abilità; `skillRankBudget`).

```json
{
  "id": "cha",
  "type": "modifier",
  "resource": "cha",
  "description": "Tratto razziale",
  "modifierType": "penalty",
  "expression": "2"
}
```

[Definizione o prova di origine](../../core/sheet/resources/race-library/races/android.json).

<a id="bonusTypeExclusion"></a>

### bonusTypeExclusion — Escludi un tipo di bonus

Il campo `bonusType` seleziona la categoria da escludere dai totali di tutta la scheda. Il dettaglio del modificatore mostra la fonte che lo esclude. Quando viene rimossa l’ultima esclusione per quella categoria, i bonus ancora presenti tornano a contribuire.

```json
{"id": "morale", "type": "bonusTypeExclusion", "bonusType": "morale"}
```

<a id="reminder"></a>

### reminder — Promemoria

Fa comparire un messaggio finché la fonte è presente. Non modifica valori, non blocca un livello e non controlla che il giocatore esegua la regola.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `message`.

Campi del modulo: `message` (Testo del promemoria; `multiline`).

```json
{
  "id": "benefit",
  "type": "reminder",
  "message": "+1 punto Ki. Ehi, appena hai tempo vedi di correggermi se necessario!"
}
```

[Definizione o prova di origine](../../core/sheet/resources/race-library/races/tengu.json).

<a id="contribution"></a>

### contribution — Contributo

Alimenta una somma registrata dal sottosistema, senza categoria di bonus. Usalo per un incremento di budget o base: non per aggirare le regole di cumulo dei modificatori.

Un contributo di 1 su `condition.negativeLevels.preventHitPointLoss` protegge dalla perdita di PF dovuta ai livelli negativi.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `expression`, `resource`.

Campi del modulo: `resource` (Bersaglio; `contributionResource`); `expression` (Formula; `text`).

```json
{
  "id": "ranks",
  "type": "contribution",
  "resource": "skill.ranks.max",
  "expression": "@level"
}
```

[Definizione o prova di origine](../../core/sheet/resources/race-library/races/halfOrc.json).

<a id="featGrant"></a>

### featGrant — Talento concesso

Concede un talento identificato dal catalogo. Non rappresenta uno slot in cui scegliere liberamente; verifica le limitazioni per talenti con scelte.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `featId`.

Campi del modulo: `featId` (Talento; `featId`).

```json
{
  "id": "bonusFeat",
  "type": "featGrant",
  "featId": "eschewMaterials"
}
```

[Definizione o prova di origine](../../core/sheet/resources/class-library/classes/sorcerer.json).

<a id="featSlotGrant"></a>

### featSlotGrant — Slot talento

Apre uno slot; il personaggio dovrà scegliere il talento. Il filtro può ammettere tutti, una categoria o ID precisi e limitare le opzioni interne. minimumCharacterLevel ritarda la disponibilità.

Il blocco qui sotto resta leggibile dal parser anche togliendo uno alla volta i singoli campi specifici. Non significa che ogni combinazione abbia un effetto utile.

Campi del modulo: `filter` (Filtro; `featFilter`); `minimumCharacterLevel` (Livello minimo del personaggio; `integer`).

```json
{
  "id": "bonusFeat",
  "type": "featSlotGrant",
  "minimumCharacterLevel": 1
}
```

[Definizione o prova di origine](../../core/sheet/resources/race-library/races/human.json).

<a id="featPrerequisiteAlternative"></a>

### featPrerequisiteAlternative — Prerequisito alternativo

Offre un calcolo alternativo di una variabile durante la verifica di un prerequisito, eventualmente solo per certi talenti. Non modifica il BAB reale né esenta da tutti i requisiti.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `expression`, `target`.

Campi del modulo: `target` (Bersaglio; `target`); `expression` (Formula; `text`); `filter` (Filtro; `featFilter`).

```json
{
  "id": "x",
  "type": "featPrerequisiteAlternative",
  "target": "bab",
  "expression": "@level",
  "filter": {
    "kind": "any"
  }
}
```

[Definizione o prova di origine](../../core/sheet/tests/effect/effect_json_test.cpp).

<a id="proficiencyGrant"></a>

### proficiencyGrant — Competenza

Dichiara la competenza in un’arma precisa, una categoria d’armi o un gruppo di armature. Specifica il caso pertinente, non un bonus numerico compensativo.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `armorCategory`.

Campi del modulo: `weaponId` (Arma; `text`); `weaponCategory` (Categoria di arma; `weaponCategory`); `armorCategory` (Categoria di armatura; `armorCategory`).

```json
{
  "id": "training",
  "type": "proficiencyGrant",
  "armorCategory": "light"
}
```

[Definizione o prova di origine](../../core/sheet/resources/feat-library/a/armorProficiencyLight.json).

<a id="creatureTypeGrant"></a>

### Tipo e sottotipo di creatura

Usa `creatureTypeGrant` per il tipo e `creatureSubtypeGrant` per il sottotipo. Specifica il tipo di appartenenza anche sul sottotipo. Ogni registrazione appartiene alla fonte che la concede. La scheda la rimuove quando la fonte smette di applicarsi.

Per un esterno nativo:

```json
[
  {"id":"type","type":"creatureTypeGrant","creatureType":"outsider"},
  {"id":"subtype","type":"creatureSubtypeGrant","creatureType":"outsider","creatureSubtype":"native"}
]
```

Per una classificazione aggiuntiva come Umanoide (umano), imposta `classificationScope` a `countsAs` su entrambe le registrazioni. Il valore predefinito è `actual`. La distinzione appare nella sezione Razza. I singoli incantesimi e prerequisiti richiedono un controllo dedicato per utilizzare questi dati.

<a id="senseGrant"></a>

### senseGrant — Senso

Registra un senso strutturato. Il raggio, quando pertinente, è in quadretti; una condizione testuale precisa quando è utilizzabile.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `sense`.

Campi del modulo: `sense` (Senso; `sense`); `rangeUnits` (Portata in unità; `integer`); `condition` (Condizione; `text`).

```json
{
  "id": "lowLightVision",
  "type": "senseGrant",
  "sense": "lowLightVision"
}
```

[Definizione o prova di origine](../../core/sheet/resources/race-library/races/reptoid.json).

<a id="languageGrant"></a>

### languageGrant — Lingua

Aggiunge direttamente una lingua conosciuta: non consuma la scelta di una lingua appresa.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `languageId`.

Campi del modulo: `languageId` (Lingua; `text`).

```json
{
  "id": "gug",
  "type": "languageGrant",
  "languageId": "gug"
}
```

[Definizione o prova di origine](../../core/sheet/resources/race-library/races/halfling.json).

<a id="languageOptions"></a>

### languageOptions — Lingue selezionabili

Amplia le lingue selezionabili per una determinata origine. Non insegna automaticamente l’intera lista e non crea gradi in Linguistica.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `languageIds`, `origin`.

Campi del modulo: `origin` (Origine; `languageOrigin`); `languageIds` (Lingue; `list.text`).

```json
{
  "id": "intelligence",
  "type": "languageOptions",
  "origin": "intelligence",
  "languageIds": [
    "common"
  ]
}
```

[Definizione o prova di origine](../../core/sheet/resources/race-library/races/drider.json).

<a id="skillRankGrant"></a>

### skillRankGrant — Gradi di abilità

Concede gradi in un’abilità o in una specializzazione. Conta il maggiore fra investimento e concessione, senza spendere il budget del giocatore.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `expression`, `skill`, `specializationId`.

Campi del modulo: `skill` (Abilità; `skill`); `expression` (Formula; `text`); `specializationId` (Specializzazione; `text`).

```json
{
  "id": "x",
  "type": "skillRankGrant",
  "skill": "skill.craft",
  "specializationId": "alchemy",
  "expression": "@level"
}
```

[Definizione o prova di origine](../../core/sheet/tests/effect/effect_json_test.cpp).

<a id="classSkillGrant"></a>

### classSkillGrant — Abilità di classe

Registra l’abilità come abilità di classe. Non investe un grado, né rende utilizzabile da non addestrato un tiro che richiede addestramento.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `resource`.

Campi del modulo: `resource` (Bersaglio; `text`).

```json
{
  "id": "grant",
  "type": "classSkillGrant",
  "resource": "skill.swim"
}
```

[Definizione o prova di origine](../../core/sheet/resources/class-library/archetypes/paladin.archetype.c5034ca19d70.json).

<a id="abilityReplacement"></a>

### abilityReplacement — Sostituzione di caratteristica

Sostituisce un punteggio di caratteristica allo stadio indicato. Un valore finale fisso non equivale a sommare la differenza al valore base.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `ability`, `expression`, `stage`.

Campi del modulo: `ability` (Caratteristica; `ability`); `stage` (Fase della sostituzione; `stage`); `expression` (Formula; `text`); `requirements` (Prerequisiti; `list.ruleRequirement`).

```json
{
  "id": "example",
  "type": "abilityReplacement",
  "ability": "str",
  "stage": "final",
  "expression": "0"
}
```

[Definizione o prova di origine](../../core/sheet/tests/effect/collection_effect_test.cpp).

<a id="skillAbilityReplacement"></a>

### skillAbilityReplacement — Caratteristica di un’abilità

Cambia la caratteristica associata alla prova dell’abilità indicata. Non riassegnare o duplicare i gradi.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `ability`, `resource`.

Campi del modulo: `resource` (Bersaglio; `text`); `ability` (Caratteristica; `ability`).

```json
{
  "id": "ability0",
  "type": "skillAbilityReplacement",
  "resource": "skill.linguistics",
  "ability": "wis"
}
```

[Definizione o prova di origine](../../core/sheet/resources/class-library/archetypes/monk.archetype.53dae09109a1.json).

<a id="initiativeAbilityReplacement"></a>

### initiativeAbilityReplacement — Caratteristica dell’iniziativa

Fa usare la caratteristica indicata per l’iniziativa: non aggiunge una seconda volta il modificatore normale.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `ability`.

Campi del modulo: `ability` (Caratteristica; `ability`).

```json
{
  "id": "example",
  "type": "initiativeAbilityReplacement",
  "ability": "int"
}
```

[Definizione o prova di origine](../../core/sheet/tests/effect/collection_effect_test.cpp).

<a id="savingThrowAbilityReplacement"></a>

### savingThrowAbilityReplacement — Caratteristica di un tiro salvezza

Cambia la caratteristica di un solo tiro salvezza. La progressione base della classe rimane distinta.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `ability`, `savingThrow`.

Campi del modulo: `savingThrow` (Tiro salvezza; `savingThrow`); `ability` (Caratteristica; `ability`).

```json
{
  "id": "ability",
  "type": "savingThrowAbilityReplacement",
  "savingThrow": "will",
  "ability": "cha"
}
```

[Definizione o prova di origine](../../core/sheet/resources/class-library/archetypes/cleric.archetype.c4ba70fbf503.json).

<a id="combatManeuverAbilityReplacement"></a>

### combatManeuverAbilityReplacement — Caratteristica di una manovra

Cambia la caratteristica applicata alla risorsa di manovra individuata da resource; distinguere attacco di manovra e difesa.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `ability`, `resource`.

Campi del modulo: `resource` (Bersaglio; `text`); `ability` (Caratteristica; `ability`).

```json
{
  "id": "dexterity",
  "type": "combatManeuverAbilityReplacement",
  "resource": "combatManeuver.bonus.all",
  "ability": "dex"
}
```

[Definizione o prova di origine](../../core/sheet/resources/feat-library/a/agileManeuvers.json).

<a id="combatManeuverDexteritySuppression"></a>

### combatManeuverDexteritySuppression — Soppressione della Destrezza alla DMC

Sopprime il contributo di Destrezza alla difesa da manovra. Non cambia la Destrezza sulla scheda.

Il blocco qui sotto resta leggibile dal parser anche togliendo uno alla volta i singoli campi specifici. Non significa che ogni combinazione abbia un effetto utile.

Nessun campo specifico oltre a `type` e `id`.

```json
{
  "id": "example",
  "type": "combatManeuverDexteritySuppression"
}
```

[Definizione o prova di origine](../../core/sheet/tests/effect/collection_effect_test.cpp).

<a id="armorClassAbilityReplacement"></a>

### armorClassAbilityReplacement — Caratteristica della CA

Sostituisce la caratteristica usata dalla CA. Limiti e soppressioni si modellano separatamente.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `ability`.

Campi del modulo: `ability` (Caratteristica; `ability`).

```json
{
  "id": "example",
  "type": "armorClassAbilityReplacement",
  "ability": "wis"
}
```

[Definizione o prova di origine](../../core/sheet/tests/effect/collection_effect_test.cpp).

<a id="armorClassAbilitySuppression"></a>

### armorClassAbilitySuppression — Soppressione della caratteristica alla CA

Sopprime la caratteristica alla CA per una causa codificata, per esempio un attaccante invisibile.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `cause`.

Campi del modulo: `cause` (Causa; `cause`).

```json
{
  "id": "example",
  "type": "armorClassAbilitySuppression",
  "cause": "invisibleAttacker"
}
```

[Definizione o prova di origine](../../core/sheet/tests/effect/collection_effect_test.cpp).

<a id="armorClassDexterityRetention"></a>

### armorClassDexterityRetention — Mantenimento della Destrezza alla CA

Consente di conservare il contributo contro le cause elencate. Non dà immunità alla condizione o agli altri suoi effetti.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `causes`.

Campi del modulo: `causes` (Cause; `list.retentionCause`).

```json
{
  "id": "dexterityRetention",
  "type": "armorClassDexterityRetention",
  "causes": [
    "flatFooted"
  ]
}
```

[Definizione o prova di origine](../../core/sheet/resources/class-library/classes/unchainedBarbarian.json).

<a id="maximumDexterityLimit"></a>

### maximumDexterityLimit — Limite di Destrezza

Impone un tetto al contributo di Destrezza per la fonte indicata. Non riduce il punteggio di Destrezza.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `expression`, `limitType`.

Campi del modulo: `limitType` (Tipo di limite; `limitType`); `expression` (Formula; `text`).

```json
{
  "id": "maxDex",
  "activation": "equipped",
  "type": "maximumDexterityLimit",
  "limitType": "armor",
  "expression": "6"
}
```

[Definizione o prova di origine](../../core/sheet/resources/item-library/l/leatherArmor.json).

<a id="armorCheckPenalty"></a>

### armorCheckPenalty — Penalità di armatura alla prova

Registra la penalità di armatura alle prove pertinenti. Inserisci l’entità della penalità come nell’esempio, non una seconda penalità manuale su ogni abilità.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `expression`.

Campi del modulo: `expression` (Formula; `text`); `armorCategory` (Categoria di armatura; `armorCategory`).

```json
{
  "id": "checkPenalty",
  "activation": "equipped",
  "type": "armorCheckPenalty",
  "armorCategory": "light",
  "expression": "0"
}
```

[Definizione o prova di origine](../../core/sheet/resources/item-library/l/leatherArmor.json).
