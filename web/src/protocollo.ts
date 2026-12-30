// Tipi dei messaggi tra server e browser.
//
// Specchio a mano di server/src/json_viste.cpp e server/src/regia.cpp: se cambi uno dei due
// lati, cambia anche l'altro. L'architettura prevede di generarli entrambi da uno schema JSON
// unico (schema/), non ancora realizzato.

export type NomeEvento =
  | "AVVIA_SERATA"
  | "SCEGLI_MODALITA"
  | "FINE_MODALITA"
  | "CHIUDI_SERATA"
  | "PAUSA_GENERALE"
  | "RIPRENDI_GENERALE"
  | "BLACKOUT_ON"
  | "BLACKOUT_OFF"
  | "MOSTRA_RIQUADRO"
  | "NASCONDI_RIQUADRO"
  | "AGGIORNA_RIQUADRO"
  | "IMPOSTA_MONTEPREMI"
  | "RICARICA_CONTENUTI"
  | "SCEGLI_CATEGORIA"
  | "MOSTRA_DOMANDA"
  | "PROSSIMA_DOMANDA"
  | "SELEZIONA"
  | "CONFERMA"
  | "CONFERMA_GIUSTA"
  | "CONFERMA_SBAGLIATA"
  | "RIVELA"
  | "PASSA_TURNO"
  | "AVVIA_TIMER" // fa partire da capo il timer comandato dalla plancia (Centos: i 5 s)
  | "TIMER_SCADUTO" // solo dal server: la plancia non lo invia mai
  | "PAUSA_TIMER" // Centos (20/12): congela i timer della modalità lasciando cambiare domanda
  | "RIPRENDI_TIMER"
  | "MOSTRA_ELENCO" // Triello (20/12): il pubblico torna all'elenco delle materie
  | "ANNULLA"
  // gestito dal server, fuori dalle macchine a stati
  | "NUOVA_PARTITA";

export type StatoOpzione = "neutra" | "selezionata" | "giusta" | "sbagliata" | "soluzione";

export interface Modalita {
  id: number;
  nome: string;
}

export interface Riquadro {
  visibile: boolean;
  testo: string;
}

// Timer di gioco (vedi TimerVista in viste.hpp). I browser disegnano il conto alla rovescia con
// l'ora del server: se corre, mancano scadenzaMs - ora; altrimenti residuoMs. Il conto alla
// rovescia visibile è al massimo durataMs; la parte iniziale (totaleMs - durataMs) è il ritardo.
export interface TimerVista {
  stato: "spento" | "corre" | "pausa" | "fermo" | "scaduto";
  durataMs: number;
  totaleMs: number;
  scadenzaMs: number;
  residuoMs: number;
}

// ------------------------------------------------------------------ pubblico

export type StatoEstas = "SceltaCategoria" | "AttesaOggetto" | "OggettoInGioco" | "CategoriaFinita";

export interface EstasPubblico {
  stato: StatoEstas;
  categoria: string;
  oggetto: string;
  opzioni: { etichetta: string; stato: StatoOpzione }[];
  attesaEsitoMs: number; // config: per quanto un'opzione appena giudicata resta gialla
}

export type StatoEsa = "AttesaFrase" | "InGioco" | "Indovinata" | "Rivelata" | "Scaduta" | "Finita";

export interface EsaPubblico {
  stato: StatoEsa;
  indizi: string[]; // tutti e tre: li svela il browser, uno ogni letturaIndizioMs
  frase: string; // vuota finché la frase non è indovinata o rivelata
  definizione: string; // della frase in arrivo o in gioco (30/12): nel riquadro della soluzione finché non arriva la frase
  timer: TimerVista;
  letturaIndizioMs: number;
  rispostaMs: number; // durata del timer di risposta: prima della frase la barra è piena e ferma (29/12)
}

export type StatoDate = "SceltaRound" | "AttesaDomanda" | "DomandaInGioco" | "RoundFinito";

export interface DatePubblico {
  stato: StatoDate;
  anni: { etichetta: string; stato: StatoOpzione }[]; // vuoto se nessun round è aperto
  domanda: string; // vuota finché la domanda non è in gioco
  aperturaRoundMs: number; // ora del server: da qui gli anni compaiono uno ogni comparsaAnnoMs
  comparsaAnnoMs: number;
  attesaEsitoMs: number;
}

export type StatoLaScossa = "SceltaRound" | "AttesaRound" | "RoundInGioco" | "Finita";
export type StatoRoundScossa = "" | "Aperto" | "Selezionata" | "Superato" | "Scossa" | "Rivelato";

// Nessun campo dice quale alternativa è la scossa: la si vede solo quando qualcuno la prende
// ("sbagliata") o a round finito senza che nessuno la prendesse ("soluzione").
export interface LaScossaPubblico {
  stato: StatoLaScossa;
  statoRound: StatoRoundScossa; // vuoto finché le alternative non sono in onda
  domanda: string; // vuota se nessun round è aperto
  alternative: { etichetta: string; stato: StatoOpzione }[]; // vuoto in AttesaRound
  aperturaMs: number; // ora del server: da qui le alternative compaiono una ogni comparsaAlternativaMs
  comparsaAlternativaMs: number;
  attesaEsitoMs: number;
}

export type StatoTriello = "SceltaMateria" | "AttesaDomanda" | "DomandaInGioco" | "MateriaChiusa" | "Finita";
export type StatoDomandaCiclo = "" | "Mostrata" | "Selezionata" | "Giusta" | "Sbagliata" | "Rivelata";

// Valore di una domanda del Triello: punti oppure la scossa. L'app lo mostra, i punti li tengono i conduttori.
export interface ValoreTriello {
  scossa: boolean;
  punti: number; // valido se !scossa
}

// La domanda (e con lei il valore) arriva solo quando va in onda: in attesa la materia è a scatola
// chiusa. Nessun campo dice quale alternativa è giusta.
export interface TrielloPubblico {
  stato: StatoTriello;
  statoDomanda: StatoDomandaCiclo; // vuoto se nessuna domanda è in onda
  materie: { nome: string; chiusa: boolean }[];
  materia: string; // vuota se nessuna materia è scelta
  valore: ValoreTriello | null; // della domanda in arrivo o in onda: va in onda con la materia (29/12)
  domanda: {
    testo: string;
    alternative: { etichetta: string; stato: StatoOpzione }[];
  } | null;
  aperturaMs: number; // ora del server: da qui le alternative compaiono una ogni comparsaAlternativaMs
  comparsaAlternativaMs: number;
  attesaEsitoMs: number;
}

export type StatoCentos = "Pronta" | "InCorso" | "TempoScaduto" | "Finita";

// Centos: solo la domanda in onda e i due timer. Né la risposta né la domanda successiva.
export interface CentosPubblico {
  stato: StatoCentos;
  domanda: string | null; // solo in InCorso
  manche: number;
  timerManche: TimerVista; // 100 s, non si ferma mai (solo la pausa generale)
  timerTentativo: TimerVista; // 5 s avviati dalla plancia; "spento" = pieni e fermi
  tentativoMs: number; // durata dei 5 s, per disegnarli pieni quando sono spenti
  avvii: number; // avvii dei 5 s sulla domanda in onda
  avviiPerDomanda: number;
}

export type StatoGhigliottina =
  | "SceltaRound"
  | "AttesaRound"
  | "CoppiaInGioco"
  | "ParoleComplete"
  | "Riflessione"
  | "TempoScaduto"
  | "Rivelata"
  | "Finita";

// Ghigliottina: la coppia in onda e la colonna delle parole (una per coppia conclusa: "giusta" se il
// concorrente l'ha scelta, "soluzione" se si è rivelata). Nessun campo dice quale parola della coppia è
// giusta prima della conferma; la parola finale arriva solo con "Rivela la parola finale".
export interface GhigliottinaPubblico {
  stato: StatoGhigliottina;
  statoCoppia: StatoDomandaCiclo; // vuoto fuori da CoppiaInGioco
  numeroCoppie: number; // caselle della colonna; 0 se nessun round è aperto
  numeroCoppia: number; // posizione della coppia in onda, da 1; 0 se nessuna
  coppia: { etichetta: string; stato: StatoOpzione }[]; // le due parole, vuoto fuori da CoppiaInGioco
  parole: { etichetta: string; stato: StatoOpzione }[];
  parolaFinale: string | null; // solo in Rivelata
  timer: TimerVista;
  timerMs: number; // durata del timer, per disegnarlo pieno quando è spento
  attesaEsitoMs: number;
  aperturaCoppiaMs: number; // ora del server: da qui entrano le due parole, una dopo l'altra (30/12)
  comparsaParolaMs: number;
  // Montepremi in euro, solo grafica (30/12): già dimezzato per le parole sbagliate del round; null se non c'è.
  // montepremiPrima non conta la coppia in onda: resta a schermo finché la parola non taglia il riquadro.
  montepremi: number | null;
  montepremiPrima: number;
}

export interface VistaPubblico {
  blackout: boolean;
  riquadro: Riquadro;
  modalita: Modalita | null;
  estas: EstasPubblico | null;
  esa: EsaPubblico | null;
  date: DatePubblico | null;
  lascossa: LaScossaPubblico | null;
  triello: TrielloPubblico | null;
  centos: CentosPubblico | null;
  ghigliottina: GhigliottinaPubblico | null;
}

// ------------------------------------------------------------------ plancia

export interface EventoAmmesso {
  evento: NomeEvento;
  arg: number;
}

export interface EstasPlancia {
  stato: StatoEstas;
  categorie: { nome: string; totale: number; giocati: number }[];
  categoriaCorrente: number;
  oggetto: string | null;
  oggettoAppartiene: boolean | null;
  anteprima: string | null;
  anteprimaAppartiene: boolean | null;
  statoDomanda: "" | "Mostrata" | "Selezionata" | "Giusta" | "Sbagliata" | "Rivelata";
  domandaConclusa: boolean;
  opzioni: { etichetta: string; stato: StatoOpzione; corretta: boolean }[];
  attesaEsitoMs: number; // config: per quanto la plancia blocca "prossimo" dopo un giudizio
}

export interface FrasePlancia {
  indizi: string[];
  soluzione: string;
  definizione: string; // facoltativa, vuota se manca (30/12)
}

export interface EsaPlancia {
  stato: StatoEsa;
  giocate: number;
  totale: number;
  frase: FrasePlancia | null;
  anteprima: FrasePlancia | null; // in AttesaFrase: la prossima, solo per i conduttori
  timer: TimerVista;
  letturaIndizioMs: number;
}

export interface DomandaDatePlancia {
  testo: string;
  annoCorretto: string;
}

export interface DatePlancia {
  stato: StatoDate;
  round: { nome: string; totale: number; giocate: number }[]; // nome = i 4 anni
  roundCorrente: number;
  anni: { etichetta: string; stato: StatoOpzione; corretta: boolean }[];
  domanda: DomandaDatePlancia | null; // in gioco
  anteprima: DomandaDatePlancia | null; // in AttesaDomanda: la prossima, solo per i conduttori
  statoDomanda: "" | "Mostrata" | "Selezionata" | "Giusta" | "Sbagliata" | "Rivelata";
  domandaConclusa: boolean;
  attesaEsitoMs: number;
}

export interface LaScossaPlancia {
  stato: StatoLaScossa;
  round: { domanda: string; giocato: boolean }[];
  roundCorrente: number;
  domanda: string; // del round aperto (in attesa o in gioco)
  alternative: { etichetta: string; stato: StatoOpzione; corretta: boolean }[]; // corretta = false solo per la scossa
  scossa: number; // indice della scossa nel round aperto, -1 se nessuno
  statoRound: StatoRoundScossa;
  roundConcluso: boolean;
  prese: number; // alternative giuste trovate, su 8
  attesaEsitoMs: number;
}

export interface DomandaTrielloPlancia {
  testo: string;
  alternative: { etichetta: string; stato: StatoOpzione; corretta: boolean }[];
  valore: ValoreTriello;
  numero: number; // posizione nella materia, da 1
}

export interface TrielloPlancia {
  stato: StatoTriello;
  materie: { nome: string; totale: number; giocate: number; chiusa: boolean; vinta: boolean }[];
  materiaCorrente: number;
  domanda: DomandaTrielloPlancia | null; // in onda (in gioco o a materia appena chiusa)
  anteprima: DomandaTrielloPlancia | null; // in AttesaDomanda: la prossima, solo per i conduttori
  statoDomanda: StatoDomandaCiclo;
  domandaConclusa: boolean;
  attesaEsitoMs: number;
}

export interface DomandaCentosPlancia {
  testo: string;
  risposta: string; // vuota se il CSV non la riporta
  numero: number; // posizione nel file, da 1
}

export interface CentosPlancia {
  stato: StatoCentos;
  giocate: number;
  totale: number;
  manche: number;
  domanda: DomandaCentosPlancia | null; // in onda
  anteprima: DomandaCentosPlancia | null; // la prossima, solo per i conduttori
  timerManche: TimerVista;
  timerTentativo: TimerVista;
  tentativoMs: number;
  avvii: number;
  avviiPerDomanda: number;
}

export interface CoppiaGhigliottinaPlancia {
  parole: { etichetta: string; stato: StatoOpzione; corretta: boolean }[];
  stato: StatoDomandaCiclo; // vuoto se non è ancora andata in onda
}

export interface GhigliottinaPlancia {
  stato: StatoGhigliottina;
  round: { nome: string; totale: number; giocati: number }[]; // totale = coppie, giocati = coppie andate in onda
  roundCorrente: number;
  parolaFinale: string; // del round aperto, anche in attesa
  coppie: CoppiaGhigliottinaPlancia[]; // tutte le coppie del round aperto
  coppiaCorrente: number; // indice della coppia in gioco, -1 se nessuna
  coppiaConclusa: boolean;
  paroleTrovate: number;
  timer: TimerVista;
  timerMs: number;
  attesaEsitoMs: number;
  montepremi: number; // impostato dalla plancia (0 = nessuno), solo grafica (30/12)
  montepremiAttuale: number; // dimezzato per le parole sbagliate del round aperto
}

export interface EventoRegistrato {
  seq: number;
  evento: NomeEvento;
  arg: number;
  testo: string;
  t: number;
}

export interface EventoRifiutato {
  evento: NomeEvento;
  arg: number;
  testo: string;
  t: number;
  motivo: string;
}

export interface Transizione {
  macchina: string;
  da: string;
  evento: NomeEvento;
  a: string;
}

export interface VistaPlancia {
  statoSerata: "Lobby" | "SceltaModalita" | "InGioco" | "Chiusa";
  pausa: boolean;
  blackout: boolean;
  riquadro: Riquadro;
  numeroConcorrenti: number;
  contenuti: {
    estasCategorie: number;
    estasOggetti: number;
    esaFrasi: number;
    dateRound: number;
    dateDomande: number;
    lascossaRound: number;
    trielloMaterie: number;
    trielloDomande: number;
    centosDomande: number;
    ghigliottinaRound: number;
    duelliParole: number;
    concorrenti: number;
  };
  modalita: (Modalita & { disponibile: boolean; giocata: boolean })[];
  modalitaAttiva: Modalita | null;
  statoModalita: string;
  estas: EstasPlancia | null;
  esa: EsaPlancia | null;
  date: DatePlancia | null;
  lascossa: LaScossaPlancia | null;
  triello: TrielloPlancia | null;
  centos: CentosPlancia | null;
  ghigliottina: GhigliottinaPlancia | null;
  ammessi: EventoAmmesso[];
  debug: {
    lunghezzaRegistro: number;
    ultimiEventi: EventoRegistrato[];
    ultimiRifiutati: EventoRifiutato[];
    ultimeTransizioni: Transizione[];
  };
  server: {
    registro: string;
    avvisi: string[];
    nuovaPartitaAmmessa: boolean;
    pinAttivo: boolean;
    statoDuello: StatoDuello; // la partita dei duelli, a parte (15/12)
    regole: string[]; // contenuti/regole.md, nell'ordine degli id delle modalità ("" = non scritte); solo plancia
  };
}

// ------------------------------------------------------------------ duelli (partita a parte, 15/12)

// Orologio a scalare (vedi OrologioVista in viste.hpp): se corre resta
// min(residuoMs, residuoMs - (ora - partenzaMs)); prima di partenzaMs (cambio parola) è fermo.
export interface OrologioVista {
  corre: boolean;
  residuoMs: number;
  partenzaMs: number;
  durataMs: number;
}

export interface DuellanteVista {
  nome: string;
  foto: string; // nome del file in dati/foto/, vuoto se manca
  orologio: OrologioVista;
}

export interface EsitoDuello {
  tipo: "giusta" | "sbagliata" | "rivelata";
  lato: number; // chi aveva la palla: 0 sinistra, 1 destra
  t: number; // ora del server
  parola: string; // la parola chiusa (giusta o rivelata); vuota per una sbagliata
}

export type StatoDuello = "SceltaDuellanti" | "Pronti" | "ParolaInGioco" | "Finito" | "ParoleFinite";

export interface DuelloPubblico {
  stato: StatoDuello;
  pausa: boolean;
  sinistra: DuellanteVista | null;
  destra: DuellanteVista | null;
  palla: number;
  definizione: string;
  caselle: { testo: string; lettera: boolean }[]; // testo vuoto = lettera ancora coperta
  ultimoEsito: EsitoDuello | null;
  vincitore: number;
  cambioParolaMs: number;
}

export interface VistaPlanciaDuello {
  stato: StatoDuello;
  pausa: boolean;
  concorrenti: { nome: string; foto: string }[];
  sinistra: DuellanteVista | null;
  destra: DuellanteVista | null;
  indiceSinistra: number;
  indiceDestra: number;
  palla: number;
  parola: string;
  definizione: string;
  caselle: { testo: string; lettera: boolean; scoperta: boolean; prossima: boolean }[];
  lettere: number;
  scoperte: number;
  lettera: OrologioVista; // conto alla prossima lettera
  ultimoEsito: EsitoDuello | null;
  vincitore: number;
  paroleTotali: number;
  paroleGiocate: number;
  orologioMs: number;
  secondaLetteraMs: number; // l'iniziale si vede subito, la seconda lettera dopo questo tempo
  letteraMs: number; // poi una ogni letteraMs
  cambioParolaMs: number;
  ammessi: EventoAmmesso[];
  debug: {
    lunghezzaRegistro: number;
    ultimiEventi: EventoRegistrato[];
    ultimiRifiutati: EventoRifiutato[];
    ultimeTransizioni: Transizione[];
  };
  server: {
    registro: string;
    avvisi: string[];
    pinAttivo: boolean;
    paroleDisponibili: number; // né nello storico né già giocate
    paroleUsate: number; // righe di duelli/usate.csv
    serataTimerCorre: boolean; // il "Via" aspetta la pausa della serata
    regole: string[]; // come nella plancia della serata: i Duelli sono l'ultima
  };
}

// ------------------------------------------------------------------ soundboard (15/12)
// I suoni stanno fuori dalle partite: il server li inoltra soltanto agli schermi del pubblico.

export type UscitaAudio = "serata" | "duello";

export interface SuonoCatalogo {
  nome: string;
  file: string; // in dati/suoni/, servito su /suoni/<file>
  sottofondo: boolean; // in loop finché non lo si ferma
  gruppo: string;
  volume: number; // 0..100, rispetto al volume generale
  tasto: string; // scorciatoia, una lettera o cifra minuscola; "" = nessuna
}

// Vista della plancia dei suoni (/plancia-suoni).
export interface VistaSuoni {
  catalogo: SuonoCatalogo[];
  uscita: UscitaAudio; // dove suona il prossimo suono
  volume: number; // volume generale, 0..100
  sfumaturaMs: number;
  uscite: { id: UscitaAudio; collegati: number; sbloccati: number }[]; // schermi del pubblico per uscita
  inCorso: { nome: string; uscita: UscitaAudio; dalMs: number }[]; // sottofondi che stanno suonando
  server: { avvisi: string[]; pinAttivo: boolean };
}

export type AzioneSuono = "suona" | "ferma" | "fermaTutto" | "volume" | "uscita";

// Dal server ai pubblici: "stato" dopo ogni hello (catalogo da precaricare, sottofondi della propria uscita).
export type MessaggioAudio =
  | {
      tipo: "audio";
      azione: "stato";
      oraServer: number;
      catalogo: Omit<SuonoCatalogo, "gruppo" | "tasto">[];
      volume: number;
      sfumaturaMs: number;
      sottofondi: string[];
    }
  | { tipo: "audio"; azione: "suona" | "ferma"; oraServer: number; nome: string }
  | { tipo: "audio"; azione: "fermaTutto"; oraServer: number }
  | { tipo: "audio"; azione: "volume"; oraServer: number; valore: number };

// ------------------------------------------------------------------ messaggi

export type Ruolo = "plancia" | "pubblico" | "plancia-duello" | "pubblico-duello" | "plancia-suoni";
export type VistaDi<R extends Ruolo> = R extends "plancia"
  ? VistaPlancia
  : R extends "pubblico"
    ? VistaPubblico
    : R extends "plancia-duello"
      ? VistaPlanciaDuello
      : R extends "plancia-suoni"
        ? VistaSuoni
        : DuelloPubblico;

export type DalClient =
  | { tipo: "hello"; ruolo: Ruolo; pin?: string }
  | { tipo: "event"; id: string; evento: NomeEvento; arg: number; testo: string }
  | { tipo: "suono"; id: string; azione: AzioneSuono; nome?: string; valore?: number; uscita?: UscitaAudio }
  | { tipo: "statoAudio"; sbloccato: boolean } // solo i pubblici: mai eventi di gioco
  | { tipo: "ping" };

export type DalServer<V> =
  | { tipo: "snapshot" | "update"; seq: number; oraServer: number; vista: V }
  | { tipo: "ack"; id: string }
  | { tipo: "reject"; id: string | null; motivo: string }
  | { tipo: "pong"; oraServer: number }
  | MessaggioAudio;

// Vero se il server accetterebbe adesso quell'evento con quell'argomento (plancia della serata o del duello).
export function ammesso(v: VistaPlancia | VistaPlanciaDuello, evento: NomeEvento, arg = -1): boolean {
  if (evento === "NUOVA_PARTITA") return "nuovaPartitaAmmessa" in v.server && v.server.nuovaPartitaAmmessa;
  return v.ammessi.some((a) => a.evento === evento && a.arg === arg);
}

// Come si scrive il valore di una domanda del Triello, uguale in plancia e sul pubblico: in euro (29/12).
// Euro con il punto delle migliaia anche a quattro cifre ("2.500 €", che toLocaleString scriverebbe "2500"):
// montepremi della Ghigliottina.
export function testoEuro(euro: number): string {
  return `${String(Math.trunc(euro)).replace(/\B(?=(\d{3})+(?!\d))/g, ".")} €`;
}

export function testoValore(v: ValoreTriello): string {
  return v.scossa ? "⚡ Scossa" : `${v.punti.toLocaleString("it-IT")} €`;
}
