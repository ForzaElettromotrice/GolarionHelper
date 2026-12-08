# Condizioni: quale ID inserire?

[Manuale](README.md) · [Effetto conditionEntry](effetti-difese.md#conditionEntry)

Nel campo `conditionId` inserisci l’ID della **famiglia**, non necessariamente quello dello stadio scritto sulla scheda. Esempio: per Spaventato la famiglia è `fear`, lo stadio è il secondo, non una famiglia `frightened`. `id` dell’effetto identifica la tua concessione: non deve coincidere con `conditionId`. In una capacità permanente lo stato segue la fonte; non aggiungere anche una seconda copia manuale.

| Condizione e implementazione | conditionId | Gestione | Stadi presentati, in ordine |
| --- | --- | --- | --- |
| [Abbagliato](../../core/sheet/src/character/conditions/dazzled.cpp) | `dazzled` | condivisa | Abbagliato (`dazzled`) |
| [Accecato](../../core/sheet/src/character/conditions/blinded.cpp) | `blinded` | condivisa | Accecato (`blinded`) |
| [Accovacciato](../../core/sheet/src/character/conditions/cowering.cpp) | `cowering` | condivisa | Accovacciato (`cowering`) |
| [Affascinato](../../core/sheet/src/character/conditions/fascinated.cpp) | `fascinated` | condivisa | Affascinato (`fascinated`) |
| [Affaticamento](../../core/sheet/src/character/conditions/fatigue.cpp) | `fatigue` | a gravità crescente | Affaticato (`fatigued`) → Esausto (`exhausted`) |
| [Assordato](../../core/sheet/src/character/conditions/deafened.cpp) | `deafened` | condivisa | Assordato (`deafened`) |
| [Barcollante](../../core/sheet/src/character/conditions/staggered.cpp) | `staggered` | condivisa | Barcollante (`staggered`) |
| [Confuso](../../core/sheet/src/character/conditions/confused.cpp) | `confused` | condivisa | Confuso (`confused`) |
| [Frastornato](../../core/sheet/src/character/conditions/dazed.cpp) | `dazed` | condivisa | Frastornato (`dazed`) |
| [Immobilizzato](../../core/sheet/src/character/conditions/pinned.cpp) | `pinned` | condivisa | Immobilizzato (`pinned`) |
| [Impreparato](../../core/sheet/src/character/conditions/flat_footed.cpp) | `flatFooted` | condivisa | Impreparato (`flatFooted`) |
| [In Lotta](../../core/sheet/src/character/conditions/grappled.cpp) | `grappled` | condivisa | In Lotta (`grappled`) |
| [Inabile](../../core/sheet/src/character/conditions/disabled.cpp) | `disabled` | condivisa | Inabile (`disabled`) |
| [Incorporeo](../../core/sheet/src/character/conditions/incorporeal.cpp) | `incorporeal` | condivisa | Incorporeo (`incorporeal`) |
| [Indifeso](../../core/sheet/src/character/conditions/helpless.cpp) | `helpless` | condivisa | Indifeso (`helpless`) |
| [Infermo](../../core/sheet/src/character/conditions/sickened.cpp) | `sickened` | condivisa | Infermo (`sickened`) |
| [Intralciato](../../core/sheet/src/character/conditions/entangled.cpp) | `entangled` | condivisa | Intralciato (`entangled`) |
| [Invisibile](../../core/sheet/src/character/conditions/invisible.cpp) | `invisible` | condivisa | Invisibile (`invisible`) |
| [Livelli Negativi](../../core/sheet/src/character/conditions/negative_levels.cpp) | `negativeLevels` | per istanza | Livello Negativo (`negativeLevel`) |
| [Morente](../../core/sheet/src/character/conditions/dying.cpp) | `dying` | condivisa | Morente (`dying`) |
| [Morto](../../core/sheet/src/character/conditions/dead.cpp) | `dead` | condivisa | Morto (`dead`) |
| [Nauseato](../../core/sheet/src/character/conditions/nauseated.cpp) | `nauseated` | condivisa | Nauseato (`nauseated`) |
| [Paralizzato](../../core/sheet/src/character/conditions/paralyzed.cpp) | `paralyzed` | condivisa | Paralizzato (`paralyzed`) |
| [Paura](../../core/sheet/src/character/conditions/fear.cpp) | `fear` | a gravità crescente | Scosso (`shaken`) → Spaventato (`frightened`) → In preda al panico (`panicked`) |
| [Pietrificato](../../core/sheet/src/character/conditions/petrified.cpp) | `petrified` | condivisa | Pietrificato (`petrified`) |
| [Privo di Sensi](../../core/sheet/src/character/conditions/unconscious.cpp) | `unconscious` | condivisa | Privo di Sensi (`unconscious`) |
| [Prono](../../core/sheet/src/character/conditions/prone.cpp) | `prone` | condivisa | Prono (`prone`) |
| [Sanguinante](../../core/sheet/src/character/conditions/bleeding.cpp) | `bleeding` | per istanza | Sanguinante (`bleeding`) |
| [Stabilizzato](../../core/sheet/src/character/conditions/stable.cpp) | `stable` | condivisa | Stabilizzato (`stable`) |
| [Stordito](../../core/sheet/src/character/conditions/stunned.cpp) | `stunned` | condivisa | Stordito (`stunned`) |

**Condivisa**: più fonti non implicano altrettante copie numeriche di ogni penalità. **Crescente**: gravità, fonti che contribuiscono all’escalation e raggruppamento possono influire sullo stadio. **Per istanza**: il sistema conserva le singole concessioni. Per `bleeding` il parametro descrive il danno per turno e la fonte permette di distinguere sanguinamenti diversi: non inserirlo come importo già sottratto dai PF. Per i livelli negativi non cambiare direttamente livelli di classe o dado vita registrato. Le condizioni automatiche legate ai PF sono conseguenze dello stato della scheda, non decorazioni da mettere su un oggetto.
