# Dalla regola alla scheda: dove si vede e chi decide

[Manuale](README.md) · [Indice degli effetti](indice-effetti.md) · [API pubblica della scheda](../../core/sheet/include/golarion/character/character_sheet.hpp)

Questa è la mappa per collaudare un contenuto. **Definizione** è ciò che può valere per tutti, **scelta** è ciò che un giocatore ha selezionato, **stato** è ciò che può cambiare durante il gioco, **totale** è ciò che la scheda calcola ora. Per esempio: la capacità massima di una bacchetta è definizione; le cariche rimaste sono stato; la somma del peso delle bacchette è un totale. Il catalogo non deve salvare tutti e tre.

## Identità, note, razza e avanzamento

Nome, giocatore, aspetto, patria, età, altezza, peso e note appartengono al personaggio. Le note sono testo libero, non espressioni. Il backend conserva anche la divinità; non dedurre dall’esistenza del campo un selettore di divinità nel catalogo o una scelta obbligatoria nell’interfaccia. L’allineamento e la scelta della razza, a differenza dei dettagli estetici, rientrano nei controlli di avanzamento.

Il giocatore sceglie la razza, le alternative e le opzioni dei tratti; poi prende o toglie **un livello di una classe**. Il livello totale è la somma, non un campo da impostare nella voce. Il giocatore registra il risultato del dado vita di ciascun livello, indica la classe preferita e il suo beneficio e seleziona opzioni e archetipi. Un campo di descrizione della classe non può sostituire nessuna di queste operazioni.

| Quando il giocatore chiede il prossimo +1… | Comportamento |
| --- | --- |
| Manca razza o allineamento; resta una scelta di classe preferita dovuta | La scelta aperta blocca. Non confondere scegliere **la classe** con scegliere **il premio per quel livello**. |
| Slot talento ordinario o da fonte disponibile e vuoto | Blocca; per lo slot razziale del primo livello controlla anche la soglia `minimumCharacterLevel`. Uno slot extra manuale vuoto non blocca. |
| Opzione di tratto o privilegio attivo | Decide `blocksAdvancement`, normalmente vero. Una feature futura o sostituita non deve chiedere scelte adesso. |
| Quota di incantesimi conosciuti ancora vuota | Blocca. Un incantesimo aggiunto liberamente non equivale necessariamente a riempire una quota. |
| Dado vita non compilato, premio preferito per livello non scelto, gradi non spesi, lingue non apprese | Si possono segnalare, ma non impediscono da soli il livello successivo. |
| Slot di preparazione vuoto, alternativa razziale o archetipo non scelti | Non obbligano il giocatore a sceglierli per avanzare. |

Non inventare un requisito «il giocatore ha letto il promemoria». Un promemoria espone testo; una scelta aperta mostra cosa manca, quante selezioni restano e a quale elemento si riferiscono. Le scelte interne di un talento e di una nuova istanza d’oggetto si completano nell’operazione interessata. Per i casi di livello zero controlla le scelte realmente esposte su una scheda nuova, non una loro ricostruzione dalla descrizione.

## Home: caratteristiche, iniziativa, TS, abilità

Il giocatore imposta il valore **base** della caratteristica. Il totale include i modificatori risolti; il modificatore derivato non è il punteggio. Per «+2 a Forza» non dare contemporaneamente +1 al tiro per colpire e +1 ai danni: gli attacchi che usano Forza leggono già il nuovo valore. Per «+2 alle prove di Forza» scegli invece la famiglia `abilityCheck`. L’iniziativa e i TS leggono la caratteristica pertinente; è diverso cambiarla, modificare il totale o ritoccare la base. Il dettaglio **i** aiuta a scoprire doppie applicazioni.

Per un’abilità distingui **quattro** operazioni:

1. «È di classe»: concedi `classSkillGrant` (oppure inseriscila fra `classSkills` della classe). Il giocatore può anche dichiarare una propria concessione permanente. Non creare un potenziamento temporaneo per rappresentare la spunta manuale.
2. «Hai quattro gradi in…»: usa `skillRankGrant`. Con due gradi investiti e quattro concessi il valore effettivo è quattro, non sei; il giocatore ha speso due. Se investe cinque, il maggiore diventa cinque.
3. «Hai +4 alla prova»: usa un modificatore della risorsa abilità. Non spende punti, non sblocca da solo l’addestramento e non aumenta il valore dei gradi. Un trattino può indicare che la prova non è utilizzabile senza addestramento anche se l’abilità è di classe.
4. «Hai un grado in più da distribuire»: contribuisci al budget `skill.ranks.max`, non a una specifica prova. L’investimento del giocatore è limitato anche dal livello del personaggio. Per abilità specializzabili distingui famiglia e specialità; verifica la riga generale e quella figlia. Il pin è una preferenza di visualizzazione, non un bonus.

Per Intelligenza, il totale ordinario combina i contributi permanenti e temporanei secondo il cumulo; il budget dei gradi e le lingue non devono usare indiscriminatamente il totale temporaneo. Per un oggetto che concede gradi specifici invece di aumentare il budget usa l’esclusione `skillRankBudget: "excluded"` sul modificatore pertinente **e** la concessione separata dei gradi. Non escludere tutto il punteggio di Intelligenza del PG.

## Home: CA, PF, difese e movimento

- **CA**: confronta normale, contatto e impreparato. Un bonus fisico di armatura non equivale a un bonus a tutte e tre le difese. Puoi modellare separatamente sostituzione di caratteristica, limite massimo di Destrezza, soppressione per causa e mantenimento in alcune circostanze. Una limitazione strutturale non è un secondo malus numerico.
- **PF**: la classe e le fonti contribuiscono al massimo; danni letali, danni non letali, cura e riserve temporanee appartengono allo stato corrente. Aumentare il massimo non è una cura. La scheda consuma le riserve temporanee prima di registrare il danno; una cura normale non le ripristina. Non salvare i PF correnti nel privilegio. Una durata in round non introduce un timer.
- **Difese**: immunità, vulnerabilità energetiche, RD e resistenze sono concessioni distinte. RD 10/argento non prevale sempre su RD 5/—: dipende dall’attacco. Controlla che la scheda elenchi entrambe. In `bypass: [["magic","silver"],["good"]]` basta «magica **e** d’argento» oppure «buona». Per una penalità situazionale ai TS non creare una vulnerabilità energetica. RI, guarigione rapida e rigenerazione hanno effetti dedicati; descrivere l’applicabilità non simula il turno.
- **Movimento**: osserva la modalità (terra, volo, nuoto, scalare, scavare) e la fonte. La velocità base è in quadretti di 1,5 m. Distingui concessione di una nuova modalità, modifica della velocità esistente, influenza di armatura/carico e modifica del moltiplicatore di corsa. Una modalità senza corsa non deve acquistare una distanza di corsa solo perché possiede una velocità. La taglia e la corporatura intervengono anche nel calcolo del carico.

## Combattimento: attacco disponibile, routine, azione, manovra

Un’arma o un tratto può fornire un **attacco disponibile** (`strikeGrant`). Una **routine disponibile** specifica quali slot esistono, quali attacchi vi si possono assegnare e quale azione richiede. Infine il giocatore crea una **routine personale** a partire da quella definizione, le dà un nome, la riordina e assegna o libera gli slot. Non esistono tre slot distinti per forza solo perché il BAB dà tre attacchi: una progressione iterativa nello stesso slot può produrre tre righe.

Per collaudare una nuova arma: rendila disponibile, apri la routine, assegna l’arma, verifica tiro per colpire, conferma critico, intervallo e moltiplicatore, componenti di danno normali e critici, attributo ai danni, bonus situazionali e disponibilità. Un naturale secondario o un’impugnatura diversa non si ottengono rinominando il colpo: usa tag, canali, impugnatura e regola sul contributo di caratteristica. Verifica una combinazione con arma impugnata e attacco naturale. I bonus condizionali all’attacco, alla conferma e ai danni sono tre destinazioni diverse.

Per un privilegio che concede un’azione senza un colpo, crea l’azione nella categoria pertinente: costo, descrizione, eventuali note, inibizioni o sostituzioni di costo. Il costo «sostituisce un attacco» non rende da sé l’azione una routine di attacco. Per BMC/DMC usa le risorse di **manovra**, generali o specifiche; un bonus alla DMC non è un bonus alla CA. Non modellare un attacco completo + lancio come semplice descrizione credendo che consumi uno slot di incantesimo.

## Inventario, equipaggiamento e monete

L’autore definisce l’oggetto; il giocatore lo aggiunge a un contenitore, lo equipaggia, lo sposta, lo riordina, lo disequipaggia o lo rimuove. La quantità si modifica sulle pile impilabili. I valori di capacità sono distinti dai valori unitari: una borsa che ignora il peso esterno del contenuto può essere piena. Prova contenitori annidati e prova lo scambio di un oggetto equipaggiato. Gli effetti da possesso possono dipendere dalla posizione, quelli da equip dallo slot.

Per rimuovere un oggetto apri la sua **i**, scegli **Rimuovi dall’inventario** e conferma. La rimozione riguarda l’intera pila: per togliere soltanto alcune unità modifica la quantità. Disequipaggia prima gli oggetti equipaggiati e svuota i contenitori prima di rimuoverli.

Le monete sono oggetti con taglio e quantità. Il saldo mostrato è un riepilogo delle pile; non creare una seconda fonte monetaria in un effetto. Aggiunta/rimozione di denaro riguarda anche un contenitore. Dividere/riunire pile, convertire taglio o spostare monete non dovrebbe creare valore netto: per la conversione oro/argento verifica, per esempio, −1 mo e +10 ma nei contenitori voluti. **Da** e **A** restano selezionati per il cambio successivo. Una carica d’oggetto, al contrario, è il saldo di un pool dell’istanza: non è quantità di oggetti e non è denaro.

## Capacità: lingue, talenti e promemoria

Una lingua **concessa** appare direttamente; una lingua **ammessa** compare tra le opzioni della sua origine; una lingua **appresa** è una scelta persistita. Per ottenere una scelta servono sia l’opzione sia quota disponibile. Per le quote ordinarie contano Intelligenza permanente e gradi in Linguistica secondo l’origine: non dare una lingua automatica se la regola lascia scegliere il giocatore. La possibilità di inserire una lingua personalizzata nell’interfaccia non estende automaticamente le opzioni ufficiali di ogni razza.

Un talento ha una definizione sfogliabile anche se nessuno può ancora sceglierlo. Lo slot può essere vincolato a categoria, ID o opzioni ammesse. Se togli un talento scelto non distruggi lo slot; se ritiri la fonte dello slot, la selezione può restare registrata ma non produrre effetti. Prova una catena «B richiede A»: perdere A deve disattivare B, ripristinare A deve permettere la rivalutazione. Una descrizione di requisito senza espressione o dipendenza strutturata non produce questo comportamento.

## Incantesimi, effetti attivabili e condizioni

Su un multiclasse controlla ogni sistema di lancio separatamente: repertorio, quote, slot e preparazioni del mago non si sommano a quelli del bardo. Per un preparato prova assegnazione, consumo, liberazione e reset; per uno spontaneo prova lancio dal repertorio e esaurimento degli slot; per un flessibile controlla sia preparazioni sia slot di lancio. Prova anche una scelta non ammessa da uno slot ristretto. Se una regola offre metamagia solo al lancio non aspettarti di vederla tra le opzioni di preparazione. Un singolo incantesimo concesso da razza od oggetto ha la propria disponibilità e non va cercato per forza nel repertorio.

I **potenziamenti** sono gruppi reversibili: si attiva o disattiva tutto il gruppo, non la singola riga. L’utente può gestire i propri; una fonte può concederne uno senza renderne editabile la definizione. L’editor del catalogo, il pannello numerico dei potenziamenti e il backend non sono tre editor identici: una regola rappresentabile nel JSON completo non è necessariamente inseribile come potenziamento numerico dal pannello della scheda.

Le **condizioni manuali** sono operazioni dello stato del PG; quelle automatiche dipendono da altre fonti e non vanno duplicate a mano. Prova paura e livelli negativi per severità e sanguinamento per istanze multiple; registrare una condizione non significa tirare o applicare il relativo danno a ogni round. Una condizione effettiva non è la frase `condition` di un bonus situazionale.

**Confine con la partita:** immagini, stanze, utenti, permessi, rete e posizionamento non sono voci del catalogo della scheda. Un effetto può descrivere cosa riceverebbe un bersaglio; non concede il permesso di scrivere sulla scheda di un altro giocatore.
