# La Scossa – nucleo delle macchine a stati (C++20)

Prima parte del server: le macchine a stati, senza rete né interfaccia.
Nessuna dipendenza esterna tranne `doctest` (header-only, solo per i test).

## Compilare e testare

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/lascossa_test
```

Compilazione con `-Wall -Wextra -Wpedantic -Wswitch-enum -Werror`: aggiungere uno stato o un
evento senza gestirlo in ogni `switch` blocca la build.

## Struttura

| File | Contenuto |
| --- | --- |
| `core/include/lascossa/eventi.hpp` | `TipoEvento`, `IdModalita`, `Evento` (tipo, argomento, ora) |
| `core/include/lascossa/esito.hpp` | `Esito` (accettato o rifiutato con motivo), `Traccia` delle transizioni |
| `core/include/lascossa/ciclo_domanda.hpp` | Ciclo comune di una domanda a scelta |
| `core/include/lascossa/estas.hpp` | Modalità 1, Estas o non Estas |
| `core/include/lascossa/esa.hpp` | Modalità 2, ESA |
| `core/include/lascossa/date.hpp` | Modalità 3, Date |
| `core/include/lascossa/lascossa.hpp` | Modalità 4, La Scossa, con il suo ciclo del round (`CicloScossa`) |
| `core/include/lascossa/triello.hpp` | Modalità 5, Triello |
| `core/include/lascossa/centos.hpp` | Modalità 6, Centos, con due timer (manche e 5 s) |
| `core/include/lascossa/ghigliottina.hpp` | Modalità 7, Ghigliottina: coppie di parole, timer e parola finale |
| `core/include/lascossa/duello.hpp` | Duelli: macchina `Duello`, orologi a scacchi (`OrologioDuello`), `PartitaDuello` |
| `core/include/lascossa/timer.hpp` | `TimerGioco`: timer di gioco senza orologio (l'ora arriva dagli eventi) |
| `core/include/lascossa/serata.hpp` | Macchina della serata, contiene la modalità attiva |
| `core/include/lascossa/partita.hpp` | Punto d'ingresso: registro eventi, annulla, replay (`PartitaDi<Radice>`: serata e duelli) |
| `core/include/lascossa/viste.hpp` | Proiezioni `VistaPlancia` / `VistaPubblico` ed eventi ammessi |

## Macchine

**Serata**: `Lobby` → `SceltaModalita` ⇄ `InGioco` → `Chiusa`.
Pausa generale, blackout, riquadro punteggio (`MOSTRA_RIQUADRO`, `NASCONDI_RIQUADRO`, `AGGIORNA_RIQUADRO`) e
montepremi della Ghigliottina (`IMPOSTA_MONTEPREMI`, `arg` = euro, 30/12) valgono in ogni stato aperto; in pausa gli eventi di gioco sono rifiutati. `RICARICA_CONTENUTI` è ammesso solo fuori dal gioco.
In `InGioco` gli eventi di gioco scendono alla modalità attiva.

**Domanda** (riusata dalle modalità a scelta): `Mostrata` → `Selezionata` (giallo) → `Giusta` (verde) / `Sbagliata` (rosso);
`RIVELA` porta a `Rivelata`. Le modalità a scelta usano `CONFERMA` (decide la macchina); `CONFERMA_GIUSTA` e
`CONFERMA_SBAGLIATA` sono per le modalità a risposta aperta (ESA, Duelli), dove giudica il conduttore; Centos non
giudica affatto (decidono i conduttori a voce).
In `Selezionata` il conduttore può cambiare selezione prima di confermare. L'esito lo decide la macchina confrontando
con la soluzione. Con `riprova_dopo_errore` (modalità Date) l'opzione sbagliata resta rossa e si può scegliere un'altra.

**Estas**: `SceltaCategoria` → `AttesaOggetto` → (`MOSTRA_DOMANDA`) `OggettoInGioco` → (`PROSSIMA_DOMANDA`)
`OggettoInGioco` … → `CategoriaFinita`.
`AttesaOggetto` c'è solo all'apertura di una categoria (anche ripresa): il pubblico vede solo la categoria, così i
conduttori possono soffermarsi su regole e dubbi. Tra un oggetto e l'altro niente attesa (15/12): `PROSSIMA_DOMANDA`
manda subito in onda il successivo. La plancia vede sempre l'oggetto in arrivo (`prossimo_oggetto()`, in attesa e in
gioco). Nei registri di prima della 0.8.2 il `MOSTRA_DOMANDA` dopo `PROSSIMA_DOMANDA` viene scartato nel replay. L'oggetto si consuma solo con `MOSTRA_DOMANDA`:
cambiare categoria durante l'attesa non lo brucia.
Cambio categoria possibile a ogni oggetto, solo a esito dato o in attesa; una categoria ripresa continua dall'oggetto successivo.
Niente turni (03/12): chi risponde lo decidono i conduttori, `PASSA_TURNO` è rifiutato.

**ESA**: `AttesaFrase` → (`MOSTRA_DOMANDA`) `InGioco` → `Indovinata` (`CONFERMA_GIUSTA`) / `Rivelata` (`RIVELA`) /
`Scaduta` (`TIMER_SCADUTO`) → (`PROSSIMA_DOMANDA`) `AttesaFrase` … → `Finita`.
La definizione della frase (facoltativa, 30/12) va al pubblico già in `AttesaFrase` (dalla `prossima_frase()`) e resta
nella vista anche dopo: il frontend la mostra nel riquadro della soluzione finché non arriva la frase.
`MOSTRA_DOMANDA` avvia il timer: prima 3 indizi da `lettura_indizio_ms` (config `esa.letturaIndizioMs`, 1500 dal
29/12), poi il conto alla rovescia di `timer_risposta_ms`; la vista pubblico porta `risposta_ms` per disegnare la
barra piena e ferma prima della frase. Indizi e conto alla rovescia usano lo stesso timer, così la pausa generale ferma entrambi.
`CONFERMA_SBAGLIATA` è rifiutato (si riprova finché c'è tempo); da `Scaduta` il conduttore può ancora dare la
risposta per giusta, se è arrivata allo scadere, o `RIVELA` (→ `Rivelata`). In `Scaduta` la frase non va al
pubblico (20/12): ci va solo da `Indovinata` o `Rivelata`. Niente turni.

**Date**: `SceltaRound` → (`SCEGLI_CATEGORIA`) `AttesaDomanda` → (`MOSTRA_DOMANDA`) `DomandaInGioco` →
(`PROSSIMA_DOMANDA`, solo a domanda conclusa) `AttesaDomanda` … → `RoundFinito`.
Un round sono 4 anni e N domande; la domanda è un `CicloDomanda` con `riprova_dopo_errore`: l'anno sbagliato
resta rosso e non si sceglie più, e la domanda resta aperta finché è giusta o rivelata. Gli anni tornano neutri a
ogni domanda. `apertura_round_ms()` (ora dell'evento che ha aperto il round) serve al browser per far comparire
gli anni uno alla volta. Niente turni (`PASSA_TURNO` rifiutato). Un round ripreso continua dalla domanda successiva.

**La Scossa**: `SceltaRound` → (`SCEGLI_CATEGORIA`, o `PROSSIMA_DOMANDA` = primo round non giocato) `AttesaRound` →
(`MOSTRA_DOMANDA`) `RoundInGioco` → (`SCEGLI_CATEGORIA` / `PROSSIMA_DOMANDA`, solo a round concluso) `AttesaRound` … → `Finita`.
Un round è una domanda con 9 alternative, una sola sbagliata (la scossa). In `AttesaRound` il pubblico vede solo la
domanda; `MOSTRA_DOMANDA` brucia il round e fissa `apertura_ms()`, da cui il browser fa comparire le alternative una
alla volta. Il round è un `CicloScossa`, il rovescio di `CicloDomanda` (lì una giusta chiude la domanda):
`Aperto` → (`SELEZIONA`) `Selezionata` → (`CONFERMA`) `Aperto` con l'alternativa verde, `Superato` (8 giuste su 8)
o `Scossa`; `RIVELA` → `Rivelato`. Le giuste già verdi non si scelgono più. Niente turni.

**Triello**: `SceltaMateria` → (`SCEGLI_CATEGORIA`, o `PROSSIMA_DOMANDA` = prima materia aperta) `AttesaDomanda` →
(`MOSTRA_DOMANDA`) `DomandaInGioco` → (`CONFERMA` giusta, o `RIVELA` sull'ultima domanda) `MateriaChiusa` →
(`SCEGLI_CATEGORIA` / `PROSSIMA_DOMANDA`) `AttesaDomanda` … → `Finita`. Un round è una materia (di solito una domanda);
ogni domanda ha 4 alternative e un valore (`ValoreTriello`: punti o scossa). In `AttesaDomanda` il pubblico vede la
materia e il valore della domanda in arrivo (`TrielloPubblico::valore`, dal 29/12: non è una soluzione); la domanda
entra nella vista pubblico solo con `MOSTRA_DOMANDA`, che la brucia e fissa `apertura_ms()`. La domanda è un `CicloDomanda` con `riprova_dopo_errore` (come Date): la sbagliata resta rossa;
la giusta chiude la materia (vinta). Dopo `RIVELA` con altre domande nella materia si resta in `DomandaInGioco` e
`PROSSIMA_DOMANDA` porta alla successiva. Una materia chiusa non torna; una lasciata a metà riprende dalla domanda
successiva. `MOSTRA_ELENCO` (20/12; da `AttesaDomanda`, `DomandaInGioco` conclusa o `MateriaChiusa`) torna a
`SceltaMateria`: il pubblico rivede l'elenco per la scelta della prossima materia. Niente turni.

**Centos**: `Pronta` → (`MOSTRA_DOMANDA`) `InCorso` → (`TIMER_SCADUTO` della manche) `TempoScaduto` →
(`MOSTRA_DOMANDA`, nuova manche) `InCorso` …; in `InCorso` `PROSSIMA_DOMANDA` sull'ultima domanda porta a `Finita`.
Due `TimerGioco` indipendenti: la manche (`manche_ms`, 100 s) parte `ritardo_ms` dopo `MOSTRA_DOMANDA` (20/12) e non
si ferma da sola; la congelano la pausa generale e `PAUSA_TIMER` (20/12, fino a `RIPRENDI_TIMER`), che a differenza
della generale lascia `PROSSIMA_DOMANDA` e rifiuta `AVVIA_TIMER`. I timer corrono solo se nessuna delle due pause è
attiva (`pausa_generale_` e `pausa_propria_`); il tentativo (`tentativo_ms`, 5 s) parte da capo con `AVVIA_TIMER`, al
massimo `avvii_per_domanda` volte per domanda, e la sua scadenza non cambia la domanda. `PROSSIMA_DOMANDA`
manda in onda (e brucia) la domanda successiva con il tentativo di nuovo `Spento`. `prossima_scadenza()` è la più
vicina tra le due; se scadono insieme vince la manche. Niente giudizio né turni: `CONFERMA_GIUSTA`,
`CONFERMA_SBAGLIATA`, `RIVELA` e `PASSA_TURNO` sono rifiutati.

**Ghigliottina**: `SceltaRound` → (`SCEGLI_CATEGORIA`, o `PROSSIMA_DOMANDA` = primo round non giocato) `AttesaRound` →
(`MOSTRA_DOMANDA`, brucia il round) `CoppiaInGioco` → (`PROSSIMA_DOMANDA`, a coppia conclusa) coppia successiva … →
`ParoleComplete` → (`AVVIA_TIMER`) `Riflessione` → (`TIMER_SCADUTO`) `TempoScaduto`; da `Riflessione` (ferma il timer) o
`TempoScaduto`, `RIVELA` → `Rivelata` → (`SCEGLI_CATEGORIA` / `PROSSIMA_DOMANDA`) `AttesaRound` … → `Finita`.
Un round sono alcune coppie (di solito 5) e una parola finale. Ogni coppia è un `CicloDomanda(2, corretta, false)`:
una sola scelta, la sbagliata chiude la coppia e nelle viste la giusta diventa `soluzione` (va comunque nella colonna);
`RIVELA` sulla coppia fa lo stesso. Il round tiene i cicli di tutte le coppie giocate (`coppie_giocate()`), per la
colonna del pubblico e gli esiti in plancia. Il timer (`timer_ms`, 120 s) parte una volta sola con `AVVIA_TIMER`.
Il `RIVELA` della parola finale è lo stesso evento di quello della coppia: non sono mai ammessi insieme. Niente giudizio
sulla parola finale (`CONFERMA_GIUSTA`/`CONFERMA_SBAGLIATA` rifiutati) né turni; il round non si cambia a coppie in corso.
Il montepremi (30/12) è solo grafica e non entra nella macchina: lo tiene la Serata come il riquadro (evento di
presentazione, Annulla lo salta) e le viste lo dimezzano, per difetto, a ogni coppia `Sbagliata` del round aperto
(`montepremi_prima` non conta la coppia in onda, per il taglio animato). `apertura_coppia_ms()` è l'ora in cui la coppia
è andata in onda: da lì il pubblico fa entrare le due parole.

**Duello** (15/12, partita a parte: `PartitaDuello`, con registro e Annulla propri): `SceltaDuellanti` →
(`SCEGLI_CATEGORIA` due volte: sinistra, poi destra) `Pronti` → (`MOSTRA_DOMANDA` "Via") `ParolaInGioco`, palla alla
sinistra, il cui orologio parte `ritardo_ms` dopo (20/12). `CONFERMA_SBAGLIATA` è rifiutato (20/12: la sbagliata non
si segna, chi ha la palla continua). `CONFERMA_GIUSTA` e `RIVELA` passano la palla con una parola nuova, i cui orologio
e lettere partono dopo `cambio_parola_ms + ritardo_ms`; senza parole nuove → `ParoleFinite`.
L'iniziale è scoperta appena la parola va in onda; `TIMER_SCADUTO` scopre la lettera successiva (la seconda dopo
`seconda_lettera_ms`, poi ogni `lettera_ms` di gioco sulla parola, mai l'ultima) o, se è a zero l'orologio
di chi ha la palla, porta a `Finito` (vince l'altro). `FINE_MODALITA` torna a `SceltaDuellanti` (le parole restano
bruciate). La parola arriva nell'evento (`testo`) e il seme dell'ordine delle lettere in `arg`: li sceglie la `Regia`.
Due `OrologioDuello` a scalare (residuo + istante di partenza, anche nel futuro per il cambio parola) e uno per le
lettere; Pausa generale propria. Parole divise in caratteri UTF-8 (`caratteri_utf8`), lettere da indovinare con
`da_indovinare` (spazi, apostrofi e trattini visibili da subito); ordine con splitmix64 scritto in casa.

**Timer di gioco** (`TimerGioco`): `Spento` → `Corre` ⇄ `InPausa` → `Fermo` (esito prima della scadenza) o
`Scaduto` (`TIMER_SCADUTO`). La modalità lo espone con `prossima_scadenza()`, `pausa_timer()`, `riprendi_timer()`;
la serata lo congela con la pausa generale. `TIMER_SCADUTO` lo inserisce il server (`Regia::scadenza`) all'ora
giusta: è un evento registrato come gli altri, quindi il replay è identico.

**Partita** (`PartitaDi<Serata>`, e `PartitaDi<Duello>` per i duelli): applica gli eventi alla macchina principale,
scrive nel registro solo quelli accettati, tiene i rifiutati per il debug. `Annulla` (15/12) toglie l'ultimo comando
del conduttore con gli eventi automatici venuti dopo (`TIMER_SCADUTO`, pause automatiche) e ricostruisce lo stato
rigiocando il registro (10.000 eventi: sotto 1 ms in Release). Dal 20/12 salta gli eventi di presentazione
(`evento_di_presentazione`: blackout e riquadro) e li rigioca dopo gli altri: annullare una mossa non toglie il
blackout né il punteggio appena scritto.
Se dopo il replay un timer di gioco corre, la serata va in pausa generale (`PAUSA_GENERALE` con `arg = kPausaAutomatica`)
e il timer resta al valore del momento annullato; un Annulla successivo salta queste pause automatiche.
La ripresa dopo un crash fa lo stesso (nella `Regia`), fermando il timer all'ultimo evento registrato.

## Viste

Il server non invia lo stato interno, ma due proiezioni calcolate da `viste.hpp`:

- **`VistaPubblico`**: categoria, oggetto, stato grafico delle opzioni (`neutra`, `selezionata`, `giusta`,
  `sbagliata`, `soluzione`), blackout, riquadro. Le sue struct non hanno campi per la soluzione: la
  soluzione arriva al pubblico solo come stato di un'opzione già giudicata o rivelata.
- **`VistaPlancia`**: tutto, comprese soluzione, categorie con oggetti giocati, modalità
  disponibili, ultimi eventi, rifiutati e transizioni per il debug.
- **`eventi_ammessi()`**: prova ogni evento (con gli argomenti possibili) su una **copia** della
  serata (`Serata(const Serata&)` clona la modalità con `Modalita::clona()`). La plancia abilita
  solo i pulsanti di questi eventi, senza logica di gioco nel browser.

`Serata::disponibile(IdModalita)` dice quali modalità hanno una macchina implementata;
`tipo_da_nome("SELEZIONA")` converte i nomi del protocollo; `kTuttiGliEventi` e `kTutteLeModalita`
elencano tutti i valori degli enum (un test verifica che siano completi).

## Ipotesi da confermare

- Estas: opzione 0 = Estas, 1 = Non Estas.
- Le macchine non leggono l'orologio: l'ora arriva dentro l'evento.
- Triello: "Rivela" chiude la materia senza vincitore solo se era l'ultima domanda; con più domande per
  materia si continua (06/12: "ogni materia ha una sola domanda in teoria").
- Centos: a domande finite con la manche che corre la modalità finisce e i timer si fermano; "Nuova manche"
  riparte con le domande non giocate (proposte del 07/12, approvate con "ok procedi").

- Ghigliottina: il numero di coppie lo decide il CSV (avviso se non sono 5); "Rivela" ammesso anche sulla singola
  coppia; la parola finale si rivela solo dopo l'avvio del timer; il nome del round lo vede solo la plancia
  (proposte del 14/12, adottate con "ok procedi").

- Duelli (proposte del 15/12 approvate con "tutto ok"; la sbagliata non si segna più dal 20/12); niente "passo";
  "Rivela la parola" si può premere sempre e passa la palla con una parola nuova; la prima lettera esce dopo
  `lettera_ms`; il conto delle lettere non si azzera quando passa la palla; parole finite = duello chiuso senza vincitore.

## Prossimi passi

Timer liberi della plancia (RC-05), schema JSON con generatore dei tipi C++ e TypeScript, revisione grafica
della plancia (critique del 06/12).
