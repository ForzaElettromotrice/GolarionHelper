# Ricette di collaudo, casi limite e diagnosi

[Manuale](README.md) · [Le categorie](definizioni.md) · [Tutti gli effetti](indice-effetti.md)

## Prima distinguere tre forme di validità

1. **Sintassi:** è JSON valido? Le chiavi sono fra virgolette, senza commenti né virgole finali? Numeri e booleani non sono stringhe, ma una formula è una stringa anche se vale sempre 1.
2. **Definizione:** il parser riconosce tipo, campi, enum, cardinalità, duplicati e combinazioni? Per esempio `"type":"modifier"` con `"modifierType":"bonus"` senza `bonusType` viene rifiutato. Un parser non è obbligato a rifiutare ogni campo extra: una chiave inventata può anche essere ignorata.
3. **Comportamento:** esiste la risorsa nel personaggio giusto e nel momento giusto? Se lo slot c’è ma è di un altro incantatore, o un beneficio è montato sia nella feature sia nell’opzione, il JSON può essere formalmente valido e tuttavia scorretto. È questa la ragione delle prove sulla scheda.

## Ricetta A: effetto che scala e non deve duplicarsi

Prendi un privilegio che dà un bonus al livello 1 e poi lo migliora. Se cambia solo il valore, mantieni la stessa acquisizione e usa una formula di classe. Se cambia la struttura (per esempio un nuovo attacco sostituisce il vecchio), crea due acquisizioni con ID distinti e indica la precedente in `replaces` della successiva. Non fare entrambe le cose per lo stesso incremento.

Prepara una scheda con il privilegio appena ottenuto, una subito prima del salto e una subito dopo. Controlla il dettaglio delle fonti, non solo il totale: due copie dello stesso bonus tipizzato possono dare un totale apparentemente corretto perché non si sommano. Aggiungi un livello di un’altra classe: il privilegio non deve scalare per errore con il livello totale. Scendi sotto la soglia e salva/riapri.

## Ricetta B: incantesimo singolo alimentato da un oggetto

Nella definizione crea un pool, per esempio `id: "charges"`, `capacity: 3`. Nell’effetto dell’oggetto scegli `spellGrant`, uno `spellId` realmente esistente, un LI in `casterLevelExpression`, l’attivazione appropriata e `usage: {"type":"sharedPool","poolId":"charges","cost":1}`. L’ID del pool è locale alla fonte. Non scrivere `remaining: 3`, non duplicare il saldo nell’incantesimo e non mettere `capacity` dentro uno sharedPool. La politica di ricarica vive nella descrizione.

Verifica due istanze distinte: una al massimo e una dopo un lancio. La seconda deve scendere 3 → 2 e la prima restare a 3. Togli e rimetti l’oggetto nella posizione che attiva il potere e controlla che non si ricarichi gratis. Esaurisci il pool, tenta un altro lancio, ripristina una carica, riapri la scheda. Per un potere costante non aspettarti invece un pulsante che consumi usi.

## Ricetta C: incantatore con slot riservati

1. Individua o crea il sistema `spellcastingGrant` e la classe lista. Non puntare al nome visualizzato dell’incantatore: per esempio nello [Stregone](../../core/sheet/resources/class-library/classes/sorcerer.json) trovi `class.effect.8:sorcerer12:spellcasting7:casting` come `castingId`. È diverso dall’ID locale `casting` e dalla semplice stringa `sorcerer`.
2. Aggiungi `spellSlotGrant` al sistema. Ogni elemento di `slots` contiene un livello intero 0–9 e una capacità positiva; non ripetere lo stesso livello nel gruppo. Il filtro `allowedSpellIds` è del **gruppo intero**. Per due filtri differenti servono due gruppi. Se non occorre una restrizione, ometti il campo.
3. Concedi separatamente ciò che è conosciuto: quota da riempire, lista automatica o ID precisi. Non ampliare la lista globale solo per permettere una specifica eccezione di gruppo. Se serve un override di livello verifica anche l’ID del gruppo.
4. Prova lo stesso incantesimo in uno slot normale e in quello ristretto, un secondo incantesimo non ammesso, e un incantesimo che non entra per livello. Con un multiclassato controlla che il secondo sistema non abbia ricevuto alcuno slot.

Per una regola di metamagia «una volta con una verga», il possesso del nome della metamagia non basta: collegala al sistema giusto, alla fase `casting`, con `slotCost: "waived"`, grado appropriato e pool. Verifica una magia ammissibile e una esclusa, la spesa effettiva, la seconda attivazione a cariche esaurite e il saldo dopo il riequipaggiamento. Non presentare come automatizzato il ricalcolo universale degli effetti di ogni metamagia.

## Ricetta D: più effetti, più fonti, condizioni e rimozione

Per una capacità che concede insieme velocità e un attacco aggiuntivo, usa effetti distinti: uno sul movimento e uno sulla progressione dello slot di una routine. Non aumentare il BAB: cambierebbero anche requisiti, manovre e altre routine. Installa prima ciò a cui gli altri effetti si riferiscono (azione, attacco, routine o sistema di lancio). La rimozione deve sganciare i consumatori prima della fonte. Gli ID di gruppo, routine, azione, slot e concessione devono essere quelli che il sottosistema espone realmente.

Per «+2 contro non morti» definisci prima *quale* tiro: attacco, danno, conferma critico, TS e abilità non sono sinonimi. Attiva due fonti sulla stessa prova e condizione. Controlla totale normale, variazione situazionale e dettaglio delle fonti; confronta due tipi cumulabili con due bonus dello stesso tipo non cumulabile. Rimuovi una sorgente e controlla che l’altra rimanga. Non scrivere un effetto fittizio di danno istantaneo se la sola operazione supportata è una modifica reversibile.

## Vincoli che è facile sbagliare a mano

| Configurazione | Come scriverla e cosa evitare |
| --- | --- |
| Identificativi dei file | Il costruttore degli indici controlla che nome file e ID coincidano. Usa lettere ASCII, cifre, punto, trattino o underscore; niente punto iniziale né separatori di directory. Le etichette italiane possono invece contenere spazi e accenti. |
| Dadi vita e progressione | Per una classe i dadi ammessi sono d6, d8, d10 e d12. Gradi per livello e BAB non possono essere negativi. I livelli della tabella devono essere positivi, non duplicati e contenere tutte e tre le basi dei TS. |
| Filter dei talenti | `{"kind":"any"}` non accetta altri vincoli; `{"kind":"type","featType":"combat"}` si riferisce alla categoria, non a una lista di nomi. Per ID espliciti usa `kind: "ids"` e `featIds`; le restrizioni sulle opzioni sono distinte dal filtro per tipo. |
| Competenza | Scegli **esattamente uno** tra `armorCategory`, `weaponCategory` o `weaponId`. In uno **strike** che identifica un’arma, invece, il profilo indica sia arma sia categoria. Sono due oggetti JSON diversi. |
| Danni e critici | Componente base e aggiuntiva hanno ID e regole distinti. `criticalRule` può moltiplicare il danno, lasciarlo invariato o applicarlo soltanto su critico. Non includere nel dado base i dadi già concessi come componente aggiuntiva. |
| Impugnatura e routine | Se restringi una `handUsagePermission` a uno slot, specifica anche la routine che lo possiede. Una progressione iterativa usa il BAB; una progressione fissa ha una sua formula di quantità. |
| Slot e quota | Una singola concessione elenca livelli interi 0–9 distinti e capacità positive. La concessione specifica di slot bonus da caratteristica è solo per i livelli 1–9. Zero slot non si rappresentano con una riga di capacità zero. |
| Preparazione e metamagia | Una conversione richiede gruppi e sostituzioni non vuoti. Negli spell filter, ID e scuole restringono congiuntamente; una dimensione vuota non limita. Per una verga: fase di lancio, slot esentati, pool presente. Un costo multiplo di usi richiede una riserva a cui addebitarli. |
| Usi | Un grant `limited` ha capacità positiva; `atWill` e `constant` non hanno contatore; `sharedPool` ha pool e costo positivo compatibile con la capacità. Non mettere chiavi di una variante dentro un’altra. |
| Effetti frazionari | Per «un beneficio ogni sei scelte» usa `selectionsPerBenefit: 6`. Le formule sono intere: scrivere `"1/6"` non crea un contatore frazionario. |

## Diagnosi rapida

| Sintomo | Primo controllo | Poi prova |
| --- | --- | --- |
| «Importa da file» rifiuta il documento | È una voce singola di versione 1 con category e definition? | Esporta una voce funzionante della stessa categoria e confronta la busta. |
| La voce è salvata ma non appare sulla scheda | Categoria, ID, riavvio, catalogo personale vs progetto. | Per un incantesimo controlla classe, livello, repertorio e slot utilizzabili. Per un archetipo controlla la classe proprietaria. |
| L’effetto non compare | La fonte è attiva? È stato scelto il talento/tratto? È equipaggiato l’oggetto? | Controlla attivazione, posizione, ID di istanza e prerequisiti. |
| La fonte compare ma il totale non cresce | Bonus dello stesso tipo già maggiore, fenomeno situazionale, risorsa sbagliata. | Ripeti senza altre fonti e verifica dettaglio della singola prova. |
| Il valore cresce due volte | Definizione e opzione registrano entrambe l’effetto? | Verifica cumulo, progressione sostituita e che tu non stia duplicando un contributo intrinseco della classe. |
| Slot, lingua o talento non selezionabili | Concessione di una possibilità ≠ quota ≠ selezione. | Verifica origine, filtro, livello attuale, prerequisiti, opzioni e posti liberi. |
| Un’opzione non compare mai | Set esistente ma non collegato? Binding su acquisizione errata? | Controlla classe, feature, ID delle acquisizioni, soglia e archetipo attivo. |
| La magia si consuma ma non modifica il bersaglio | Il risultato esporta gli effetti, non li applica automaticamente. | Verifica formula, contesto del lanciatore e massimo bersagli. Non riaccreditare lo slot per correggere il testo. |
| Dopo lo spostamento o la rimozione resta un beneficio | Era un secondo effetto o una seconda fonte? | Ripeti con una sola fonte, salva/riapri e verifica la vista prima e dopo. |
| Il caso non si esprime con nessun tipo disponibile | Mancano solo i dati della voce o proprio il meccanismo? | Implementa ciò che è rappresentabile; per il resto descrivi l’azione manuale e aggiungi il marker concordato. Una nuova regola del motore richiede una modifica separata. |

## Verifica nella repo

Per contribuire direttamente, parti dalla radice:

```sh
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build --target indexed_catalog_files
cmake --build build --target effect_json_test collection_effect_test casting_rule_effect_test expression_parser_test
ctest --test-dir build -R '^(effect_json|collection_effect|casting_rule_effect|expression_parser)_test$' --output-on-failure
```

Il primo target verifica i dati e costruisce gli indici; i quattro test successivi esercitano i meccanismi generali, **non** dimostrano che una determinata voce sia fedele alla regola. Per la parte cambiata costruisci ed esegui anche il test della categoria, per esempio `class_catalog_test`, `race_catalog_test`, `feat_catalog_test` o `spell_catalog_test`. Su generatori multiconfigurazione aggiungi la stessa configurazione alla build e a CTest (es. `--config Release` e `-C Release`). Per una nuova interazione non già coperta serve una prova dedicata o almeno una verifica esplicita nella UI.

Prima di consegnare: ID stabili, fonte specifica, testi italiani, valori tecnici esatti, ambito della fonte, limiti espliciti, scelta/revoca verificate, nessun indice o file di build modificato a mano. Se il lavoro è personale esporta la singola voce; se deve entrare nella distribuzione verifica il diff dei sorgenti del progetto.
