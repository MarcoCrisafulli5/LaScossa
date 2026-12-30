# La Scossa: analisi dei requisiti

Nov 23, 2026 · @Marco

## 1. Obiettivo e contesto

L'app sostituisce il PowerPoint usato finora per condurre La Scossa, quiz parodia de L'Eredità, con un'applicazione web che gira in due schede del browser: la **plancia di comando** per i conduttori e lo **schermo pubblico** proiettato in sala.

Il PowerPoint ha tre limiti che l'app deve superare: lo stato di gioco (chi ha risposto, quali risposte sono già bruciate, i punti) vive solo nella testa dei conduttori; ciò che vede il pubblico e ciò che vedono i conduttori coincidono, quindi le soluzioni non possono stare a schermo; timer e animazioni sono rigidi e legati alla sequenza delle slide.

Fonte delle regole: il file *MODALITA' 1 - Estas o non Estas.md*, che descrive 8 modalità (7 giochi più i Duelli). Dove le regole non bastano, il documento segna un'ipotesi o una domanda aperta.

## 2. Attori e scenario d'uso

| Attore | Cosa vede | Cosa fa |
| --- | --- | --- |
| Conduttori (ipotesi: 2) | Plancia: domanda, soluzione, stato, pulsanti | Avviano round, segnano risposte giuste o sbagliate, gestiscono timer e turni |
| Pubblico in sala | Schermo pubblico sul proiettore | Guarda, non interagisce |
| Concorrenti | Lo stesso schermo pubblico | Rispondono a voce; nessun dispositivo in mano&#32; |
| Autore dei contenuti | Editor delle domande (prima della serata) | Prepara categorie, domande, date, parole, foto |

Scenario di riferimento (confermato il 24/11: MacBook M4, Wi-Fi presente in sala): un solo portatile collegato al proiettore come schermo esteso. La scheda pubblico va a schermo intero sul proiettore, la plancia resta sul monitor del portatile. I conduttori usano mouse, tastiera o touchpad del portatile.

Plancia sullo stesso dispositivo.

## 3. Architettura proposta

Un'unica applicazione web aperta in due schede dello stesso browser: la plancia tiene lo stato della partita e lo invia allo schermo pubblico, che si limita a mostrarlo.

&#91;embedded content: architettura proposta · 2 schede, 1 computer\]

Niente server e niente internet: le schede dello stesso browser si parlano direttamente. Lo stato salvato in locale permette di riaprire la plancia senza perdere la partita. Se si sceglie la plancia su un altro dispositivo, serve un piccolo server locale nel portatile e una rete Wi-Fi.

### 3.1 Opzioni: solo browser o server containerizzato

Decisione del 24/11: **server containerizzato da subito (opzione B)**. Copre sia il caso "un solo portatile" sia la plancia su tablet, e il costo in più cade tutto sulla base comune, non sulle 8 modalità.

|  | A. Solo browser, plancia predisposta | B. Server containerizzato |
| --- | --- | --- |
| Come funziona | Un file HTML aperto in due schede; le schede si parlano dentro il browser. Il canale di comunicazione è un modulo separato, sostituibile in futuro con un server | Un container (Docker) con un piccolo server web; da qualsiasi browser si apre l'indirizzo e si sceglie "Plancia" o "Pubblico". Plancia e pubblico si aggiornano in tempo reale (WebSocket) |
| Plancia su altro dispositivo | No, va rifatto il canale quando servirà | Sì, qualsiasi dispositivo sulla stessa rete Wi-Fi |
| Stesso portatile, senza rete | Sì | Sì: il browser si collega al container sullo stesso portatile (localhost), niente Wi-Fi né internet |
| Cosa serve in sala | Solo un browser | Docker installato sul portatile; per altri dispositivi, una rete Wi-Fi locale (anche un router portatile o l'hotspot del telefono) |
| Stato della partita | Nel browser della plancia | Nel server: si può ricaricare o chiudere qualsiasi scheda senza perdere nulla; più plance possono collegarsi insieme |
| Contenuti | File locali caricati dalla plancia | File nel container o caricati via plancia; foto servite dal server |
| Complessità di realizzazione | Bassa: tutto in un'unica pagina | Media: un server, la riconnessione automatica se la rete cade, il container. Stima: la base comune costa circa un terzo in più; le modalità costano uguale |
| Rischi | Rifare la comunicazione in futuro; nessuna resilienza se la scheda plancia si chiude | Docker non presente o bloccato sul portatile della serata; Wi-Fi della sala instabile; firewall che blocca la porta |

Mitigazioni per B: lo stesso server si avvia anche senza Docker (un comando o un eseguibile), così il container è comodo ma non obbligatorio; la plancia mostra sempre se è collegata; prova tecnica in sala già alla Fase 1. Per ora plancia e pubblico girano sullo stesso MacBook M4 (localhost); l'immagine Docker si pubblica multi-architettura (linux/arm64 e linux/amd64), così gira nativa sia sul Mac sia su un PC.

Il ruolo (plancia o pubblico) si sceglie all'apertura. Domanda collegata: la plancia va protetta con un PIN, per evitare che qualcuno in sala sulla stessa Wi-Fi la apra?

### 3.2 Ogni modalità è una macchina a stati

Ogni modalità, e dentro di essa ogni domanda, è modellata come una macchina a stati finiti (FSM): stati espliciti, eventi con nome, transizioni ammesse dichiarate in anticipo.

- **Eventi, non comandi liberi.** Ogni pulsante della plancia e ogni scadenza di timer è un evento (es. `SELEZIONA`, `CONFERMA_GIUSTA`, `TIMER_SCADUTO`). Il server applica solo le transizioni previste dallo stato corrente e rifiuta le altre.
- **Stato unico e visibile.** La plancia mostra sempre lo stato corrente e solo i pulsanti degli eventi ammessi; lo schermo pubblico disegna lo stato, senza logica propria.
- **Registro delle transizioni.** Ogni transizione è salvata con ora, evento, stato di partenza e di arrivo: serve per il debug e per ripercorrere una partita.
- **Annulla = torna allo stato precedente**, letto dal registro.
- **Pausa** congela i timer senza cambiare stato.
- **Due livelli:** una FSM della serata (scelta della modalità e del round) che contiene le FSM delle singole modalità.

&#91;embedded content: esempio: Modalità 3 Date come macchina a stati\]

Le FSM delle altre modalità si disegnano allo stesso modo nella fase di progettazione, una per modalità.

Valutare containerizzazione per semplicita' di esecuzione e gestione. Docker.

In tal caso definire archiettura server/client . da valutare.

## 4. Requisiti funzionali comuni

Questi requisiti valgono per tutte le modalità e vanno costruiti una volta sola.

| ID | Requisito | Priorità |
| --- | --- | --- |
| RC-01 | Aprire la plancia e lo schermo pubblico come due schede dello stesso browser; ogni azione in plancia si riflette sul pubblico in meno di 0,5 s | Must |
| RC-02 | La plancia mostra informazioni riservate (soluzioni, domanda successiva, note, regole della modalità) che non compaiono mai sullo schermo pubblico. Le regole di ogni modalità si aprono con il pulsante "Regole" e si scrivono in contenuti/regole.md (deciso il 20/12) | Must |
| RC-03 | Menu della serata: scegliere la modalità, il round e il set di domande da giocare, in qualsiasi ordine; al termine di ogni modalità si sceglie liberamente la successiva, nessuna scaletta fissa | Must |
| RC-04 | Anagrafica concorrenti: nomi (e foto per i Duelli), concorrente di turno evidenziato, passaggio al successivo. Numero di concorrenti nel file di configurazione; tutte le modalità funzionano con qualsiasi numero, tranne i Duelli (sempre 2, con foto) | Must |
| RC-05 | Timer comandati dalla plancia: avvio, pausa, reset, durata configurabile, visibili su entrambe le schede; pulsante unico "Pausa generale" che ferma e riprende tutti i timer attivi insieme (anche i 2 dei Duelli e i 2 di Centos). Ogni timer ha un'etichetta in plancia (es. "ESA – risposta", "Duello – sx") e si mette in pausa anche da solo. Di norma è attivo un solo timer alla volta; unica eccezione i Duelli, con un timer per giocatore.\
Due tipi di timer (deciso il 27/11). Timer di gioco: gestiti dalla regia nel server, governano eventi della partita (la scadenza è un evento registrato), visibili su plancia e pubblico, pausabili dalla plancia e dalla Pausa generale. Timer liberi: elementi a schermo creati dalla plancia (avvio, pausa, riavvio) che non governano nulla; servono per momenti che la regia non controlla. | Must |
| RC-06 | Pulsanti di esito: risposta giusta, sbagliata, passa turno, mostra soluzione. Regola standard per tutte le modalità a scelta: il conduttore seleziona in plancia la risposta del concorrente, che sul pubblico si evidenzia in giallo; poi la conferma e diventa verde se giusta, rossa se sbagliata. Ogni modalità può disattivarla (ESA e Duelli, che hanno risposte aperte; Centos non giudica affatto, deciso il 07/12). Suspense (deciso il 27/11): dopo la conferma il pubblico tiene la selezione gialla per un'attesa configurabile per modalità (default 2 s), poi mostra verde o rosso; intanto la plancia tiene spento il passaggio all'oggetto successivo. Il ritardo vive solo nel frontend | Must |
| RC-07 | Annulla ultima azione, per rimediare a un clic sbagliato in diretta. Blackout e riquadro punteggio non si annullano: restano come sono (deciso il 20/12) | Must |
| RC-08 | Schermata "di attesa" con logo La Scossa, richiamabile in ogni momento (blackout del pubblico) | Should |
| RC-09 | Contenuti caricati da file (domande, categorie, date, parole, foto), modificabili senza toccare il codice | Must |
| RC-10 | Scorciatoie da tastiera per le azioni più frequenti. non necessario ma potrebbe tornare utile. | Should |
| RC-11 | Soundboard su una plancia a parte, `/plancia-suoni`, usabile anche da un altro dispositivo (deciso il 15/12). Un pulsante per suono, a gruppi, da `contenuti/suoni.csv`; effetti e sottofondi in loop che si fermano sfumando; volume generale, "Ferma tutto", scorciatoie da tastiera. Il suono esce dallo schermo pubblico scelto in soundboard (serata o duello) entro 200 ms; la soundboard mostra se quello schermo può suonare. Fase successiva: suoni automatici sugli esiti (giusto, sbagliato, scossa, timer scaduto) | Must (automatici: Could) |
| RC-12 | Punteggio o montepremi: lo tengono i conduttori. L'app offre un riquadro a comparsa, compilato in plancia, che si mostra e si nasconde sullo schermo pubblico a comando, in alto a destra (deciso il 03/12). Nella Ghigliottina c'è in più un montepremi solo grafico, per l'immersione: lo scrivono i conduttori in plancia all'inizio, sta in basso a sinistra e una parola sbagliata lo dimezza (deciso il 30/12) | Da definire |
| RC-13 | Segnare le domande già usate, per non riproporle nella stessa serata | MUST |
| RC-14 | Riprendere la partita dopo un ricaricamento accidentale della pagina | MUST |

### 4.1 Formato dei contenuti (proposta)

Un file CSV per modalità, una riga per domanda o oggetto, separatore punto e virgola (Excel in italiano lo apre e lo salva così), codifica UTF-8. Il recupero dei contenuti dal PowerPoint e i parser si fanno in seguito.

| File | Colonne |
| --- | --- |
| mod1\_estas.csv | categoria; oggetto; appartiene (si/no) |
| mod2\_esa.csv | indizio1; indizio2; indizio3; soluzione; definizione (facoltativa, 30/12) |
| mod3\_date.csv | anno1; anno2; anno3; anno4; domanda; anno\_corretto (una riga per domanda; le righe con gli stessi 4 anni, nello stesso ordine, formano un round: il nome del round sono i suoi anni. Deciso il 03/12, prima c'era una colonna round) |
| mod4\_lascossa.csv | domanda; alt1 … alt9; sbagliata (1-9) (una riga = un round; alternative nell'ordine delle colonne. Deciso il 06/12, prima c'era una colonna round) |
| mod5\_triello.csv | materia; domanda; a; b; c; d; corretta (a-d); valore (intero positivo o SCOSSA) (le righe con la stessa materia formano un round; in teoria una domanda per materia. Deciso il 06/12) |
| mod6\_centos.csv | domanda; risposta (facoltativa, anche come colonna: la vede solo la plancia. Deciso il 07/12) |
| mod7\_ghigliottina.csv | round; parola\_a; parola\_b; corretta (a/b); soluzione\_finale (le righe con lo stesso round formano il round, una coppia per riga; la soluzione finale si ripete uguale su ogni riga; di solito 5 coppie. Deciso il 14/12) |
| mod8\_duelli.csv | parola; definizione |
| concorrenti.csv | nome; foto (nome file nella cartella foto) |

Esempio per la Modalità 1:

```csv
categoria;oggetto;appartiene
Piatti tipici regionali;Arancini;si
Piatti tipici regionali;Sushi;no
Piatti tipici regionali;Pizzoccheri;si
```

## 5. Requisiti per modalità

Per ogni modalità: cosa mostra lo schermo pubblico, cosa offre la plancia e cosa manca nelle regole.

| Modalità | Schermo pubblico | Plancia conduttori | Da chiarire |
| --- | --- | --- | --- |
| 1. Estas o non Estas | Categoria in alto, oggetto corrente; due pulsanti (Estas / Non Estas) che si illuminano sulla risposta data. All'apertura di una categoria compare solo la categoria, grande, per soffermarsi su regole e dubbi senza la domanda a schermo (deciso il 25/11); tra un oggetto e l'altro della stessa categoria niente attesa (deciso il 15/12). Riquadro della domanda di misura standard (deciso il 29/12) | Elenco categorie (più di 10 oggetti ciascuna) con la soluzione accanto a ogni oggetto; cambio categoria a ogni domanda; segna giusto o sbagliato; mentre il pubblico vede solo la categoria, anteprima dell'oggetto in arrivo con la soluzione e pulsante "Mostra oggetto"; durante l'oggetto, anteprima del prossimo | Risolto: segue la regola giallo → verde/rosso di RC-06. Turni non gestiti dall'app: chi risponde lo decidono i conduttori (deciso il 03/12). Quanti oggetti per concorrente? |
| 2. ESA | Indizi che compaiono in sequenza, poi timer; frase corretta rivelata. Deciso il 29/12: i tre riquadri degli indizi e sotto il riquadro della soluzione stanno sempre al loro posto, anche vuoti (gli indizi non si spostano quando compare la soluzione). La soluzione compare nel suo riquadro, che diventa verde se indovinata e rosso se mostrata con "Rivela" (durante il gioco o dopo lo scadere). Prima di ogni frase, anche la prima, la stessa schermata con i riquadri vuoti e la barra del timer piena e ferma. Deciso il 30/12: nel riquadro della soluzione compare la definizione della frase (es. "Frase celebre, 4 parole") già prima degli indizi; resta durante gli indizi e allo scadere, e la frase la sostituisce con "Risposta giusta" o "Rivela" | Frase soluzione sempre visibile; avvio sequenza indizi; pulsante "Rivela" in qualsiasi momento; giudizio del conduttore sulla frase esatta | Risolto il 27/11: sempre 3 indizi, uno ogni 1,5 s (esa.letturaIndizioMs, 1500, deciso il 29/12; fino ad allora 3 s con esa.tempoLetturaIndizioSec; svelati dal frontend); il timer è un timer di gioco del server, parte dopo il terzo indizio, si ferma con la Pausa generale. Allo scadere la frase non compare da sola (cambiato il 20/12; prima si rivelava): la mostra il conduttore con "Rivela", nel riquadro rosso (dal 29/12; in colore neutro dal 20/12). Niente turni: allo scadere frase nuova e concorrente nuovo. Durata del timer da definire (30 s provvisori). |
| 3. Date | Domanda in alto e sotto le 4 date, su due righe e due colonne (deciso il 03/12); la data sbagliata diventa rossa e resta rossa. Deciso il 29/12: il riquadro della domanda ha la misura standard, uguale in tutte le modalità con la domanda (pensata per 3 righe: il testo si rimpicciolisce se non ci sta, il riquadro non cambia mai misura); quando cambia la domanda il riquadro resta e si svuota | Data corretta evidenziata; clic su una data = risposta del concorrente di turno; dopo un errore risponde un altro concorrente (scelto dai conduttori); nuova domanda solo dopo risposta giusta; pulsante cambio round (cambia le date) | Risolto: date solo come anno (es. 1968); ogni round ha 4 date proprie e può avere più domande, in numero libero. Deciso il 03/12: all'apertura del round i 4 anni compaiono uno alla volta (intervallo date.comparsaAnnoMs in config, 1 s; dal 29/12 anche il primo aspetta un intervallo, così al cambio delle date non compare subito); prima di ogni domanda il pubblico vede solo gli anni e la plancia l'anteprima con la risposta ("Mostra domanda"); gli anni nell'ordine del CSV e di nuovo neutri a ogni domanda; si passa alla domanda successiva dopo quella giusta o con "Rivela"; il turno non lo gestisce l'app ma i conduttori. |
| 4. La Scossa | Domanda in alto e 9 alternative su tre righe e tre colonne. Prima di ogni round solo la domanda; le alternative compaiono una alla volta (deciso il 06/12). Deciso il 29/12: domanda e alternative in un unico blocco al centro del palco, con la griglia più stretta; riquadro della domanda di misura standard e 9 riquadri tutti della stessa misura, con il testo delle alternative più grande (il più grande che ci sta); tra un round e l'altro, e prima delle alternative, resta solo il riquadro della domanda, e con "Mostra alternative" ogni riquadro compare insieme al suo testo, uno alla volta | Alternativa sbagliata evidenziata; clic sull'alternativa scelta; elenco dei round con quelli giocati segnati, più "Prossimo round"; "Rivela scossa" | Risolto: l'alternativa scelta si evidenzia prima (colore di selezione: parametro grafico, definito nel frontend), poi diventa verde se corretta e rossa se è quella sbagliata (la scossa). Deciso il 06/12: le giuste restano verdi e il round continua; il round finisce con la scossa (rossa, con un effetto "scossa" in CSS; le giuste non scelte restano neutre), con 8 giuste su 8 (fine automatica, la scossa compare come scampata) o con "Rivela scossa" (mostra solo la scossa); un round giocato non torna; alternative nell'ordine del CSV; suspense di 2,5 s (lascossa.attesaEsitoMs) e comparsa ogni 0,8 s (lascossa.comparsaAlternativaMs; 0,3 s fino al 20/12), entrambe configurabili; turni non gestiti dall'app. Cosa succede al concorrente dopo la scossa: lo decidono i conduttori. |
| 5. Triello | Prima della scelta le materie disposte a esagono, con "Triellos" al centro; quelle giocate in grigio spento (pieno, senza bagliore né trasparenza). L'esagono è pensato per 6 materie: con meno restano vertici vuoti, con più si torna alla griglia (deciso il 29/12). Scelta la materia, una schermata intermedia con solo il suo nome e il valore in euro (o la scossa), grandi al centro, prima della domanda (deciso il 29/12; dal 06/12 era a scatola chiusa, solo il nome). Con "Mostra domanda" compare la domanda e poi le 4 alternative, la prima un secondo dopo e poi una al secondo, su due righe e due colonne (deciso il 06/12, tempi del 29/12) | Materie con quelle giocate segnate, più "Prossima materia"; anteprima della domanda con risposta giusta e valore; clic sull'alternativa scelta; "Rivela risposta" | Risolto il 06/12: i valori vengono dal CSV, il concorrente non li sceglie; si gioca a turni tra 3 concorrenti, ma i turni li gestiscono i conduttori (l'app no). L'alternativa sbagliata resta rossa e la domanda resta aperta per un altro concorrente; la giusta (verde, valore che si accende) chiude la materia; "Rivela" chiude la domanda (e la materia, se non ha altre domande: in teoria ogni materia ne ha una). Il valore va in onda con la materia, prima della domanda (dal 29/12; fino ad allora solo con la domanda): non è una soluzione, quindi può stare nella vista del pubblico. Suspense 2 s (triello.attesaEsitoMs), comparsa ogni 1 s (triello.comparsaAlternativaMs, 1000 dal 29/12; prima 0,4 s), con la prima alternativa un intervallo dopo la domanda. Punti tenuti dai conduttori (RC-12). Dal 20/12 la plancia rimette l'elenco delle materie sul pubblico tra una materia e l'altra, per far scegliere la prossima al concorrente. |
| 6. Centos | Una domanda alla volta, il timer della manche (100 s) e quello dei 5 s del concorrente, con due tacche per i due avvii; "Tempo!" quando scadono i 5 s e a fine manche (deciso il 07/12) | Domanda in onda con la risposta (se c'è nel CSV) e la prossima in anteprima; "Avvia la manche", "Avvia 5 s" (al massimo due volte per domanda), "Prossima domanda", "Pausa timer/Riprendi timer"; "Nuova manche" a tempo scaduto | Risolto il 07/12: la manche dura 100 s e non si ferma da sola: la congelano la Pausa generale e, dal 20/12, la pausa dei timer di Centos, che lascia cambiare domanda. Parte 1,5 s dopo la prima domanda (centos.ritardoAvvioMs, 20/12); le domande vanno in onda in sequenza con "Prossima domanda", che rimette i 5 s pieni e fermi. I 5 s li avviano i conduttori, uno per concorrente, al massimo due volte per domanda; la loro scadenza non cambia la domanda. Turni, giudizio e punti li tengono i conduttori a voce; quanti concorrenti giocano è fuori scope (in futuro, banner solo grafici). Finita la manche, "Nuova manche" riparte con le domande non giocate. Parametri centos.durataSec, centos.tentativoSec, centos.avviiPerDomanda. |
| 7. Ghigliottina | Coppie di parole (5 scelte), le parole scelte salgono in alto a destra; timer di 2 minuti con le 5 parole; poi la parola soluzione | Parola corretta di ogni coppia; registrazione della scelta; avvio timer; rivelazione | Risolto il 14/12: una scelta per coppia; la giusta diventa verde, la sbagliata rossa (cala la lama, solo grafica) e la giusta si rivela. In ogni caso la parola giusta va nella colonna a destra, sotto il riquadro punteggio (larga fino a metà palco). Finite le coppie, il timer (2 minuti, ghigliottina.timerSec) lo avviano i conduttori, una volta sola; durante il timer le parole restano nella colonna e al centro c'è solo il timer. "Rivela la parola finale" è un pulsante a parte, diverso dal rivela della coppia; ogni rivela si illumina di verde (dettaglio grafico rivedibile). Nessun giudizio sulla parola finale nell'app: lo danno i conduttori. Suspense 2 s (ghigliottina.attesaEsitoMs). Dal 30/12 montepremi e animazione: il montepremi è solo grafica (non un requisito di gioco), lo scrivono i conduttori in plancia all'inizio della Ghigliottina e compare in basso a sinistra in un riquadro oro e arancio. Le due parole entrano a sinistra una sotto l'altra, prima una e poi l'altra (ghigliottina.comparsaParolaMs, 0,8 s). Alla conferma la non scelta esce a sinistra; dopo la suspense la scelta scende fino a colpire il montepremi: se è giusta rimbalza ed esce a sinistra, se è sbagliata taglia il montepremi dimezzandolo (per difetto, all'euro) ed esce in basso. In entrambi i casi la parola giusta compare poi nella colonna in alto. Con "Rivela coppia" le due parole escono a sinistra e il montepremi non cambia. Il dimezzamento vale per il round: a ogni round si riparte dal valore scritto. |
| 8. Duelli | Due concorrenti con foto, sinistra e destra; parola o definizione con lettere che compaiono a caso; due timer | Soluzione; comparsa lettere automatica o a comando; ultima lettera solo a comando; alternanza sx/dx; due timer indipendenti | Risolto il 27/11 e il 15/12: lettere automatiche ogni N secondi, l'ultima solo con "Rivela la parola"; due orologi a scalare come negli scacchi; plancia e pubblico dedicati. Requisiti e decisioni nella sezione 5.1. |

### 5.1 Duelli (analizzati il 27/11, decisi il 15/12)

Il duello è un gioco a sé, con plancia, schermo pubblico, registro e Annulla propri. Si prepara in background mentre la serata va avanti, anche a metà di una modalità; in sala si passa alla scheda del pubblico del duello sul proiettore.

| ID | Requisito | Priorità |
| --- | --- | --- |
| RC-15 | Duello in qualsiasi momento della serata, anche a metà di una modalità, avviato dalla plancia del duello. La serata resta dov'era: il "Via" del duello aspetta che i suoi timer siano in pausa (deciso il 15/12) | Must |
| RC-16 | Plancia e schermo pubblico del duello dedicati, su indirizzi propri (/plancia-duello, /pubblico-duello). Niente comando "in onda": sul proiettore si cambia scheda (deciso il 15/12; nella finestra del proiettore solo le due schede del pubblico) | Must |
| RC-17 | Registro e Annulla del duello separati da quelli della serata: annullare in una plancia non tocca l'altra; dopo un crash si riprendono entrambi | Must |
| RC-18 | Storico delle parole dei duelli in un file a parte in dati/, valido tra serate diverse e modificabile a mano (per azzerarlo o precaricare le parole degli anni passati). Una parola andata in onda resta bruciata anche se poi si annulla | Must |
| RC-19 | Due orologi a scalare come negli scacchi, uno per lato, durata da configurazione. Corre solo l'orologio di chi ha la palla: con la risposta giusta o "Rivela la parola" si ferma e riparte quello dell'altro. La risposta sbagliata non si segna: chi ha la palla continua a provare (deciso il 20/12). Quando compare una definizione l'orologio parte dopo duelli.ritardoTimerMs (1 s, 20/12). La scadenza la decide il server. Pausa dalla plancia e dalla Pausa generale. Dopo un Annulla o una ripresa da crash gli orologi tornano al valore del momento annullato e restano in pausa | Must |
| RC-20 | Lettere della parola scoperte in automatico, in posizione casuale, ogni N secondi (configurazione) mentre corre l'orologio di chi ha la palla. L'ultima lettera si scopre solo con conferma della plancia. Il pubblico riceve solo le lettere scoperte, mai la parola intera. Annulla salta le lettere automatiche e toglie l'ultimo comando del conduttore | Must |

Decisioni del 15/12 (proposte approvate con "tutto ok"):

- Dopo una risposta sbagliata la palla passa all'altro sulla stessa parola, con le lettere già scoperte. Non si passa: chi passa a voce conta come sbagliata.
- Dopo una risposta giusta, o "Rivela la parola" (si può premere sempre), l'altro riceve una parola nuova. La parola chiusa resta a schermo 1,5 s (duelli.cambioParolaMs) con gli orologi fermi.
- Chi arriva a zero perde. Se le parole finiscono, il duello si chiude senza vincitore e decidono i conduttori.
- Il pubblico vede sempre la definizione e le caselle della parola (CSV parola;definizione); spazi e apostrofi visibili da subito.
- Quando compare la definizione l'iniziale è già scoperta; la seconda lettera dopo 3 s (duelli.secondaLetteraSec), poi una ogni 2 s di gioco sulla parola (duelli.lettereOgniSec), mai l'ultima; il conto non si azzera quando passa la palla. Orologi da 60 s (duelli.timerSec).
- Concorrenti in contenuti/concorrenti.csv (nome;foto), foto in dati/foto/; senza foto le iniziali. Comincia sempre chi sta a sinistra.
- Il duello ha una Pausa generale propria, che congela solo i suoi orologi. Nessuna suspense: una sbagliata è un lampo rosso sul lato di chi ha risposto.
- Annulla, in entrambe le partite, toglie l'ultimo comando del conduttore e gli eventi automatici venuti dopo (scadenze, lettere). Blackout e riquadro punteggio non si annullano (20/12).
- La plancia del duello la può usare chiunque, sullo stesso portatile o su un altro dispositivo della rete locale.
- Resta aperto, fuori dai Duelli: la Pausa generale ferma anche i timer liberi?

## 6. Requisiti non funzionali

- **Funziona offline.** La sala potrebbe non avere internet: l'app parte da file locali, senza server né installazioni (ipotesi: basta aprire un file HTML in Chrome o Edge).
- **Leggibile da lontano.** Schermo pubblico in 16:9, testi grandi e ad alto contrasto, pensato per un proiettore anche poco luminoso. In ogni modalità la domanda ha un riquadro proprio che fa contrasto con lo sfondo, così l'occhio cade lì (deciso il 03/12), della stessa misura in tutte le modalità che ce l'hanno (Estas, ¿Cuándo fue?, La Scossa, Triellos; deciso il 29/12).
- **Affidabile in diretta.** Nessun clic deve rompere la partita; ogni azione è annullabile; un ricaricamento non perde lo stato.
- **Semplice per i conduttori.** Un'azione = un pulsante grande, ben etichettato; nessuna finestra di conferma durante il gioco.
- **Contenuti separati dal codice.** Ogni anno si cambiano domande e foto senza programmatore, idealmente da un foglio di calcolo. Tutti i parametri di gioco (tempi di lettura, durate dei timer, numero di indizi, modalità escluse dalla regola giallo/verde/rosso) stanno in un unico file di configurazione, con valori predefiniti modificabili senza toccare il codice.
- **Identità grafica propria.** Grafica ispirata allo stile dei quiz televisivi ma con logo, colori e nome di La Scossa, senza riprodurre marchi o grafiche de L'Eredità.

## 7. Punti critici e rischi

Il punto più critico è la sincronizzazione tra le due schede; subito dopo vengono i punteggi, ancora non definiti.

| # | Punto critico | Perché conta | Proposta |
| --- | --- | --- | --- |
| 1 | Sincronizzazione plancia → pubblico | Se il pubblico resta indietro o si desincronizza, la diretta si blocca | Deciso: server in Docker sullo stesso portatile, raggiunto in localhost, con aggiornamenti in tempo reale e riconnessione automatica. In futuro la plancia potrà passare su un altro dispositivo senza riscrivere nulla. Dal 15/12 la porta 8080 è aperta alla rete locale e lo schermo pubblico gira anche su un altro dispositivo (provato) |
| 2 | Punteggi e montepremi non definiti | Influenzano Triello, Ghigliottina, la scossa e il passaggio tra modalità | Deciso: niente punteggio automatico; i conduttori lo tengono e lo mostrano con il riquadro a comparsa (RC-12) |
| 3 | Timer precisi e coerenti | Centos (100 s e 5 s), Ghigliottina (2 min), Duelli (2 timer): un timer che salta falsa il gioco | I timer di gioco li calcola il server (fa fede la sua ora); plancia e pubblico disegnano il conto alla rovescia e basta -&#32; |
| 4 | Errore del conduttore in diretta | Un clic sbagliato rivela la soluzione o brucia una risposta | Annulla ultima azione, separazione netta tra pulsanti "mostra" e "segna", tasto blackout |
| 5 | Fuga della soluzione sul proiettore | Se la plancia finisce sul proiettore (schermo duplicato invece che esteso) il gioco è rovinato | Avviso in plancia e checklist di setup prima della serata |
| 6 | Preparazione dei contenuti | Oggi i contenuti sono dentro il PowerPoint; ogni modalità ha un formato diverso | Un modello di foglio di calcolo per modalità e un'importazione; recupero dei contenuti degli anni passati |
| 7 | Regole incomplete | Mod. 2, 4, 5, 6, 7, 8 hanno punti aperti | Domande nella sezione 8; per ciascuna una soluzione di default modificabile |
| 8 | Hardware della sala | Risoluzione e luminosità del proiettore, audio, uscita video del portatile | Prova tecnica in sala con la prima versione |

## 8. Domande aperte

Le prime quattro decidono l'architettura; le altre si possono chiudere mentre si sviluppa.

1. La plancia sta sullo stesso portatile del proiettore o su un altro dispositivo (tablet, telefono)? Per il momento stesso dispositivo ma usiamo docker cosi' portatilita' garantita in futuro
2. Quanti concorrenti per serata e quanti per modalità? Ci sono eliminazioni tra una modalità e l'altra come nel programma originale? Questi sono parametri che vanno definiti nel file di conf, comunque le modalita' devono essere agnostiche al numero di concorrenti tranne il duello che appunto prevede 2 concorrenti con foto.
3. Esiste un montepremi o un punteggio che passa da una modalità all'altra? Cos'è esattamente una "scossa" nel regolamento? al momento no, lo terranno i conduttori. Possiamo realizzarlo come elemento popup che viene configurato lato plancia e mostrato su schermo e nascosto al bisogno.&#32;
4. Le modalità si giocano sempre nello stesso ordine o la scaletta cambia ogni anno? Dobbbiamo fare in modo che dopo ogni modalita' si possa scegliere la prossima, non vincoliamo l'ordine di gioco
5. Quanti conduttori e chi usa la plancia (uno solo o entrambi)?
6. Avete già logo, colori, font, suoni e sigla di La Scossa da riusare dal PowerPoint? Deciso il 24/11: per ora grafica segnaposto, sostituibile senza toccare il codice.
7. Possiamo avere il PowerPoint degli anni scorsi per recuperare contenuti e grafica?
8. Che computer, sistema operativo e browser usate in sala? C'è internet? macbook m4 probabilmente come computer, c'e' wifi
9. I punti aperti per modalità nella colonna "Da chiarire" della sezione 5.

### 8.1 Requisiti da formalizzare

Requisiti emersi durante lo sviluppo: vanno analizzati e trasformati in requisiti con un ID prima di implementarli.

| Annotato | Requisito | Stato |
| --- | --- | --- |
| 24/11 | **Duello in qualsiasi momento.** Il duello può avvenire in qualsiasi momento della serata, non solo come modalità scelta in scaletta. Si svolge in una schermata pubblico separata e ha una plancia di controllo dedicata. | Formalizzato |
| 24/11 | **Duelli senza ripetizioni.** Bisogna tenere traccia di parole e definizioni già uscite nei duelli, per non riproporle (estende RC-13 ai duelli). | Formalizzato |

Analizzati il 27/11 e formalizzati in RC-15 … RC-20 (sezione 5.1). Il 15/12 l'utente ha scelto plancia e pubblico dedicati: il duello gira accanto alla serata, anche a metà di una modalità, e sul proiettore si cambia scheda. Le regole di gioco sono decise nella sezione 5.1.

## 9. Fasi di rilascio proposte

Si parte dalla base comune e da una modalità sola, per verificare in sala che plancia e proiettore funzionano prima di costruire il resto.

1. **Fase 0, approvazione.** Questo documento chiuso, risposte alle domande 1-4 della sezione 8.
2. **Fase 1, base + Modalità 1.** Due schede sincronizzate, concorrenti, timer, annulla, blackout, Estas o non Estas completa. Prova tecnica con il proiettore.
3. **Fase 2, modalità a scelta.** Date, La Scossa e Triello (strutture simili: domanda + alternative).
4. **Fase 3, modalità a tempo.** ESA, Centos, Ghigliottina, Duelli (timer e animazioni più delicati).
5. **Fase 4, rifinitura.** Grafica definitiva, suoni, punteggi, importazione contenuti da foglio di calcolo, prova generale.
