# Changelog

Tutte le modifiche di La Scossa, dalla più recente. Formato ispirato a
[Keep a Changelog](https://keepachangelog.com/it-IT/1.1.0/), versioni [SemVer](https://semver.org/lang/it/).

La versione sta nel file `VERSION`; l'immagine Docker ha lo stesso tag (`lascossa:<versione>`).
Ogni modifica aggiunge una riga in **Non rilasciato**. Al rilascio quella sezione prende numero e data.

## [Non rilasciato]

### Aggiunto

- **Avvio con un doppio clic sul Mac** (`sala/avvia.command`): accende Docker e il server, apre plancia e soundboard in
  Firefox e, in un Firefox a parte, gli schermi del pubblico della serata e del duello, che suonano senza bisogno di
  cliccarci sopra. Volendo, il pubblico si apre già a schermo intero sul proiettore (`MONITOR_KIOSK` in cima allo script).
- Alla fine dell'avvio, `sala/avvia.command` mostra anche gli indirizzi per aprire pubblico, duello e plancia da un
  altro dispositivo sulla stessa Wi-Fi: con l'IP del Mac e con il suo nome `.local`, che vale anche se l'IP cambia.
- `sala/avvia.command` si accorge da solo se il codice è cambiato (per esempio dopo un aggiornamento) e ricostruisce
  l'immagine prima di avviare il server: a codice invariato ci mette pochi secondi, altrimenti qualche minuto. Se la
  ricostruzione non riesce, avvisa e parte con la versione che c'era.
- L'avviso della soundboard sull'audio bloccato spiega come sbloccarlo in Firefox.
- **Suoni veri nella soundboard**: al posto di quelli di esempio ci sono i dieci effetti della serata, in tre gruppi
  ("Invece vero" sui tasti 1–5, "Scossa" su S e F, "Altri" su R, L e M), più il sottofondo in loop "La ghigliottina"
  (tasto G).
- **ESA, definizione della frase**: nel riquadro della soluzione compare una definizione (per esempio "Frase celebre,
  4 parole") già prima degli indizi, in bianco e corsivo. Resta lì durante gli indizi e allo scadere del tempo; con
  "Risposta giusta" o "Rivela" la frase prende il suo posto. Si scrive nella colonna `definizione` di `mod2_esa.csv`,
  facoltativa: senza, il riquadro resta vuoto come prima.
- **Ghigliottinas, montepremi e coppie animate**: in plancia si scrive il montepremi (campo "Montepremi" sotto i
  round), che compare in basso a sinistra in un riquadro oro e arancio, grande quanto le parole. Il titolo
  "Ghigliottinas" sta sempre in alto, nello stesso punto, anche prima della prima coppia. La colonna delle parole a
  destra parte dall'alto del palco, non più da sotto il riquadro punteggio. Finite le coppie il montepremi scivola
  sotto la colonna delle parole e ci resta durante il timer e la parola finale; al round dopo torna a sinistra. Le due parole della coppia entrano da
  sinistra una sotto l'altra, la seconda poco dopo la prima (`ghigliottina.comparsaParolaMs`, 800). Alla conferma la
  parola non scelta esce a sinistra; dopo la suspense la scelta cade sul montepremi: se è giusta diventa verde, ci
  rimbalza sopra ed esce a sinistra; se è sbagliata diventa rossa, taglia il montepremi a metà (con un breve scossone dello schermo, come un colpo
  pesante) e precipita in basso.
  In entrambi i casi la parola giusta compare poi nella colonna in alto a destra. Con "Rivela coppia" tutte e due le
  parole escono a sinistra, la giusta in verde, e il montepremi non cambia. Il montepremi è solo grafica: lo
  dimezza ogni parola sbagliata del round (per difetto, all'euro), riparte dal valore scritto a ogni round, e
  "Annulla" non lo tocca, come il riquadro punteggio. Finché non lo si scrive non compare. In plancia "Prossima
  coppia" e "Rivela" restano spenti finché l'animazione non è finita.

### Cambiato

- **Nuova veste dello schermo pubblico** (note dei conduttori): i titoli in alto sono più grandi, in rilievo e un po'
  più in basso; un titolo lungo come una categoria di Estas rimpicciolisce per stare su una riga. Domande e risposte
  hanno un carattere un po' più rotondo e la scritta bianca. La domanda sta in un riquadro oro metallizzato, più
  stondato e mai più piccolo di una misura fissa. Le risposte (anche anni, alternative, materie, indizi di ESA e parole
  della Ghigliottina) sono riquadri arancio metallizzato, senza bordino, più stondati e più in alto sul palco. La
  risposta selezionata non è più gialla: diventa lo stesso arancio più scuro, come un pulsante premuto. Verde e rosso
  dell'esito sono più accesi, con lo stesso effetto metallizzato. In Estas risposte e oggetto sono più vicini. La plancia resta
  com'era.
- **Riquadro della domanda sempre della stessa misura** in Estas, ¿Cuándo fue?, La Scossa e Triellos: una domanda
  lunga rimpicciolisce il testo invece di allargare il riquadro. In ¿Cuándo fue? il riquadro resta al suo posto, vuoto,
  mentre compaiono gli anni e quando cambia la domanda.
- In ¿Cuándo fue?, quando cambiano le date, anche il primo anno aspetta un attimo (1 secondo, come tra un anno e
  l'altro) invece di comparire subito.
- **ESA**: i tre riquadri degli indizi e sotto quello della soluzione stanno sempre al loro posto, anche vuoti; prima
  di ogni frase, anche la prima, si vede questa schermata con la barra del tempo piena e ferma. La soluzione compare nel
  suo riquadro, verde se indovinata e rossa se mostrata con "Rivela". Gli indizi arrivano uno ogni 1,5 secondi
  (`esa.letturaIndizioMs` in `config.json`, al posto di `esa.tempoLetturaIndizioSec`).
- **La Scossa**: domanda e alternative in un unico blocco; i 9 riquadri sono tutti uguali e le alternative hanno lo
  stesso carattere, il più grande che ci sta. Prima delle alternative, e tra un round e l'altro, resta solo il
  riquadro della domanda: con "Mostra alternative" ogni riquadro compare insieme al suo testo, uno alla volta.
- **Triellos**: le materie sono disposte a esagono con "Triellos" al centro, quelle già giocate in grigio. Scelta la
  materia, il pubblico vede una schermata con solo il nome della materia e il suo valore in euro (o la scossa), grandi al
  centro; con "Mostra domanda" arrivano la domanda e le alternative. Il valore si scrive in euro anche in plancia; le alternative arrivano
  una al secondo, la prima un secondo dopo la domanda.
- **Centos**: niente più i due pallini accanto alla barra dei 5 secondi, né sul pubblico né in plancia. Quante volte
  sono partiti i 5 secondi lo dice il pulsante ("Riavvia 5 s (2° concorrente)").

## [0.9.0] - 2026-12-20

Soundboard su una plancia a parte, regole delle modalità in plancia e le note dei conduttori su ESA, Triellos, Centos,
La Scossa, Duelli e Annulla.

### Aggiunto

- **Soundboard**: una plancia per i suoni, `/plancia-suoni`, apribile anche da un tablet o un telefono in rete. Un
  pulsante per suono, a gruppi; i suoni si mettono in `dati/suoni/` e si elencano in `dati/contenuti/suoni.csv`
  (nome, file, effetto o sottofondo, gruppo, volume, tasto).
- In alto si sceglie dove suona: sullo schermo pubblico della **serata** o su quello del **duello**.
- Gli effetti suonano una volta (ripremuti ripartono da capo); i sottofondi vanno in loop e ripremuti si fermano
  sfumando. Volume generale, "Ferma tutto" (anche con Esc) e un tasto per suono.
- La soundboard dice se lo schermo pubblico può suonare: il browser blocca l'audio finché qualcuno non clicca sulla
  pagina. Per non doverlo fare, avvia Chrome sul proiettore con `--autoplay-policy=no-user-gesture-required`.
- Sul portatile ci sono suoni segnaposto (in `dati/suoni/`, che resta fuori da git come le foto) finché non arrivano
  quelli veri. I suoni non toccano la partita: Annulla, Pausa e blackout li lasciano stare.
- **Regole in plancia**: accanto al nome della modalità (e nella plancia del duello) il pulsante "Regole" apre un
  riquadro con le regole, solo per i conduttori: il pubblico non le vede. Si scrivono in `dati/contenuti/regole.md`,
  una sezione per modalità; c'è una bozza da rivedere.
- Triellos: "Mostra l'elenco delle materie" riporta l'elenco sul pubblico tra una materia e l'altra, così il
  concorrente sceglie la prossima.
- Centos: "Pausa timer" ferma i 100 secondi e i 5 secondi ma lascia cambiare domanda (il pubblico la vede subito);
  "Riprendi timer" li fa ripartire. La Pausa generale resta in alto e blocca tutto.

### Cambiato

- "Annulla ultima azione" non toglie più il blackout né il riquadro punteggio: annulla l'ultima mossa di gioco e
  lascia lo schermo com'è.
- La Scossa: le alternative compaiono più lente, una ogni 0,8 secondi (prima 0,3).
- Centos: i 100 secondi partono un secondo e mezzo dopo che la domanda è sullo schermo (`centos.ritardoAvvioMs`).
- Duelli: la risposta sbagliata non si segna più (tolto il pulsante): chi ha la palla continua a provare con il suo
  orologio che corre. Quando compare una definizione, l'orologio parte dopo un secondo (`duelli.ritardoTimerMs`).

- ESA: allo scadere del tempo la frase **non compare più da sola** sul pubblico, che vede solo "Tempo scaduto". La
  mostra il conduttore con "Rivela frase", ora premibile anche a tempo scaduto; si può anche passare alla prossima
  senza mostrarla. La frase rivelata è bianca (neutra); quella indovinata resta verde.

## [0.8.3] - 2026-12-20

Il pubblico non lampeggia più quando si conferma una risposta.

### Corretto

- Alla conferma di una risposta (Estas, ¿Cuándo fue?, La Scossa, Triellos, Ghigliottinas) il pubblico non lampeggia
  più: per un istante mostrava già il verde o il rosso (con ⚡, tremolio o lama) prima di tornare giallo per la
  suspense. Ora la risposta resta gialla fino all'esito.

## [0.8.2] - 2026-12-15

Estas o non Estas più veloce: la schermata con la sola categoria resta solo al cambio di categoria.

### Cambiato

- Estas o non Estas: dopo "Prossimo oggetto" l'oggetto nuovo va **subito in onda**, senza la schermata con la sola
  categoria. Quella schermata resta quando si sceglie o si cambia categoria. In plancia, sotto "Prossimo oggetto", si
  vede già quale sarà l'oggetto dopo, con la soluzione.

## [0.8.1] - 2026-12-15

Duelli: l'iniziale della parola si vede subito, poi le lettere più veloci. Nomi nuovi per tre modalità.

### Cambiato

- La modalità 3 (Date) si chiama **¿Cuándo fue?** in plancia e sul pubblico.
- La modalità 5 (Triello) si chiama **Triellos** e la 7 (Ghigliottina) **Ghigliottinas**, in plancia e sul pubblico.
- Duelli: quando compare la definizione l'**iniziale della parola è già scoperta**; la seconda lettera arriva dopo
  3 s (`duelli.secondaLetteraSec`), poi una ogni 2 s (`duelli.lettereOgniSec`, prima 5 s). L'ultima resta per
  "Rivela la parola".

## [0.8.0] - 2026-12-15

Duelli, con plancia e pubblico propri; schermo pubblico raggiungibile dalla rete locale.

### Aggiunto

- **Duelli**, con una plancia e uno schermo pubblico tutti loro: `/plancia-duello` e `/pubblico-duello`. Il duello si
  prepara mentre la serata va avanti, anche a metà di una modalità; in sala basta passare alla scheda del pubblico del
  duello (nella finestra del proiettore tieni solo le due schede del pubblico: Ctrl+1 serata, Ctrl+2 duello).
- Nel duello si sceglie chi sta a sinistra (comincia) e chi a destra, poi "Via!". Il pubblico vede foto, nomi, due
  orologi a scalare e la definizione con le caselle della parola. Corre solo l'orologio di chi ha la palla; ogni 5 s
  si scopre una lettera a caso, mai l'ultima: quella la scopre "Rivela la parola".
- "Sbagliata" passa la palla all'altro sulla stessa parola; "Giusta" e "Rivela" danno una parola nuova all'altro,
  dopo 1,5 s in cui la parola chiusa resta a schermo. Chi arriva a zero perde.
- Le parole le sceglie il server a caso e non tornano mai, nemmeno nelle serate successive: lo storico è in
  `dati/duelli/usate.csv`, che si può svuotare o riempire a mano. Parole in `contenuti/mod8_duelli.csv`
  (`parola;definizione`), concorrenti in `contenuti/concorrenti.csv` (`nome;foto`), foto in `dati/foto/` (senza foto
  compaiono le iniziali). Tempi in `config.json`: `duelli.timerSec`, `duelli.lettereOgniSec`, `duelli.cambioParolaMs`.
- Il duello ha il suo Annulla e la sua Pausa: non toccano la serata. Il "Via" aspetta che i timer della serata siano
  in pausa.

### Cambiato

- **Annulla** toglie l'ultimo comando dei conduttori anche se dopo è scaduto un timer (ESA, Centos, Ghigliottina):
  prima annullava solo la scadenza, e il timer riscadeva subito.

- Lo **schermo pubblico si può aprire da un altro dispositivo** della rete locale:
  `http://<IP del portatile>:8080/pubblico`. Il server ora accetta connessioni dalla Wi-Fi sulla porta 8080
  (va aperta nel firewall del portatile). Chi è sulla stessa rete raggiunge anche la plancia: per proteggerla
  c'è il PIN in `dati/config.json`, oggi spento.

## [0.7.0] - 2026-12-14

Modalità 7 Ghigliottina.

### Aggiunto

- Modalità 7 **Ghigliottina**: per ogni coppia di parole il concorrente ne sceglie una. Se è giusta diventa verde;
  se è sbagliata diventa rossa, cala la lama e la giusta si accende di verde. In ogni caso la parola giusta va nella
  colonna a destra del proiettore. I round si scrivono in `contenuti/mod7_ghigliottina.csv` (di solito 5 coppie e
  la parola finale).
- Finite le coppie, "Avvia 2 minuti" fa partire il timer (`ghigliottina.timerSec`) con le parole nella colonna; allo
  scadere compare "Tempo!". "Rivela la parola finale" è un pulsante a parte, verde: la parola finale compare al centro.
  Se la risposta è giusta, e il montepremi, lo dicono i conduttori.

## [0.6.0] - 2026-12-08

Modalità 6 Centos.

### Aggiunto

- Modalità 6 **Centos**: una manche di 100 s (`centos.durataSec`) in cui le domande vanno in onda una dopo
  l'altra. I 100 s non si fermano mai, tranne con "Pausa". Le domande si scrivono in
  `contenuti/mod6_centos.csv`, con la risposta facoltativa: la vedono solo i conduttori.
- **5 s per il concorrente**: li avvia la plancia con "Avvia 5 s" e si possono riavviare una volta per il
  secondo concorrente (`centos.tentativoSec`, `centos.avviiPerDomanda`). Sul proiettore c'è una barra
  azzurra con due tacche; quando scadono compare "Tempo!", ma la domanda resta.
- **"Prossima domanda"** manda in onda la domanda successiva e rimette i 5 s pieni. Chi risponde e se la
  risposta è giusta lo decidono i conduttori a voce, come il punteggio.
- **Fine della manche**: sul proiettore compare "Tempo!". "Nuova manche" fa partire altri 100 s con le
  domande non ancora giocate.

## [0.5.0] - 2026-12-07

Modalità 5 Triello.

### Aggiunto

- Modalità 5 **Triello**: ogni round è una materia, con una domanda a 4 alternative (A, B, C, D) e un
  valore, in punti oppure la scossa. Le domande si scrivono in `contenuti/mod5_triello.csv`.
- **Materia a scatola chiusa**: prima della scelta il proiettore mostra l'elenco delle materie; scelta la
  materia, si vede solo il suo nome. Domanda e valore compaiono insieme con "Mostra domanda", e le
  alternative una alla volta (ogni `triello.comparsaAlternativaMs`, 0,4 s; con 0 tutte insieme).
- **L'errore non chiude la domanda**: l'alternativa sbagliata diventa rossa, resta rossa e non si può più
  scegliere; un altro concorrente risponde sulla stessa domanda. Chi risponde lo decidono i conduttori.
- **La risposta giusta chiude la materia**: diventa verde e il valore si accende. Con "Rivela risposta" la
  giusta compare tratteggiata e la materia si chiude senza vincitore. Una materia chiusa non torna e sul
  proiettore compare spenta nell'elenco.
- **Plancia**: vede sempre domanda, risposta giusta e valore, anche prima di mostrarli; sceglie la materia
  dall'elenco o passa alla prima aperta con "Prima materia" / "Prossima materia".
- **Suspense**: dopo la conferma l'alternativa resta gialla per 2 s (`triello.attesaEsitoMs`) e il valore
  non si accende prima dell'esito.

## [0.4.0] - 2026-12-06

Modalità 4 La Scossa.

### Aggiunto

- Modalità 4 **La Scossa**: ogni round è una domanda con 9 alternative, di cui una sola sbagliata (la
  scossa). Le alternative stanno sotto la domanda, su tre righe e tre colonne.
- **Prima la domanda, poi le alternative**: all'apertura del round il proiettore mostra solo la domanda,
  così i conduttori possono leggerla e spiegarla; con "Mostra alternative" le 9 alternative compaiono una
  alla volta (ogni `lascossa.comparsaAlternativaMs`, 0,3 s; con 0 compaiono tutte insieme).
- **Le giuste restano verdi**: ogni alternativa giusta scelta diventa verde e il round continua con le
  altre. Chi prende la scossa la fa diventare rossa, con lampo e tremolio, e il round finisce. Le giuste
  non ancora scelte restano neutre.
- **Altri modi di chiudere il round**: quando le 8 giuste sono state trovate tutte il round finisce da
  solo; con "Rivela scossa" lo chiude il conduttore (per esempio se il concorrente si ferma). In entrambi
  i casi la scossa compare con il bordo tratteggiato rosso.
- **Suspense**: dopo la conferma l'alternativa resta gialla per 2,5 s (`lascossa.attesaEsitoMs`) prima
  di diventare verde o rossa; intanto il proiettore non lascia capire com'è andata.
- **Plancia**: vede sempre dove sta la scossa (⚡), anche prima di mostrare le alternative; sceglie il
  round dall'elenco o passa al primo non giocato con "Prossimo round". Un round giocato non torna e si
  cambia round solo a round finito. Chi risponde lo decidono i conduttori, come nelle altre modalità.
- Contenuti in `dati/contenuti/mod4_lascossa.csv` (`domanda;alt1;…;alt9;sbagliata`, una riga per round,
  alternative nell'ordine delle colonne). Un errore nel file (alternativa vuota o ripetuta, `sbagliata`
  non tra 1 e 9) blocca l'avvio indicando file e riga. Nella preparazione della serata la plancia mostra
  quanti round sono stati caricati.

## [0.3.0] - 2026-12-03

Modalità 3 Date; Estas senza turni; domanda e punteggio ridisegnati sul proiettore.

### Aggiunto

- Modalità 3 **Date**: ogni round ha 4 anni, che all'apertura compaiono sul proiettore uno alla volta
  (ogni `date.comparsaAnnoMs`, 1 s), e una serie di domande. L'anno sbagliato diventa rosso e resta rosso,
  e si riprova sulla stessa domanda; si passa alla domanda successiva solo dopo quella giusta (o con
  "Rivela anno"). Prima di ogni domanda il pubblico vede solo gli anni e la plancia l'anteprima con la
  risposta. Il turno lo gestiscono i conduttori. Contenuti in `dati/contenuti/mod3_date.csv`
  (`anno1;anno2;anno3;anno4;domanda;anno_corretto`: le righe con gli stessi 4 anni sono un round).
- Nella preparazione della serata la plancia mostra quante frasi di ESA e quanti round e domande di Date
  sono stati caricati.

### Modificato

- **Estas senza turni**: la plancia non mostra più il concorrente di turno né "Passa turno"; chi
  risponde lo decidono i conduttori, come in ESA e Date.
- Il riquadro del punteggio sul proiettore sta **in alto a destra**, più piccolo: in basso copriva il
  quarto anno di Date. Il titolo in alto (categoria, nome della modalità) va a capo prima di finirci sotto.
- Sul proiettore la domanda sta in un **riquadro chiaro con il bordo giallo**, che stacca dallo sfondo
  scuro: l'oggetto di Estas e la domanda di Date (e così le modalità future).
- Date sul proiettore: domanda in alto, i 4 anni sotto **su due righe e due colonne**, fermi nello stesso
  punto prima e dopo la comparsa della domanda; una domanda lunga va su più righe senza coprirli.

## [0.2.0] - 2026-11-27

Modalità 2 ESA e primi timer di gioco.

### Aggiunto

- Modalità 2 **ESA**: tre indizi che compaiono uno alla volta (ogni `esa.tempoLetturaIndizioSec`, 3 s),
  poi il timer di risposta (`esa.timerRispostaSec`, 30 s) disegnato come una barra che si accorcia.
  La frase si rivela alla risposta giusta, con "Rivela frase" o allo scadere del tempo; dopo lo scadere
  il conduttore può ancora darla per giusta. Prima di ogni frase il pubblico vede solo il titolo e la
  plancia l'anteprima con la soluzione. Contenuti in `dati/contenuti/mod2_esa.csv`.
- Timer di gioco gestiti dal server: la scadenza è registrata come un clic, si fermano con la pausa
  generale, e plancia e pubblico li disegnano con l'ora del server.
- Annulla con un timer che corre, e la ripresa dopo un crash, mettono la serata in pausa generale con il
  timer fermo: si riparte con "Riprendi", senza che il timer scada da solo per il tempo passato.

## [0.1.0] - 2026-11-27

Prima versione giocabile: la serata con la modalità 1.

### Aggiunto

- Serata: lobby, scelta libera della modalità, pausa generale, blackout, riquadro punteggio a comparsa.
- Modalità 1 **Estas o non Estas**: categorie, attesa prima di ogni oggetto (il pubblico vede solo la
  categoria, la plancia l'oggetto in arrivo), regola giallo → verde/rosso, rivela soluzione, turni.
- Suspense dell'esito: dopo la conferma il pubblico tiene il giallo per `estas.attesaEsitoMs`
  (default 2000 ms) e poi colora; intanto in plancia "Prossimo oggetto" e il cambio categoria sono spenti.
- Annulla ultima azione; registro eventi in `dati/partite/*.jsonl` e ripresa dopo un crash; nuova partita.
- Server C++20 (Crow, WebSocket) con plancia, pubblico e pagina `/debug` in React.
- Contenuti da CSV e parametri da `dati/config.json`, con errori che indicano file e riga.
- Immagine Docker multi-stage che compila e testa tutto; versione nel file `VERSION`.

### Corretto

- Sul proiettore la risposta scelta e il suo esito (giallo, verde, rosso) non si vedevano: una regola
  CSS del pubblico copriva i colori degli stati. Ora si vedono come in plancia.

### Documentazione

- Analisi dei requisiti e del problema/architettura.
- Duelli analizzati come seconda partita accanto alla serata (RC-15 … RC-20); regole di gioco rimandate.
- Due tipi di timer (RC-05): timer di gioco nel server, timer liberi creati dalla plancia.

[Non rilasciato]: https://github.com/MarcoCrisafulli5/LaScossa/compare/v0.9.0...HEAD
[0.9.0]: https://github.com/MarcoCrisafulli5/LaScossa/compare/v0.8.3...v0.9.0
[0.8.3]: https://github.com/MarcoCrisafulli5/LaScossa/compare/v0.8.2...v0.8.3
[0.8.2]: https://github.com/MarcoCrisafulli5/LaScossa/compare/v0.8.1...v0.8.2
[0.8.1]: https://github.com/MarcoCrisafulli5/LaScossa/compare/v0.8.0...v0.8.1
[0.8.0]: https://github.com/MarcoCrisafulli5/LaScossa/compare/v0.7.0...v0.8.0
[0.7.0]: https://github.com/MarcoCrisafulli5/LaScossa/compare/v0.6.0...v0.7.0
[0.6.0]: https://github.com/MarcoCrisafulli5/LaScossa/compare/v0.5.0...v0.6.0
[0.5.0]: https://github.com/MarcoCrisafulli5/LaScossa/compare/v0.4.0...v0.5.0
[0.4.0]: https://github.com/MarcoCrisafulli5/LaScossa/compare/v0.3.0...v0.4.0
[0.3.0]: https://github.com/MarcoCrisafulli5/LaScossa/compare/v0.2.0...v0.3.0
[0.2.0]: https://github.com/MarcoCrisafulli5/LaScossa/compare/v0.1.0...v0.2.0
[0.1.0]: https://github.com/MarcoCrisafulli5/LaScossa/releases/tag/v0.1.0
