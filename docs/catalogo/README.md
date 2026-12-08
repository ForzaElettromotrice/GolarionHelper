# Ampliare il catalogo di GolarionHelper

Questo manuale serve a chi vuole prendere una regola e farla funzionare su una scheda Pathfinder. Non occorre sapere il C++: si può lavorare dall’editor dell’app. I nomi italiani sono quelli da mostrare al giocatore; le parole come `featSlotGrant` e `savingThrow.all` sono invece identificatori tecnici e vanno scritte esattamente così.

**La prima domanda non è «quanto vale il bonus?», ma «chi lo concede e quando smette di concederlo?».** Un mantello equipaggiato, un tratto sostituito e un incantesimo lanciato potrebbero dare tutti +1 alla stessa statistica. Cambia dove devi scrivere l’effetto e quale azione del giocatore lo rende disponibile.

| Voglio… | Dove andare |
| --- | --- |
| Creare la prima voce, provarla e passarla a un amico | [Il primo mantello, dall’editor all’esportazione](#il-primo-mantello) |
| Creare una razza, cambiare una classe, aggiungere un archetipo, un gruppo di opzioni, un talento, un incantesimo o un oggetto | [Le sette categorie](definizioni.md) |
| Capire cosa può fare il giocatore, cosa deriva dalle regole e cosa non va messo nel catalogo | [La scheda, pannello per pannello](scheda.md) |
| Trovare l’effetto per la regola che ho davanti | [Indice ragionato degli 85 effetti](indice-effetti.md), con JSON per ciascuno |
| Scrivere un filtro, una progressione, uno slot, un danno o una scelta annidata | [Dizionario dei campi e delle strutture](strutture.md) |
| Trovare l’ortografia esatta di un valore chiuso | [Vocabolario dei menu](vocabolario.md) |
| Trovare l’ID di una condizione e capire se è una famiglia, uno stadio o un’istanza | [Le 30 condizioni del backend](condizioni.md) |
| Sapere dove inviare un bonus o cosa leggere con `@` | [Risorse e formule](risorse.md) |
| Verificare che funzioni anche cambiando scelta, perdendo requisiti, togliendo la fonte o riaprendo la scheda | [Ricette di verifica e diagnosi](verifica.md) |

## Il primo mantello

Obiettivo: il PG guadagna +1 di resistenza ai tre TS **solo mentre indossa** un oggetto. Altri bonus di resistenza continuano a seguire le normali regole di cumulo. Non creare tre bonus indipendenti e non cambiare i TS base della classe.

1. Dalla schermata principale apri **Aggiungi al catalogo**, scegli **Oggetti**, quindi **Nuovo oggetto**. Per studiare quello già incluso cerca *Mantello della Resistenza +1*. Per il tutorial crea una voce con un ID diverso.
2. Usa `trainingCloak` come ID, «Mantello di prova» come nome, 500 grammi, 0 millilitri e slot **Spalle**. Zero è un valore, non l’unità kg. Il nome è modificabile; non usare un ID già esistente per creare una variante.
3. Negli effetti aggiungi **Modificatore**, ID locale `saves`, attivazione **Equipaggiato**, risorsa `savingThrow.all`, descrizione «Mantello di prova», natura **Bonus**, tipo **Resistenza**, espressione `1`. Lascia vuota la condizione: il vincolo «mentre equipaggiato» è già espresso da activation. Se lo ripeti come condizione situazionale rischi di non vedere il bonus nel totale normale.
4. Salva. Riavvia l’app perché le schede usino il catalogo aggiornato. In una scheda di prova aggiungi il mantello dal catalogo all’inventario, senza equipaggiarlo: nessuno dei tre TS deve cambiare. Equipaggialo, poi apri la **i** di un TS: deve comparire la fonte. Disequipaggialo: deve sparire. Per misurare un incremento esatto parti da una scheda senza altri bonus di resistenza.
5. Se vuoi condividere soltanto il mantello, apri la voce salvata e scegli **Esporta…**. Chi la riceve sceglie **Importa da file…**, verifica la bozza, poi **Salva**. Importare non significa approvare. Se esiste già la stessa voce l’editor propone una sostituzione, non un doppione.

Questo è un **file completo importabile come voce singola**. Puoi usarlo anche per capire come passare dal modulo ai nomi JSON:

```json
{
  "format": "golarion.catalog-entry",
  "version": 1,
  "category": "item",
  "definition": {
    "id": "trainingCloak",
    "name": "Mantello di prova",
    "weightGrams": 500,
    "volumeMilliliters": 0,
    "tags": ["cloak"],
    "slot": "shoulders",
    "effects": [{
      "id": "saves",
      "type": "modifier",
      "activation": "equipped",
      "resource": "savingThrow.all",
      "description": "Mantello di prova",
      "modifierType": "bonus",
      "bonusType": "resistance",
      "expression": "1"
    }]
  }
}
```

## Dove vive la modifica?

**File pronti da provare**, senza copiare blocchi Markdown: [mantello del tutorial](esempi/mantello.json), [talento con prerequisito](esempi/talento.json), [incantesimo con effetto esportabile](esempi/incantesimo.json) e [bacchetta a tre cariche](esempi/bacchetta.json). Sono esempi didattici, non nuove regole ufficiali. Per la coppia incantesimo/bacchetta importa e salva **prima l’incantesimo**, poi la bacchetta, infine riavvia l’app. Provali su una scheda di prova. Il talento è indipendente dai due: prova uno slot ordinario con Saggezza 12 e poi 13.

| Destinazione | Cosa cambia | Cosa non cambia |
| --- | --- | --- |
| **Catalogo personale** (app installata) | Salva solo definizioni aggiunte o modificate nell’area locale dell’app, sotto `catalog/definitions`. Una voce personale prevale su quella distribuita con la stessa categoria e lo stesso ID. | Non riscrive l’installer, non aggiorna i cataloghi degli amici e non assegna l’oggetto alle schede. |
| **Catalogo del progetto** (build di sviluppo) | L’editor salva i sorgenti ufficiali e aggiorna gli indici. Il manutentore può controllare il diff, committare e distribuire la modifica. | Il salvataggio nell’editor da solo non fa push e non crea una release. |
| Definizione personalizzata della **singola scheda** | Oggetti, incantesimi e talenti personalizzati possono essere registrati nella scheda e persistiti con essa. | Non divengono selezionabili nel catalogo generale delle altre schede. Una definizione locale non è ancora una pila, uno slot talento né un incantesimo appreso. |

**Esporta tutto…** produce un documento `golarion.catalog` con le categorie. **Esporta…** produce una `golarion.catalog-entry`. Il comando di importazione di una voce si aspetta il secondo formato. Nei file sorgente della repo va invece **il solo contenuto di definition**, senza busta. Non mettere file di salvataggio dei personaggi dentro il catalogo.

## Metodo per trascrivere una regola

1. Apri la [pagina principale di Golarion](https://golarion.altervista.org/wiki/Pagina_principale) e raggiungi la pagina specifica. La voce deve indicare la fonte effettiva; per il termine inglese segui il rimando a fondo pagina. Non confondere il titolo tradotto con un ID del programma.
2. Dividi la regola in frasi verificabili: «concede X», «solo contro Y», «a livello Z sostituisce W», «una volta al giorno», «il giocatore sceglie uno fra…». Per ciascuna decidi se è un dato descrittivo, una scelta, un effetto automatico, un effetto situazionale oppure una parte manuale.
3. Scegli un ID stabile per la voce e ID locali distinti per elementi fratelli. Conserva gli ID quando correggi il testo. Un cambio di ID può rompere un riferimento di archetipo, una scelta salvata, una concessione o un talento prerequisito.
4. Modella prima il caso normale. Poi realizza eccezioni e rimozione. Se manca un meccanismo, **non inventare una chiave JSON**. Conserva la parte applicabile e aggiungi un promemoria esplicito per il resto con il marker: «Ehi, appena hai tempo vedi di correggermi se necessario!».
5. Prima di considerare automatizzata una regola, prova **assenza → concessione → utilizzo → rimozione → riapertura**. Una definizione che si salva correttamente può ancora puntare a un bersaglio sbagliato o avere un effetto osservabile solo in determinate circostanze.
