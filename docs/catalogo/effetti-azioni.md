# Azioni e categorie

[Manuale](README.md) · [Strutture annidate](strutture.md) · [Valori ammessi](vocabolario.md)

Ogni blocco è **un effetto**, non un documento da importare. Gli esempi di test presuppongono le risorse create nel test: sostituisci i riferimenti con quelli della tua fonte. I campi elencati sono quelli disponibili, non tutti obbligatori o combinabili. Un campo presente solo negli esempi degli oggetti, `activation`, appartiene al contesto di inventario.

<a id="actionCategory"></a>

### actionCategory — Gruppo di azioni

Crea un raggruppamento di azioni. Prima di referenziarlo da altre fonti verifica il suo ID effettivo.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `name`.

Campi del modulo: `name` (Nome; `text`).

```json
{
  "id": "example",
  "type": "actionCategory",
  "name": "Test"
}
```

[Definizione o prova di origine](../../core/sheet/tests/effect/collection_effect_test.cpp).

<a id="actionGrant"></a>

### actionGrant — Azione

Registra un’azione con nome, gruppo, costo e descrizione. Non esegue il testo del privilegio e non assegna automaticamente un attacco.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `categoryId`, `cost`, `description`, `name`.

Campi del modulo: `categoryId` (Gruppo; `text`); `categoryName` (Nome del gruppo; `text`); `name` (Nome; `text`); `description` (Descrizione; `multiline`); `cost` (Costo; `cost`); `tags` (Etichette; `list.text`).

```json
{
  "id": "retractWings",
  "type": "actionGrant",
  "categoryId": "class.sorcerer",
  "categoryName": "Stregone",
  "name": "Ritrarre le ali",
  "description": "Disattiva il potenziamento Ali per far sparire le ali draconiche.",
  "cost": "free",
  "tags": [
    "supernatural"
  ]
}
```

[Definizione o prova di origine](../../core/sheet/resources/class-library/options/sorcerer.bloodlines.json).

<a id="actionNote"></a>

### actionNote — Nota di un’azione

Aggiunge una nota a un’azione esistente senza ridefinirla.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `actionId`, `text`.

Campi del modulo: `actionId` (Azione; `text`); `text` (Testo; `multiline`).

```json
{
  "id": "example",
  "type": "actionNote",
  "actionId": "run",
  "text": "Test"
}
```

[Definizione o prova di origine](../../core/sheet/tests/effect/collection_effect_test.cpp).

<a id="actionCostReplacement"></a>

### actionCostReplacement — Costo di un’azione

Modifica il costo dell’azione indicata; usa i valori chiusi e non il nome italiano stampato.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `actionId`, `cost`.

Campi del modulo: `actionId` (Azione; `text`); `cost` (Costo; `cost`).

```json
{
  "id": "example",
  "type": "actionCostReplacement",
  "actionId": "run",
  "cost": "move"
}
```

[Definizione o prova di origine](../../core/sheet/tests/effect/collection_effect_test.cpp).

<a id="actionInhibition"></a>

### actionInhibition — Inibizione di un’azione

Inibisce le azioni selezionate ed espone il motivo. Non equivale a cancellare la routine del giocatore.

Nel blocco qui sotto, oltre a `type` e `id`, il parser richiede: `reason`.

Campi del modulo: `selector` (Criteri di applicazione; `actionSelector`); `reason` (Motivo; `text`).

```json
{
  "id": "example",
  "type": "actionInhibition",
  "reason": "Test",
  "selector": {
    "cost": "fullRound"
  }
}
```

[Definizione o prova di origine](../../core/sheet/tests/effect/collection_effect_test.cpp).
