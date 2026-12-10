# Classe preferita, repertorio e magia

[Manuale](README.md) · [Strutture annidate](strutture.md) · [Valori ammessi](vocabolario.md)

Ogni blocco è **un effetto**, non un documento da importare. Gli esempi di test presuppongono le risorse create nel test: sostituisci i riferimenti con quelli della tua fonte. I campi elencati sono quelli disponibili, non tutti obbligatori o combinabili. Un campo presente solo negli esempi degli oggetti, `activation`, appartiene al contesto di inventario.

<a id="favoredClassGrant"></a>

### favoredClassGrant — Classe preferita

Amplia le classi preferite ammesse o il numero di scelte. Non concede da solo il beneficio per livello.

Il blocco qui sotto resta leggibile dal parser anche togliendo uno alla volta i singoli campi specifici. Non significa che ogni combinazione abbia un effetto utile.

Campi del modulo: `classes` (Classi; `list.classId`); `additionalChoices` (Scelte aggiuntive; `integer`); `allClasses` (Tutte le classi; `boolean`).

```json
{
  "id": "additionalFavoredClass",
  "type": "favoredClassGrant",
  "additionalChoices": 1
}
```

[Definizione o prova di origine](../../core/sheet/resources/race-library/races/halfElf.json).

<a id="favoredClassBonus"></a>

### favoredClassBonus — Bonus di classe preferita

Il campo facoltativo `choiceGroup` raccoglie più opzioni sotto una voce del selettore. Ogni opzione conserva il proprio nome, ID e conteggio delle scelte.

Offre una scelta per livello della classe preferita appropriata. Ogni gruppo completo di selectionsPerBenefit applica gli effetti una volta.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `description`, `effects`, `name`.

Campi del modulo: `name` (Nome; `text`); `description` (Descrizione; `multiline`); `classes` (Classi; `list.classId`); `effects` (Effetti; `list.benefit`); `replaces` (Sostituisce; `list.favoredBonus`); `selectionsPerBenefit` (Scelte per beneficio; `integer`).

```json
{
  "id": "monkKi",
  "type": "favoredClassBonus",
  "name": "Monaco — +1 punto Ki",
  "classes": [
    "monk"
  ],
  "selectionsPerBenefit": 4,
  "description": "+1 punto Ki. Ehi, appena hai tempo vedi di correggermi se necessario!",
  "effects": [
    {
      "id": "benefit",
      "type": "reminder",
      "message": "+1 punto Ki. Ehi, appena hai tempo vedi di correggermi se necessario!"
    }
  ]
}
```

[Definizione o prova di origine](../../core/sheet/resources/race-library/races/tengu.json).

<a id="spellcastingGrant"></a>

### spellcastingGrant — Sistema di lancio

Crea un sistema di lancio separato. Determina modalità, lista, eventuale caratteristica e formula del livello dell’incantatore; non crea ancora slot o repertorio.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `mode`, `spellListClass`.

Campi del modulo: `mode` (Modalità; `castingMode`); `spellListClass` (Lista di classe; `classId`); `castingAbility` (Caratteristica di lancio; `ability`); `casterLevelExpression` (Formula del livello dell’incantatore; `text`).

```json
{
  "id": "casting",
  "type": "spellcastingGrant",
  "mode": "prepared",
  "spellListClass": "witch"
}
```

[Definizione o prova di origine](../../core/sheet/resources/class-library/classes/witch.json).

<a id="spellGrant"></a>

### spellGrant — Incantesimo concesso

Concede un singolo incantesimo, senza istituire una classe incantatrice. Specifica la disponibilità propria o una riserva condivisa.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `spellId`, `casterLevelExpression`, `usage`. Per una capacità razziale basata sul livello del personaggio usa `"@level"`; per un LI fisso usa una stringa numerica come `"5"`.

Campi del modulo: `spellId` (Incantesimo; `spellId`); `casterLevelExpression` (livello dell’incantatore); `usage` (Utilizzo; `spellUsage`).

```json
{
  "id": "x",
  "type": "spellGrant",
  "casterLevelExpression": "5",
  "spellId": "fireball",
  "usage": {
    "type": "limited",
    "capacity": 2
  }
}
```

[Definizione o prova di origine](../../core/sheet/tests/effect/effect_json_test.cpp).

<a id="abilityBonusSpellSlots"></a>

### abilityBonusSpellSlots — Slot bonus di caratteristica

Concede gli slot bonus di caratteristica per uno specifico livello 1–9 di un sistema esistente; non usarlo per trucchetti.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `castingId`, `spellLevel`.

Campi del modulo: `castingId` (Sistema di lancio; `text`); `spellLevel` (Livello dell’incantesimo; `integer`); `ability` (Caratteristica; `ability`).

```json
{
  "id": "bonusSlots",
  "type": "abilityBonusSpellSlots",
  "castingId": "class.effect.8:sorcerer12:spellcasting7:casting",
  "spellLevel": 1
}
```

[Definizione o prova di origine](../../core/sheet/resources/class-library/classes/sorcerer.json).

<a id="spellSlotGrant"></a>

### spellSlotGrant — Slot incantesimo

Aggiunge capacità giornaliera per uno o più livelli dello stesso gruppo. Il filtro sugli incantesimi è comune; distingue slot di preparazione e di lancio.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `castingId`, `pool`, `slots`.

Campi del modulo: `castingId` (Sistema di lancio; `text`); `pool` (Riserva; `pool`); `slots` (Slot; `list.spellCapacity`); `allowedSpellIds` (Incantesimi ammessi; `list.spellId`).

```json
{
  "id": "slots",
  "type": "spellSlotGrant",
  "castingId": "class.effect.4:bard12:spellcasting7:casting",
  "pool": "casting",
  "slots": [
    {
      "level": 1,
      "capacity": 1
    }
  ]
}
```

[Definizione o prova di origine](../../core/sheet/resources/class-library/classes/bard.json).

<a id="spellRepertoireQuota"></a>

### spellRepertoireQuota — Quota di incantesimi conosciuti

Concede scelte di incantesimi conosciuti, non lanci al giorno. Il giocatore deve ancora riempire la quota.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `castingId`, `quotas`.

Campi del modulo: `castingId` (Sistema di lancio; `text`); `quotas` (Quote; `list.spellCapacity`); `allowedSpellIds` (Incantesimi ammessi; `list.spellId`).

```json
{
  "id": "known",
  "type": "spellRepertoireQuota",
  "castingId": "class.effect.4:bard12:spellcasting7:casting",
  "quotas": [
    {
      "level": 2,
      "capacity": 2
    }
  ]
}
```

[Definizione o prova di origine](../../core/sheet/resources/class-library/classes/bard.json).

<a id="spellRepertoireGrant"></a>

### spellRepertoireGrant — Incantesimi del repertorio

Inserisce direttamente specifici incantesimi nel repertorio. offListLevel dichiara il livello per le eccezioni fuori lista.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `castingId`, `spellIds`.

Campi del modulo: `castingId` (Sistema di lancio; `text`); `spellIds` (Incantesimi; `list.spellId`); `offListLevel` (Livello fuori lista; `integer`).

```json
{
  "id": "bonusSpell",
  "type": "spellRepertoireGrant",
  "castingId": "class.effect.8:sorcerer12:spellcasting7:casting",
  "spellIds": [
    "fly"
  ]
}
```

[Definizione o prova di origine](../../core/sheet/resources/class-library/options/sorcerer.bloodlines.json).

<a id="spellRepertoireList"></a>

### spellRepertoireList — Lista degli incantesimi

Rende disponibile il repertorio dell’intera lista. Non equivale a creare una grande quota da riempire manualmente.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `castingId`.

Campi del modulo: `castingId` (Sistema di lancio; `text`).

```json
{
  "id": "list",
  "type": "spellRepertoireList",
  "castingId": "class.effect.5:druid12:spellcasting7:casting"
}
```

[Definizione o prova di origine](../../core/sheet/resources/class-library/classes/druid.json).

<a id="arcaneFailureContribution"></a>

### arcaneFailureContribution — Fallimento arcano

Registra punti percentuali di fallimento arcano, ad esempio dall’armatura equipaggiata. Non è resistenza agli incantesimi.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `points`.

Campi del modulo: `points` (Punti percentuali; `integer`); `armorCategory` (Categoria di armatura; `armorCategory`); `castingClass` (Classe incantatrice; `classId`); `contributionId` (Contributo interessato; `text`).

```json
{
  "id": "arcaneFailure",
  "activation": "equipped",
  "type": "arcaneFailureContribution",
  "armorCategory": "light",
  "points": 10
}
```

[Definizione o prova di origine](../../core/sheet/resources/item-library/l/leatherArmor.json).

<a id="arcaneFailureAdjustment"></a>

### arcaneFailureAdjustment — Modifica del fallimento arcano

Aggiusta la percentuale del fallimento arcano; filtra per contributo, categoria di armatura o classe se opportuno.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `points`.

Campi del modulo: `points` (Punti percentuali; `integer`); `armorCategory` (Categoria di armatura; `armorCategory`); `castingClass` (Classe incantatrice; `classId`); `contributionId` (Contributo interessato; `text`).

```json
{
  "id": "x",
  "type": "arcaneFailureAdjustment",
  "contributionId": "mail",
  "points": -15
}
```

[Definizione o prova di origine](../../core/sheet/tests/effect/casting_rule_effect_test.cpp).

<a id="arcaneFailureExemption"></a>

### arcaneFailureExemption — Esenzione dal fallimento arcano

Esenta dai contributi di fallimento corrispondenti. Non fornire points e non togliere il contributo a tutte le altre classi.

Il blocco qui sotto resta leggibile dal parser anche togliendo uno alla volta i singoli campi specifici. Non significa che ogni combinazione abbia un effetto utile.

Campi del modulo: `armorCategory` (Categoria di armatura; `armorCategory`); `castingClass` (Classe incantatrice; `classId`); `contributionId` (Contributo interessato; `text`).

```json
{
  "id": "lightArcaneExemption",
  "type": "arcaneFailureExemption",
  "castingClass": "bard",
  "armorCategory": "light"
}
```

[Definizione o prova di origine](../../core/sheet/resources/class-library/classes/bard.json).

<a id="spellLevelOverride"></a>

### spellLevelOverride — Livello di un incantesimo

Cambia il livello effettivo di un incantesimo per il gruppo di slot indicato, non per ogni classe del catalogo.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `castingId`, `groupId`, `spellId`.

Campi del modulo: `castingId` (Sistema di lancio; `text`); `groupId` (Gruppo; `text`); `spellId` (Incantesimo; `spellId`); `level` (Livello; `integer`).

```json
{
  "id": "x",
  "type": "spellLevelOverride",
  "castingId": "caster",
  "groupId": "slots",
  "spellId": "fireball",
  "level": 4
}
```

[Definizione o prova di origine](../../core/sheet/tests/effect/casting_rule_effect_test.cpp).

<a id="preparationCost"></a>

### preparationCost — Costo di preparazione

Richiede più slot per preparare un incantesimo della scuola indicata; il costo riguarda un’unica preparazione collegata.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `castingId`, `school`.

Campi del modulo: `castingId` (Sistema di lancio; `text`); `school` (Scuola; `school`); `requiredSlots` (Slot richiesti; `integer`).

```json
{
  "id": "x",
  "type": "preparationCost",
  "castingId": "caster",
  "school": "evocation",
  "requiredSlots": 2
}
```

[Definizione o prova di origine](../../core/sheet/tests/effect/casting_rule_effect_test.cpp).

<a id="preparationCostExemption"></a>

### preparationCostExemption — Esenzione dal costo di preparazione

Esenta dalla regola di costo con quello specifico ID. Non abolisce tutte le regole di preparazione.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `castingId`, `ruleId`.

Campi del modulo: `castingId` (Sistema di lancio; `text`); `ruleId` (Regola; `text`).

```json
{
  "id": "x",
  "type": "preparationCostExemption",
  "castingId": "caster",
  "ruleId": "cost"
}
```

[Definizione o prova di origine](../../core/sheet/tests/effect/casting_rule_effect_test.cpp).

<a id="preparationCheck"></a>

### preparationCheck — Prova di preparazione

Applica un controllo all’atto della preparazione per gli incantesimi corrispondenti al filtro. Non lo confondere col requisito per apprendere un talento.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `castingId`, `expression`.

Campi del modulo: `castingId` (Sistema di lancio; `text`); `filter` (Filtro; `spellFilter`); `expression` (Formula; `text`).

```json
{
  "id": "x",
  "type": "preparationCheck",
  "castingId": "caster",
  "expression": "@permitted",
  "filter": {
    "schools": [
      "evocation"
    ]
  }
}
```

[Definizione o prova di origine](../../core/sheet/tests/effect/casting_rule_effect_test.cpp).

<a id="preparationCheckExemption"></a>

### preparationCheckExemption — Esenzione dalla prova di preparazione

Esenta dal controllo identificato quando filtro ed espressione lo permettono. checkId è l’ID della regola da neutralizzare.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `castingId`, `checkId`.

Campi del modulo: `castingId` (Sistema di lancio; `text`); `checkId` (Prova; `text`); `filter` (Filtro; `spellFilter`); `expression` (Formula; `text`).

```json
{
  "id": "x",
  "type": "preparationCheckExemption",
  "castingId": "caster",
  "checkId": "check",
  "filter": {
    "spellIds": [
      "fireball"
    ]
  }
}
```

[Definizione o prova di origine](../../core/sheet/tests/effect/casting_rule_effect_test.cpp).

<a id="consumptionExemption"></a>

### consumptionExemption — Esenzione dal consumo

Permette di usare la preparazione senza consumarla nei casi ammessi, per esempio per i trucchetti. Non ricarica tutti gli slot.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `castingId`.

Campi del modulo: `castingId` (Sistema di lancio; `text`); `filter` (Filtro; `spellFilter`); `expression` (Formula; `text`).

```json
{
  "id": "x",
  "type": "consumptionExemption",
  "castingId": "caster",
  "filter": {
    "spellIds": [
      "fireball"
    ]
  }
}
```

[Definizione o prova di origine](../../core/sheet/tests/effect/casting_rule_effect_test.cpp).

<a id="spontaneousConversion"></a>

### spontaneousConversion — Conversione spontanea

Autorizza a sacrificare la preparazione per un incantesimo tra sostituzioni esplicite; dichiara livelli e gruppi di provenienza ammessi.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `castingId`, `groupIds`, `replacements`.

Campi del modulo: `castingId` (Sistema di lancio; `text`); `preparedFilter` (Filtro delle preparazioni; `spellFilter`); `groupIds` (Gruppi; `list.text`); `replacements` (Sostituzioni; `list.spellReplacement`).

```json
{
  "id": "x",
  "type": "spontaneousConversion",
  "castingId": "caster",
  "groupIds": [
    "slots"
  ],
  "replacements": [
    {
      "spellId": "fireball",
      "level": 3
    }
  ]
}
```

[Definizione o prova di origine](../../core/sheet/tests/effect/casting_rule_effect_test.cpp).

<a id="metamagicGrant"></a>

### metamagicGrant — Metamagia

Concede una metamagia in preparazione oppure al lancio. Filtro, costo in slot, grado di verga e riserva non sono intercambiabili.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `castingId`, `metamagic`, `phase`, `poolId`, `slotCost`.

Campi del modulo: `castingId` (Sistema di lancio; `text`); `phase` (Fase; `phase`); `metamagic` (Metamagia; `metamagic`); `filter` (Filtro; `spellFilter`); `elementalEnergy` (Energia elementale; `elementalEnergy`); `slotCost` (Costo in slot; `slotCost`); `rodGrade` (Grado della verga; `rodGrade`); `castingScope` (Lanci interessati; `castingScope`); `poolId` (Riserva di utilizzi; `text`); `uses` (Utilizzi; `integer`).

```json
{
  "id": "x",
  "type": "metamagicGrant",
  "castingId": "caster",
  "phase": "casting",
  "metamagic": "silent",
  "slotCost": "waived",
  "rodGrade": "lesser",
  "poolId": "charges"
}
```

[Definizione o prova di origine](../../core/sheet/tests/effect/casting_rule_effect_test.cpp).

<a id="metamagicMixingPermission"></a>

### metamagicMixingPermission — Combinazione di metamagie

Consente al flessibile di combinare metamagia preparata e metamagia al lancio, eventualmente pagando utilizzi. Non concede da sola una metamagia.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `castingId`.

Campi del modulo: `castingId` (Sistema di lancio; `text`); `filter` (Filtro; `spellFilter`); `poolId` (Riserva di utilizzi; `text`); `uses` (Utilizzi; `integer`).

```json
{
  "id": "x",
  "type": "metamagicMixingPermission",
  "castingId": "flex",
  "poolId": "charges",
  "filter": {
    "spellIds": [
      "fireball"
    ]
  }
}
```

[Definizione o prova di origine](../../core/sheet/tests/effect/casting_rule_effect_test.cpp).
