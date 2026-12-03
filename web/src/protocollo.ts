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
  | "TIMER_SCADUTO" // solo dal server: la plancia non lo invia mai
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
  frase: string; // vuota finché la frase non è indovinata, rivelata o scaduta
  timer: TimerVista;
  letturaIndizioMs: number;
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

export interface VistaPubblico {
  blackout: boolean;
  riquadro: Riquadro;
  modalita: Modalita | null;
  estas: EstasPubblico | null;
  esa: EsaPubblico | null;
  date: DatePubblico | null;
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
  };
  modalita: (Modalita & { disponibile: boolean; giocata: boolean })[];
  modalitaAttiva: Modalita | null;
  statoModalita: string;
  estas: EstasPlancia | null;
  esa: EsaPlancia | null;
  date: DatePlancia | null;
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
  };
}

// ------------------------------------------------------------------ messaggi

export type Ruolo = "plancia" | "pubblico";
export type VistaDi<R extends Ruolo> = R extends "plancia" ? VistaPlancia : VistaPubblico;

export type DalClient =
  | { tipo: "hello"; ruolo: Ruolo; pin?: string }
  | { tipo: "event"; id: string; evento: NomeEvento; arg: number; testo: string }
  | { tipo: "ping" };

export type DalServer<V> =
  | { tipo: "snapshot" | "update"; seq: number; oraServer: number; vista: V }
  | { tipo: "ack"; id: string }
  | { tipo: "reject"; id: string | null; motivo: string }
  | { tipo: "pong"; oraServer: number };

// Vero se il server accetterebbe adesso quell'evento con quell'argomento.
export function ammesso(v: VistaPlancia, evento: NomeEvento, arg = -1): boolean {
  if (evento === "NUOVA_PARTITA") return v.server.nuovaPartitaAmmessa;
  return v.ammessi.some((a) => a.evento === evento && a.arg === arg);
}
