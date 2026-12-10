# Le sette categorie: scegliere il proprietario della regola

[Manuale](README.md) · [Dizionario di tutte le strutture](strutture.md) · [Esempi dei singoli effetti](indice-effetti.md)

Le cartelle della tabella sono relative a [core/sheet/resources](../../core/sheet/resources). Sono le sorgenti lette dall’editor ufficiale: gli indici vengono costruiti dai dati. Non editare una copia dentro `build/`, i file di riepilogo o un vecchio dataset monolitico per rendere permanente una correzione.

| Nell’app | category dello scambio | Sorgente | Identità della definizione |
| --- | --- | --- | --- |
| Razze | `race` | `race-library/races/` | `id` |
| Classi predefinite | `class` | `class-library/classes/` | `type`, valore chiuso |
| Archetipi | `archetype` | `class-library/archetypes/` | `id`, più `classType` proprietaria |
| Gruppi di opzioni di classe | `optionSet` | `class-library/options/` | `id` richiamato dalla scelta |
| Talenti | `feat` | `feat-library/<iniziale>/` | `id` |
| Incantesimi | `spell` | `spell-library/<iniziale>/` | `id` |
| Oggetti | `item` | `item-library/<iniziale>/` | `id` |

## 1. Razze: ciò che c’è sempre, ciò che si sceglie, ciò che si perde

Vedi l’[Aasimar](../../core/sheet/resources/race-library/races/aasimar.json). La Wiki mostra il nome e la descrizione introduttiva della razza, poi i tratti con le rispettive descrizioni. Ogni razza ha un ID stabile: **qualities** raggruppa le qualità di base, **standardFeatures** i tratti normali, **alternateFeatures** le alternative. I primi due gruppi costituiscono la base attiva. Gli elementi hanno identità propria: una singola qualità può contenere sia effetti sia scelte. La descrizione non esegue nulla.

- Per «velocità 9 m» aggiungi un `movementGrant` di terra con `baseSpeedExpression: "6"` (sei quadretti). Decidi esplicitamente carico, armatura e corsa. Per «visione crepuscolare» usa `senseGrant`, non un generico promemoria se il senso è rappresentabile.
- Per «+2 a una caratteristica a scelta» crea **una** scelta, `selectionCount: 1`, con sei opzioni distinte. Ciascuna opzione applica il proprio modificatore alla propria caratteristica: scriverli tutti fra gli effetti della qualità li concederebbe tutti.
- Per le lingue separa quelle già parlate (`languageGrant`) da quelle che si potranno apprendere (`languageOptions`). Per i bonus di classe preferita aggiungi un `favoredClassBonus` vincolato alla classe corretta, non un bonus immediato per tutti i membri della razza.
- In ogni alternativa `replaces` elenca gli **ID degli elementi base**, non nomi visualizzati o ID di singoli bonus. Quando scegli l’alternativa vengono ritirati gli interi elementi sostituiti. Se due alternative richiedono lo stesso elemento, la seconda non viene accettata: rimuovi quella in conflitto. Le scelte razziali nascoste possono tornare quando l’elemento si riattiva.
- Per una capacità attivabile usa `enhancement: {name, effects}` sull’elemento: il giocatore commuta il gruppo come unità. Per un tratto razziale, aggiungi `"startsInactive": true` dentro `enhancement` quando il giocatore deve attivarlo la prima volta. Gli effetti permanenti del tratto vanno direttamente in `effects`. Non mettere gli stessi effetti anche nell’elenco sempre attivo. Vedi il [Rettiloide](../../core/sheet/resources/race-library/races/lizardfolk.json).

**Prova di accettazione:** scegli la razza, completa la scelta, registra il totale; scegli un’alternativa che sostituisce proprio quell’elemento. Il vecchio beneficio deve sparire e tornare togliendo l’alternativa, non sommarsi al nuovo.

## 2. Classi: progressione numerica e privilegi sono cose diverse

L’editor modifica una delle classi riconosciute; non basta inventare un nuovo `type` per aggiungere una classe al motore. Nello [Stregone](../../core/sheet/resources/class-library/classes/sorcerer.json) osserva separatamente:

1. **Dati fissi**: nome, descrizione, dado vita (`hitDie` è il numero di facce, non il risultato), gradi per livello prima delle correzioni, ID delle abilità di classe.
2. **Progressione della classe**: ogni livello specifica il BAB e tutti e tre i TS base, già al loro valore per quel livello. Se la classe passa da BAB 1 a 2 scrivi 2 nella seconda riga pertinente, non «+1». Il motore combina i contributi delle diverse classi. Non duplicarli come effetti del privilegio.
3. **Privilegio**: `features[]` dà nome, ID e descrizione alla capacità. La sua `progression[]` descrive **acquisizioni** distinte, con ID, livello, effetti, eventuali scelte o potenziamento. Metti il beneficio al livello al quale si sblocca, non nella descrizione generale.
4. **Crescita**: se la stessa formula vale sempre puoi leggerne il livello con `@classLevel`. Se il nuovo beneficio sostituisce un grado precedente usa `replaces` sull’acquisizione. Se è aggiuntivo non sostituire quella precedente. Testa il confine sia salendo sia scendendo di livello.
5. **Scelte**: `prompt` è la domanda, `selectionCount` il numero richiesto, `blocksAdvancement` se la scelta aperta impedisce il prossimo +1. Ogni opzione può avere una propria progressione. Un’opzione che concede un privilegio oggi e ne migliora uno al livello 8 non richiede due scelte indipendenti.

**Classe preferita:** `favoredClassGrant` cambia l’idoneità o il numero di classi selezionabili; `favoredClassBonus` offre qualcosa da scegliere per un livello. `classes` restringe la proposta; `replaces` può sostituire le opzioni standard PF/grado; `selectionsPerBenefit: 6` significa che le prime cinque selezioni non applicano il beneficio e la sesta ne applica una copia. Non scrivere una formula frazionaria. In una scelta che dà insieme PF e grado inserisci i due contributi nello stesso beneficio. Non annidare altre concessioni di classe preferita nei benefici.

## 3. Gruppi di opzioni: definire non significa offrire

Un `optionSet` è una raccolta riutilizzabile. Anche se compare nel browser, **nessuna scheda riceve la scelta finché non è collegata**. Esempio: nella [raccolta delle stirpi](../../core/sheet/resources/class-library/options/sorcerer.bloodlines.json) cerca «Draconica», poi cerca `sorcerer.bloodlines` nei `bindings` dello Stregone.

Nei **Parametri del privilegio** di classe o di archetipo puoi aggiungere valori numerici. Specifica ID, nome e formula di base, per esempio `bonusDamage`, «Danni della Sfida» e `@classLevel`. Il minimo è facoltativo e si applica dopo i modificatori. Nelle formule del privilegio usa `@param.bonusDamage`. Da un altro tratto, seleziona il parametro come bersaglio del modificatore. La scheda mostra nome e valore dei parametri acquisiti. Le soglie di acquisizione usano il livello reale.

Per una scelta di classe con più opzioni, attiva **Livello effettivo per opzione**. Gli effetti di ciascuna opzione possono leggere `@param.effectiveLevel`. Nel bonus di classe preferita indica la classe, lo stesso **ID della scelta di classe da potenziare** e il numero di selezioni per beneficio. La scheda propone le opzioni apprese e incrementa il livello effettivo di ciascuna dopo l’intervallo indicato.


Un binding precisa classe, `featureId`, lista non vuota di `acquisitionIds` originali e la `choice` da inserire. La scelta specifica **o** `optionSet` **o** opzioni incorporate; i riferimenti devono esistere e non creare cicli. Gli ID delle progressioni interne sono locali all’opzione; i relativi `replaces` non servono per rimuovere pezzi arbitrari di altre classi. `retainEarlierAcquisitions` serve per serie di **scelte cumulative**: non usarlo per una progressione di bonus numerici; i bersagli devono soddisfare i vincoli del caricatore (senza effetti automatici o scelte già presenti).

**Prova:** seleziona l’opzione al primo livello utile, verifica il beneficio immediato e poi quello di un livello successivo. Scegli un’altra opzione su una scheda distinta: il beneficio specifico della prima non deve apparire.

## 4. Archetipi: conflitto dichiarato e modifica applicata

Un archetipo appartiene a una classe sola. [Spezzatrappole](../../core/sheet/resources/class-library/archetypes/alchemist.archetype.04de4962e261.json) illustra la differenza tra dichiarare un impatto e realizzarlo.

- `affectedFeatures`: per ogni privilegio originario interessato scrivi `featureId` e `alter` oppure `replace`. Questo identifica le sovrapposizioni fra archetipi; non è il nuovo privilegio.
- `removedFeatureIds`: privilegi interi da togliere. Una sostituzione integrale deve indicare la rimozione corrispondente. `removedAcquisitionIds` interviene invece sulle acquisizioni specifiche; non rimuovere l’intero privilegio se cambiano soltanto alcuni livelli.
- `addedFeatures`: privilegi risultanti, con lo stesso meccanismo di acquisizioni, scelte ed effetti della classe. Non dare qui una seconda copia dei privilegi originali rimasti intatti.
- Verifica una combinazione compatibile e una che impatti lo stesso privilegio. Togli l’archetipo: gli effetti aggiunti devono sparire e quelli originali tornare. Le scelte delle feature eliminate o ripristinate possono dover essere rifatte.

## 5. Talenti: accesso, attivazione, scelte

Un talento richiede `id`, `name`, `description`, `types` (array di categorie, anche se ce n’è una sola). `repeatability` omesso vale `once`; `differentChoices` richiede scelte e distingue le combinazioni, `unlimited` autorizza acquisizioni ripetute. Non creare un talento per arma quando la differenza è un’opzione.

- In `requirements` metti una descrizione italiana e, dove possibile, una `expression` verificabile o una dipendenza strutturata `feat` con ID e, se necessario, `matchingChoices`. Con il solo testo il requisito è informativo: **non impedirà la selezione**. I nomi delle opzioni non sostituiscono i loro ID.
- Per una selezione fra armi, ogni opzione può avere propri requisiti ed effetti. Il giocatore deve fornire le scelte valide insieme al talento. Un talento in catalogo non è acquisito: serve uno slot, una concessione o un talento extra.
- `featGrant` concede un talento specifico; `featSlotGrant` fa scegliere nello slot, eventualmente per tipo o insieme di ID; `featPrerequisiteAlternative` offre un valore alternativo soltanto al controllo previsto. Non usare quest’ultimo per falsare il BAB globale.
- Se un prerequisito automatico non è più soddisfatto, un talento ordinario può rimanere selezionato ma inattivo. I talenti extra concessi manualmente hanno una semantica diversa: ignorano i prerequisiti, non le scelte o la ripetibilità. Per verificare un prerequisito **non** usare uno slot extra come prova positiva.

Esempio completo: [Attacco Poderoso](../../core/sheet/resources/feat-library/p/powerAttack.json). Osserva i due requisiti e il testo condizionale dei modificatori: possedere il talento non significa applicare sempre la penalità.

## 6. Incantesimi: voce, concessione, lancio

Una [definizione di incantesimo](../../core/sheet/resources/spell-library/s/shield.json) dice *cos’è* l’incantesimo. Non dice che il PG lo conosca, l’abbia preparato o l’abbia lanciato. I livelli stanno in mappe, non in un unico numero: `spellLevelByClass`, `spellLevelByDomain` (sottogruppi `domain` e `subdomain`), `spellLevelByBloodline`. Lo stesso incantesimo può avere livelli diversi. Non inserire un livello fittizio in una classe per far funzionare un oggetto che concede il lancio.

Il parser richiede ID, nome, descrizione, scuola, categoria **e testo** per tempo di lancio, raggio e durata, più tipo e descrizione della resistenza agli incantesimi. Compila sottoscuola, descrittori, componenti, materiale e costo in mo, focus, bersaglio, effetto descrittivo, area, interrompibilità e TS quando pertinenti. Ogni TS ha tipo, esito e descrizione. Usa le costanti del [vocabolario](vocabolario.md): i nomi delle scuole e delle classi in questa definizione hanno maiuscole diverse dai filtri degli effetti.

- `effect` è **testo**; `effects` è la **lista di effetti macchina**. «Il bersaglio diventa più rapido» nel testo non cambia la velocità di nessuno.
- `maxTargetsExpression` è una formula intera; se omessa vale `"-1"` (senza massimo numerico imposto). Un massimo esplicito deve risultare positivo o −1. Non è un sistema di misurazione di distanze, aree o linea di vista.
- Per un incantatore di classe costruisci prima il `spellcastingGrant`, poi gruppi di slot e repertorio riferiti **al suo ID runtime**. Due classi hanno sistemi distinti. Una quota è una *scelta di incantesimi noti*, una concessione inserisce incantesimi certi, una lista completa evita di far scegliere ogni incantesimo della lista. Uno slot di lancio è un’altra cosa ancora.
- **Preparato**: si assegna l’incantesimo allo slot; scuole e regole possono richiedere più slot. **Spontaneo**: si sceglie dal repertorio al momento di consumare. **Flessibile**: preparazioni disponibili e slot di lancio sono separati. Trucchetti ripetibili, eccezioni ai costi, conversioni e metamagie sono regole da concedere, non proprietà implicite del nome della classe.
- **Lancio singolo concesso**: specifica il LI in `casterLevelExpression` su `spellGrant` e scegli fra usi limitati, a volontà, costante o riserva condivisa. Per un oggetto a cariche usa il pool dell’istanza, non un altro contatore. I filtri di metamagia possono distinguere preparazione e lancio, costo standard o esentato e consumo di una riserva.
- Al consumo si restituiscono anche effetti con formule valutate sul lanciatore e massimo bersagli. Un errore di esportazione non restituisce lo slot già speso. Il catalogo non sceglie i destinatari né applica automaticamente ogni effetto alla loro scheda. La metamagia nel risultato non è un riscrittore universale del testo, dei dadi o degli effetti.

## 7. Oggetti: definizione, istanza, posizione, attivazione

Peso e volume **unitari** sono interi non negativi in grammi e millilitri. L’istanza ha quantità, posizione, eventuali scelte e utilizzi residui. Lo slot della definizione descrive dove è equipaggiabile: un oggetto nel contenitore «Indossati» non è per questo equipaggiato. Gli effetti di oggetto richiedono `activation` sullo stesso oggetto JSON dell’effetto, non in un livello esterno.

| Voglio modellare… | Dati | Prova minima |
| --- | --- | --- |
| Protezione solo da equipaggiato | Slot + effetto `equipped`. | Possesso senza equip: nessun bonus. Equip: fonte visibile. Disequip: bonus ritirato. |
| Beneficio da possesso | Effetto `possessed`; verifica se i contenitori della catena consentono gli effetti da possesso. | Sposta dentro e fuori un contenitore con politica restrittiva. |
| Contenitore fisico o magico | `container`: massimi peso/volume del contenuto, se il contenuto incide sul peso/volume esterno, selettori per ID/tag, limiti di quantità. | Pieno e un’unità oltre il limite; pesa il contenitore da vuoto e da pieno. Ignorare il peso trasportato non significa accettare peso interno infinito. Vedi [Borsa conservante](../../core/sheet/resources/item-library/b/bagOfHoldingTypeI.json). |
| Oggetto a cariche | `usagePools` con ID e capacità intera positiva; `spellGrant` con `sharedPool` usa il pool dichiarato. Il recupero si descrive nel testo, non in una chiave `recovery`. | Usa una carica, disequipaggia, riequipaggia: il contatore non deve tornare pieno. |
| Oggetto con scelta | `choices` con domanda, quantità e opzioni; ciascuna opzione porta effetti di oggetto, con attivazione propria. | Crea due istanze con scelte diverse e controlla che non si scambino gli effetti. |
| Arma | Effetto `strikeGrant` con profilo, componenti, critico ed eventuali dati di gittata/portata; competenza per arma/categoria separata. | [Pugnale](../../core/sheet/resources/item-library/d/dagger.json): verifica quali attacchi puoi assegnare alla routine dopo averlo reso disponibile. |
| Moneta | `coinDenomination` codificata; peso unitario 10 g. Il parser rifiuta slot equip, contenitore, effetti, scelte o pool su una definizione di moneta. | Crea due pile, cambia la quantità in una e verifica saldo per taglio e pesi. |

L’impilabilità non è un campo libero «stackable» da aggiungere a piacere. L’inventario consente la pila se l’istanza non è equipaggiata e la definizione non ha contenitore, effetti, scelte né pool di utilizzi. La quantità minima è 1: per eliminare l’ultima unità si rimuove l’istanza, non si imposta 0. Per un oggetto non impilabile occorrono istanze distinte. Non salvare gli utilizzi correnti o la quantità posseduta nel file ufficiale dell’oggetto.
