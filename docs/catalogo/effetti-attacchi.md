# Attacchi e routine

[Manuale](README.md) · [Strutture annidate](strutture.md) · [Valori ammessi](vocabolario.md)

Ogni blocco è **un effetto**, non un documento da importare. Gli esempi di test presuppongono le risorse create nel test: sostituisci i riferimenti con quelli della tua fonte. I campi elencati sono quelli disponibili, non tutti obbligatori o combinabili. Un campo presente solo negli esempi degli oggetti, `activation`, appartiene al contesto di inventario.

<a id="strikeGrant"></a>

### strikeGrant — Attacco

Crea un attacco assegnabile a una routine: modalità, canali d’uso, tag, critico, portata/gittata, requisiti e componenti di danno. Non crea di per sé la routine.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `ability`, `damageAbilityRule`, `damageComponents`, `mode`, `name`, `naturalAttackClassification`, `reach`, `tags`.

Campi del modulo: `name` (Nome; `text`); `mode` (Modalità; `attackMode`); `usageChannels` (Canali di utilizzo; `list.text`); `preferredForChannel` (Preferito per il canale; `boolean`); `tags` (Etichette; `list.attackTag`); `naturalAttackClassification` (Classificazione dell’attacco naturale; `naturalAttackClassification`); `weaponId` (Arma; `text`); `weaponCategory` (Categoria di arma; `weaponCategory`); `weaponWeight` (Categoria di peso dell’arma; `weaponWeight`); `ability` (Caratteristica; `ability`); `damageAbilityRule` (Caratteristica ai danni; `damageAbilityRule`); `criticalThreatMinimum` (Soglia di minaccia; `integer`); `criticalMultiplier` (Moltiplicatore del critico; `integer`); `defense` (Difesa bersaglio; `defense`); `reach` (Portata; `reach`); `range` (Gittata; `range`); `damageComponents` (Componenti del danno; `list.damageComponent`); `requirements` (Prerequisiti; `list.ruleRequirement`).

```json
{
  "id": "bite",
  "type": "strikeGrant",
  "name": "Morso",
  "mode": "melee",
  "tags": [
    "natural"
  ],
  "naturalAttackClassification": "primary",
  "usageChannels": [
    "mouth"
  ],
  "ability": "str",
  "damageAbilityRule": "full",
  "reach": {
    "maximumUnits": 1
  },
  "damageComponents": [
    {
      "id": "base",
      "role": "base",
      "dice": {
        "diceCount": 1,
        "dieSize": 4
      },
      "types": [
        "piercing"
      ],
      "typeMode": "all",
      "criticalRule": "multiplied"
    }
  ]
}
```

[Definizione o prova di origine](../../core/sheet/resources/race-library/races/halfOrc.json).

<a id="attackRoutine"></a>

### attackRoutine — Routine di attacco

Crea una definizione di routine legata a un’azione e dotata di slot. Lo slot è una scelta di attacco, non necessariamente un singolo tiro nella sequenza.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `actionId`, `name`, `slots`.

Campi del modulo: `name` (Nome; `text`); `actionId` (Azione; `text`); `slots` (Slot; `list.routineSlot`).

```json
{
  "id": "example",
  "type": "attackRoutine",
  "name": "Test",
  "actionId": "attack",
  "slots": [
    {
      "id": "main",
      "name": "Attacco",
      "selectionMode": "chooseOne",
      "strikeUsage": "default",
      "progressions": [
        {
          "kind": "fixed",
          "countExpression": "1"
        }
      ]
    }
  ]
}
```

[Definizione o prova di origine](../../core/sheet/tests/effect/collection_effect_test.cpp).

<a id="routineProgressionGrant"></a>

### routineProgressionGrant — Progressione di una routine

Aggiunge una progressione a uno slot della routine indicata, per esempio un attacco ulteriore; non aumentare il BAB globale.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `progression`, `routineId`, `slotId`.

Campi del modulo: `routineId` (Routine; `text`); `slotId` (Slot; `text`); `progression` (Progressione; `progression`).

```json
{
  "id": "extraWeaponAttack",
  "type": "routineProgressionGrant",
  "routineId": "base.fullAttack",
  "slotId": "weapon",
  "progression": {
    "kind": "fixed",
    "countExpression": "1",
    "attackBonusAdjustmentExpression": "0"
  }
}
```

[Definizione o prova di origine](../../core/sheet/resources/spell-library/d/divinePower.json).

<a id="routineAttackBonusAdjustment"></a>

### routineAttackBonusAdjustment — Bonus di attacco della routine

Modifica il tiro per colpire nella routine o nello slot indicato. Le condizioni sulle assegnazioni permettono di limitarlo alla configurazione effettiva.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `expression`, `routineId`.

Campi del modulo: `routineId` (Routine; `text`); `slotId` (Slot; `text`); `expression` (Formula; `text`); `requirements` (Prerequisiti; `list.assignment`).

```json
{
  "id": "example",
  "type": "routineAttackBonusAdjustment",
  "routineId": "base.fullAttack",
  "slotId": "weapon",
  "expression": "-2",
  "requirements": [
    {
      "slotId": "weapon",
      "requiredTag": "weapon"
    }
  ]
}
```

[Definizione o prova di origine](../../core/sheet/tests/effect/collection_effect_test.cpp).

<a id="handUsagePermission"></a>

### handUsagePermission — Impugnatura consentita

Autorizza una particolare impugnatura dell’attacco; può essere circoscritta a routine, slot e requisiti. Non equipaggia materialmente l’oggetto.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `handUsage`, `strikeGrantId`.

Campi del modulo: `strikeGrantId` (Attacco concesso; `text`); `handUsage` (Impugnatura; `handUsage`); `routineId` (Routine; `text`); `slotId` (Slot; `text`); `requirements` (Prerequisiti; `list.ruleRequirement`).

```json
{
  "id": "grip",
  "type": "handUsagePermission",
  "strikeGrantId": "weapon",
  "handUsage": "oneHanded"
}
```

[Definizione o prova di origine](../../core/sheet/tests/effect/effect_json_test.cpp).

<a id="strikeWeaponWeightAdjustment"></a>

### strikeWeaponWeightAdjustment — Categoria di peso dell’arma

Riclassifica il peso dell’arma ai fini del calcolo indicato, non modifica i grammi dell’oggetto in inventario.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `purpose`, `resource`, `weaponWeight`.

Campi del modulo: `resource` (Bersaglio; `text`); `purpose` (Ambito; `purpose`); `weaponWeight` (Categoria di peso dell’arma; `weaponWeight`).

```json
{
  "id": "example",
  "type": "strikeWeaponWeightAdjustment",
  "resource": "attack.all",
  "purpose": "twoWeaponFighting",
  "weaponWeight": "light"
}
```

[Definizione o prova di origine](../../core/sheet/tests/effect/collection_effect_test.cpp).

<a id="strikeUsageAdjustment"></a>

### strikeUsageAdjustment — Uso dell’attacco

Cambia come viene usato un attacco, inclusi trattamento come naturale secondario, penalità e frazione della caratteristica ai danni.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `attackPenaltyExpression`, `resource`, `usage`.

Campi del modulo: `resource` (Bersaglio; `text`); `usage` (Utilizzo; `strikeUsage`); `attackPenaltyExpression` (Formula della penalità di attacco; `text`); `damageAbilityRule` (Caratteristica ai danni; `damageAbilityRule`).

```json
{
  "id": "example",
  "type": "strikeUsageAdjustment",
  "resource": "attack.all",
  "usage": "naturalSecondary",
  "attackPenaltyExpression": "2"
}
```

[Definizione o prova di origine](../../core/sheet/tests/effect/collection_effect_test.cpp).

<a id="attackAbilityReplacement"></a>

### attackAbilityReplacement — Caratteristica al tiro per colpire

Cambia la caratteristica al tiro per colpire per il bersaglio tecnico specificato; non cambia automaticamente i danni.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `ability`, `resource`.

Campi del modulo: `resource` (Bersaglio; `text`); `ability` (Caratteristica; `ability`).

```json
{
  "id": "example",
  "type": "attackAbilityReplacement",
  "resource": "attack.all",
  "ability": "dex"
}
```

[Definizione o prova di origine](../../core/sheet/tests/effect/collection_effect_test.cpp).

<a id="damageAbilityReplacement"></a>

### damageAbilityReplacement — Caratteristica ai danni

Cambia la caratteristica ai danni, non il tiro per colpire. La regola che ne moltiplica il modificatore è distinta.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `ability`, `resource`.

Campi del modulo: `resource` (Bersaglio; `text`); `ability` (Caratteristica; `ability`).

```json
{
  "id": "example",
  "type": "damageAbilityReplacement",
  "resource": "damage.all",
  "ability": "dex"
}
```

[Definizione o prova di origine](../../core/sheet/tests/effect/collection_effect_test.cpp).

<a id="attackRequirement"></a>

### attackRequirement — Requisito di attacco

Aggiunge una verifica necessaria per usare l’attacco. failureReason deve spiegare al giocatore il motivo dell’indisponibilità.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `expression`, `failureReason`, `resource`.

Campi del modulo: `resource` (Bersaglio; `text`); `expression` (Formula; `text`); `failureReason` (Motivo del mancato requisito; `text`); `condition` (Condizione; `text`).

```json
{
  "id": "example",
  "type": "attackRequirement",
  "resource": "attack.all",
  "expression": "1",
  "failureReason": "Test"
}
```

[Definizione o prova di origine](../../core/sheet/tests/effect/collection_effect_test.cpp).

<a id="attackDefenseReplacement"></a>

### attackDefenseReplacement — Difesa bersaglio dell’attacco

Seleziona una difesa diversa per l’attacco, per esempio contatto. Non modifica la CA numerica del destinatario.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `defense`, `resource`.

Campi del modulo: `resource` (Bersaglio; `text`); `defense` (Difesa bersaglio; `defense`); `condition` (Condizione; `text`).

```json
{
  "id": "example",
  "type": "attackDefenseReplacement",
  "resource": "attack.all",
  "defense": "touch"
}
```

[Definizione o prova di origine](../../core/sheet/tests/effect/collection_effect_test.cpp).

<a id="attackDistanceAdjustment"></a>

### attackDistanceAdjustment — Distanza dell’attacco

Cambia un limite o moltiplicatore di distanza dell’attacco interessato; non è un controllo della posizione del token sulla mappa.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `adjustment`, `expression`, `resource`.

Campi del modulo: `resource` (Bersaglio; `text`); `adjustment` (Tipo di modifica; `distanceAdjustment`); `expression` (Formula; `text`); `condition` (Condizione; `text`).

```json
{
  "id": "example",
  "type": "attackDistanceAdjustment",
  "resource": "attack.rangeIncrement",
  "adjustment": "multiplier",
  "expression": "2"
}
```

[Definizione o prova di origine](../../core/sheet/tests/effect/collection_effect_test.cpp).

<a id="criticalAdjustment"></a>

### criticalAdjustment — Modifica del critico

Interviene sull’intervallo di minaccia o sul moltiplicatore del critico. Non sommare lo stesso valore sia all’attacco sia ai danni.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `adjustment`, `expression`, `resource`.

Campi del modulo: `resource` (Bersaglio; `text`); `adjustment` (Tipo di modifica; `criticalAdjustment`); `expression` (Formula; `text`); `maximumMultiplier` (Moltiplicatore massimo; `integer`); `condition` (Condizione; `text`).

```json
{
  "id": "example",
  "type": "criticalAdjustment",
  "resource": "attack.all",
  "adjustment": "threatRangeMultiplier",
  "expression": "2"
}
```

[Definizione o prova di origine](../../core/sheet/tests/effect/collection_effect_test.cpp).

<a id="damageComponentGrant"></a>

### damageComponentGrant — Componente di danno

Aggiunge una componente di danno autonoma, eventualmente solo in presenza di una componente base. Configura tipi e comportamento sul critico.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `component`, `resource`.

Campi del modulo: `resource` (Bersaglio; `text`); `component` (Componente di danno; `damageComponent`); `requiredBaseComponentId` (Componente base richiesta; `text`).

```json
{
  "id": "energy",
  "type": "damageComponentGrant",
  "resource": "damage.natural",
  "requiredBaseComponentId": "draconicClaw",
  "component": {
    "id": "draconicEnergy",
    "role": "additional",
    "dice": {
      "diceCount": 1,
      "dieSize": 6
    },
    "types": [
      "cold"
    ],
    "typeMode": "all",
    "criticalRule": "notMultiplied"
  }
}
```

[Definizione o prova di origine](../../core/sheet/resources/class-library/options/sorcerer.bloodlines.json).

<a id="damageDiceAdjustment"></a>

### damageDiceAdjustment — Modifica dei dadi di danno

Modifica i dadi della componente selezionata per ruolo, origine o ID; usa set per fissarli e le altre modalità per modificarne la progressione o il numero.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `adjustment`, `expression`, `origin`, `resource`, `role`.

Campi del modulo: `resource` (Bersaglio; `text`); `role` (Ruolo; `role`); `origin` (Origine; `damageOrigin`); `componentGrantId` (Concessione della componente; `text`); `componentId` (Componente; `text`); `adjustment` (Tipo di modifica; `diceAdjustment`); `expression` (Formula; `text`); `dice` (Dadi; `dice`); `condition` (Condizione; `text`).

```json
{
  "id": "clawDice",
  "type": "damageDiceAdjustment",
  "resource": "damage.natural",
  "role": "base",
  "origin": "intrinsic",
  "componentId": "draconicClaw",
  "adjustment": "progressionSteps",
  "expression": "@size.stepsFromMedium + (@classLevel >= 7) + ((@size.stepsFromMedium == -4) * (@classLevel < 7))"
}
```

[Definizione o prova di origine](../../core/sheet/resources/class-library/options/sorcerer.bloodlines.json).
