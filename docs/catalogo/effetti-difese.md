# Difese, salute e condizioni

[Manuale](README.md) · [Strutture annidate](strutture.md) · [Valori ammessi](vocabolario.md)

Ogni blocco è **un effetto**, non un documento da importare. Gli esempi di test presuppongono le risorse create nel test: sostituisci i riferimenti con quelli della tua fonte. I campi elencati sono quelli disponibili, non tutti obbligatori o combinabili. Un campo presente solo negli esempi degli oggetti, `activation`, appartiene al contesto di inventario.

<a id="immunity"></a>

### immunity — Immunità

Registra un’immunità identificabile; name è il testo visibile e applicability precisa le circostanze. Non sostituisce un controllo dell’intera scena.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `name`, `targetId`.

Campi del modulo: `targetId` (Bersaglio; `text`); `name` (Nome; `text`); `applicability` (Quando si applica; `text`).

```json
{
  "id": "fear",
  "type": "immunity",
  "targetId": "fear",
  "name": "Paura"
}
```

[Definizione o prova di origine](../../core/sheet/resources/race-library/races/android.json).

<a id="energyResistance"></a>

### energyResistance — Resistenza all’energia

Fornisce un valore di resistenza contro una sola energia. I tag servono a identificarne la fonte per ulteriori modifiche.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `energy`, `expression`.

Campi del modulo: `energy` (Energia; `energy`); `expression` (Formula; `text`); `tags` (Etichette; `list.text`).

```json
{
  "id": "cold",
  "type": "energyResistance",
  "energy": "cold",
  "expression": "5"
}
```

[Definizione o prova di origine](../../core/sheet/resources/race-library/races/yaddithian.json).

<a id="energyResistanceAdjustment"></a>

### energyResistanceAdjustment — Modifica della resistenza all’energia

Altera le resistenze corrispondenti al selettore. Per concedere una resistenza dove non esiste usare energyResistance.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `expression`, `stackingGroup`.

Campi del modulo: `selector` (Criteri di applicazione; `energySelector`); `expression` (Formula; `text`); `stackingGroup` (Gruppo di cumulabilità; `text`).

```json
{
  "id": "example",
  "type": "energyResistanceAdjustment",
  "expression": "5",
  "stackingGroup": "test"
}
```

[Definizione o prova di origine](../../core/sheet/tests/effect/collection_effect_test.cpp).

<a id="energyVulnerability"></a>

### energyVulnerability — Vulnerabilità all’energia

Registra vulnerabilità al tipo di energia; per un malus a un tiro in una circostanza usare invece modifier con condition.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `energy`.

Campi del modulo: `energy` (Energia; `energy`); `applicability` (Quando si applica; `text`).

```json
{
  "id": "fire",
  "type": "energyVulnerability",
  "energy": "fire"
}
```

[Definizione o prova di origine](../../core/sheet/resources/race-library/races/gillman.json).

<a id="spellResistance"></a>

### spellResistance — Resistenza agli incantesimi

Concede resistenza agli incantesimi con valore calcolato e applicabilità. canBeLowered descrive se la fonte può essere abbassata.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `expression`.

Campi del modulo: `expression` (Formula; `text`); `applicability` (Quando si applica; `text`); `canBeLowered` (Può essere abbassata; `boolean`); `tags` (Etichette; `list.text`).

```json
{
  "id": "resistance",
  "type": "spellResistance",
  "expression": "8+@level"
}
```

[Definizione o prova di origine](../../core/sheet/resources/race-library/races/munavri.json).

<a id="spellResistanceAdjustment"></a>

### spellResistanceAdjustment — Modifica della resistenza agli incantesimi

Modifica una RI già concessa, eventualmente selezionata per fonte o tag. Non è un bonus alla prova dell’incantatore per superarla.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `expression`, `stackingGroup`.

Campi del modulo: `selector` (Criteri di applicazione; `defenseSelector`); `expression` (Formula; `text`); `stackingGroup` (Gruppo di cumulabilità; `text`); `applicability` (Quando si applica; `text`).

```json
{
  "id": "example",
  "type": "spellResistanceAdjustment",
  "expression": "2",
  "stackingGroup": "test"
}
```

[Definizione o prova di origine](../../core/sheet/tests/effect/collection_effect_test.cpp).

<a id="fastHealing"></a>

### fastHealing — Guarigione rapida

Dichiara guarigione rapida, entità e applicabilità. Non esiste un orologio che chiami heal ogni round.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `expression`.

Campi del modulo: `expression` (Formula; `text`); `applicability` (Quando si applica; `text`); `stackingGroup` (Gruppo di cumulabilità; `text`); `tags` (Etichette; `list.text`).

```json
{
  "id": "example",
  "type": "fastHealing",
  "expression": "3"
}
```

[Definizione o prova di origine](../../core/sheet/tests/effect/collection_effect_test.cpp).

<a id="regeneration"></a>

### regeneration — Rigenerazione

Dichiara rigenerazione, quantità e ciò che la interrompe. L’interruzione è descrittiva; non simula i danni in arrivo.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `expression`.

Campi del modulo: `expression` (Formula; `text`); `interruption` (Interruzione; `text`); `applicability` (Quando si applica; `text`); `tags` (Etichette; `list.text`).

```json
{
  "id": "example",
  "type": "regeneration",
  "expression": "5",
  "interruption": "Fuoco"
}
```

[Definizione o prova di origine](../../core/sheet/tests/effect/collection_effect_test.cpp).

<a id="damageReduction"></a>

### damageReduction — Riduzione del danno

Concede RD. Le liste interne di bypass sono requisiti congiunti; basta una delle liste esterne. Nessun bypass si scrive [].

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `bypass`, `expression`.

Campi del modulo: `expression` (Formula; `text`); `bypass` (Alternative per superare la riduzione; `list.list.bypassTrait`); `applicability` (Quando si applica; `text`); `tags` (Etichette; `list.text`); `stacksWithTags` (Cumulabile con le etichette; `list.text`).

```json
{
  "id": "reduction",
  "type": "damageReduction",
  "expression": "10",
  "bypass": [
    [
      "magic"
    ]
  ]
}
```

[Definizione o prova di origine](../../core/sheet/resources/race-library/races/gargoyle.json).

<a id="damageReductionAdjustment"></a>

### damageReductionAdjustment — Modifica della riduzione del danno

Ritocca una RD selezionata per fonte/tag; non creare una seconda RD se la regola aumenta una concessione preesistente.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `expression`, `stackingGroup`.

Campi del modulo: `selector` (Criteri di applicazione; `defenseSelector`); `expression` (Formula; `text`); `stackingGroup` (Gruppo di cumulabilità; `text`).

```json
{
  "id": "example",
  "type": "damageReductionAdjustment",
  "expression": "2",
  "stackingGroup": "test"
}
```

[Definizione o prova di origine](../../core/sheet/tests/effect/collection_effect_test.cpp).

<a id="temporaryHitPoints"></a>

### temporaryHitPoints — Punti ferita temporanei

Concede una riserva di PF temporanei dalla fonte. durationRounds è informazione di durata, non una scadenza automatica del turno.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `expression`.

Campi del modulo: `expression` (Formula; `text`); `durationRounds` (Durata in round; `integer`).

```json
{
  "id": "temporaryHealth",
  "type": "temporaryHitPoints",
  "expression": "1",
  "durationRounds": 10
}
```

[Definizione o prova di origine](../../core/sheet/resources/spell-library/v/virtue.json).

<a id="conditionEntry"></a>

### conditionEntry — Condizione

Registra una condizione. Gravità, gruppo, parametro e partecipazione all’escalation dipendono dalla condizione: non sono campi equivalenti a danno diretto.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `conditionId`.

Campi del modulo: `conditionId` (Condizione; `text`); `severity` (Gravità; `integer`); `contributesToEscalation` (Contribuisce all’aggravamento; `boolean`); `stackingGroup` (Gruppo di cumulabilità; `text`); `parameter` (Parametro; `text`).

```json
{
  "id": "dazzled",
  "type": "conditionEntry",
  "conditionId": "dazzled"
}
```

[Definizione o prova di origine](../../core/sheet/resources/spell-library/f/flare.json).
