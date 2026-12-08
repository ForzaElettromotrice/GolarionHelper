# Taglia, carico e movimento

[Manuale](README.md) · [Strutture annidate](strutture.md) · [Valori ammessi](vocabolario.md)

Ogni blocco è **un effetto**, non un documento da importare. Gli esempi di test presuppongono le risorse create nel test: sostituisci i riferimenti con quelli della tua fonte. I campi elencati sono quelli disponibili, non tutti obbligatori o combinabili. Un campo presente solo negli esempi degli oggetti, `activation`, appartiene al contesto di inventario.

<a id="sizeBase"></a>

### sizeBase — Taglia base

Definisce la taglia di partenza, tipicamente nella razza. Non è il modello per una trasformazione temporanea.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `category`.

Campi del modulo: `category` (Taglia; `size`).

```json
{
  "id": "size",
  "type": "sizeBase",
  "category": "small"
}
```

[Definizione o prova di origine](../../core/sheet/resources/race-library/races/gnome.json).

<a id="sizeReplacement"></a>

### sizeReplacement — Sostituzione della taglia

Sostituisce la taglia; acceptsAdjustments stabilisce se la sostituzione accetta ulteriori variazioni.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `category`.

Campi del modulo: `category` (Taglia; `size`); `acceptsAdjustments` (Accetta variazioni di taglia; `boolean`).

```json
{
  "id": "example",
  "type": "sizeReplacement",
  "category": "large"
}
```

[Definizione o prova di origine](../../core/sheet/tests/effect/collection_effect_test.cpp).

<a id="sizeAdjustment"></a>

### sizeAdjustment — Variazione di taglia

Sposta la taglia di un numero intero di categorie. Un passo di taglia non è un metro né un bonus fisso alla CA.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `steps`.

Campi del modulo: `steps` (Passi; `integer`).

```json
{
  "id": "example",
  "type": "sizeAdjustment",
  "steps": 1
}
```

[Definizione o prova di origine](../../core/sheet/tests/effect/collection_effect_test.cpp).

<a id="carryingBodyType"></a>

### carryingBodyType — Corporatura per il carico

Seleziona la corporatura usata nelle regole di trasporto; non cambia da sola velocità o punteggi.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `bodyType`.

Campi del modulo: `bodyType` (Corporatura; `bodyType`).

```json
{
  "id": "body",
  "type": "carryingBodyType",
  "bodyType": "biped"
}
```

[Definizione o prova di origine](../../core/sheet/resources/race-library/races/changeling.json).

<a id="carryingCapacityMultiplier"></a>

### carryingCapacityMultiplier — Moltiplicatore del carico

Moltiplica la capacità di carico con un rapporto di interi. Lo stackingGroup identifica il gruppo della regola, non un contenitore fisico.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `stackingGroup`.

Campi del modulo: `stackingGroup` (Gruppo di cumulabilità; `text`); `numerator` (Numeratore; `integer`); `denominator` (Denominatore; `integer`).

```json
{
  "id": "carrying",
  "type": "carryingCapacityMultiplier",
  "stackingGroup": "antHaul",
  "numerator": 3,
  "denominator": 1
}
```

[Definizione o prova di origine](../../core/sheet/resources/spell-library/a/antHaul.json).

<a id="movementGrant"></a>

### movementGrant — Movimento

Crea una modalità di movimento con velocità base in quadretti. Specifica se armatura e carico la riducono, se permette la corsa e, per il volo, l’eventuale manovrabilità.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `affectedByArmor`, `affectedByLoad`, `baseSpeedExpression`, `movementType`.

Campi del modulo: `movementType` (Tipo di movimento; `movementType`); `baseSpeedExpression` (Formula della velocità base; `text`); `maneuverability` (Manovrabilità; `maneuverability`); `affectedByArmor` (Influenzato dall’armatura; `boolean`); `affectedByLoad` (Influenzato dal carico; `boolean`); `supportsRunning` (Consente la corsa; `boolean`).

```json
{
  "id": "land",
  "type": "movementGrant",
  "movementType": "land",
  "baseSpeedExpression": "6",
  "affectedByArmor": true,
  "affectedByLoad": true,
  "supportsRunning": true
}
```

[Definizione o prova di origine](../../core/sheet/resources/race-library/races/halfling.json).

<a id="movementAdjustment"></a>

### movementAdjustment — Modifica del movimento

Modifica una modalità esistente, non ne crea una nuova. Il selettore limita le concessioni interessate e adjustment determina come interpretare expression.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `adjustment`, `description`, `expression`.

Campi del modulo: `description` (Descrizione; `multiline`); `adjustment` (Tipo di modifica; `movementAdjustment`); `selector` (Criteri di applicazione; `movementSelector`); `expression` (Formula; `text`); `condition` (Condizione; `text`).

```json
{
  "id": "movement",
  "type": "movementAdjustment",
  "adjustment": "speedMultiplier",
  "description": "Velocità dimezzata",
  "expression": "50"
}
```

[Definizione o prova di origine](../../core/sheet/resources/spell-library/s/slow.json).

<a id="runAdjustment"></a>

### runAdjustment — Modifica della corsa

Interviene sulla corsa delle modalità selezionate, per aumento, penalità, sostituzione o blocco. Non sommare metri alla velocità normale.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `adjustment`, `description`, `expression`, `stackingGroup`.

Campi del modulo: `description` (Descrizione; `multiline`); `adjustment` (Tipo di modifica; `runAdjustment`); `stackingGroup` (Gruppo di cumulabilità; `text`); `selector` (Criteri di applicazione; `movementSelector`); `expression` (Formula; `text`); `condition` (Condizione; `text`).

```json
{
  "id": "runMultiplier",
  "type": "runAdjustment",
  "adjustment": "increase",
  "description": "Correre",
  "expression": "1",
  "stackingGroup": "runFeat"
}
```

[Definizione o prova di origine](../../core/sheet/resources/feat-library/r/run.json).

<a id="movementBoundedBonus"></a>

### movementBoundedBonus — Bonus limitato al movimento

Applica un bonus tipizzato alla velocità, limitato rispetto alla velocità di riferimento. Utile quando un aumento fisso non può oltrepassare una percentuale.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `bonusType`, `description`, `expression`.

Campi del modulo: `description` (Descrizione; `multiline`); `selector` (Criteri di applicazione; `movementSelector`); `bonusType` (Tipo di bonus; `bonusType`); `expression` (Formula; `text`); `maximumPercent` (Percentuale massima; `integer`).

```json
{
  "id": "speed",
  "type": "movementBoundedBonus",
  "description": "Velocità",
  "bonusType": "enhancement",
  "expression": "6",
  "maximumPercent": 200
}
```

[Definizione o prova di origine](../../core/sheet/resources/spell-library/h/haste.json).
