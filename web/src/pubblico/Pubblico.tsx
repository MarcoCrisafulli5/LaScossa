// Schermo pubblico sul proiettore: disegna la vista che riceve, senza logica propria.
// Non riceve mai soluzioni: il server gliele nasconde (VistaPubblico non ha campi per la soluzione).

import { useEffect, type CSSProperties } from "react";
import { useAttesaEsito } from "../attesaEsito";
import { useAnimazioneCoppia, type AnimazioneCoppia } from "../animazioneGhigliottina";
import { useAdattaTesto } from "../adattaTesto";
import { suAudio, useAudioPubblico } from "../audio";
import { BarraTimer, timerPieno } from "../BarraTimer";
import { useConnessione } from "../connessione";
import { mancaAlConto, oraServer, trascorso, useOraServer } from "../orologio";
import {
  testoEuro,
  testoValore,
  type CentosPubblico,
  type DatePubblico,
  type EsaPubblico,
  type EstasPubblico,
  type GhigliottinaPubblico,
  type LaScossaPubblico,
  type StatoOpzione,
  type TrielloPubblico,
} from "../protocollo";

export function Pubblico() {
  const { vista, inviaStatoAudio } = useConnessione("pubblico", { suAudio });
  useAudioPubblico(inviaStatoAudio);  // suoni della soundboard, se l'uscita scelta è la serata

  useEffect(() => {
    document.title = "La Scossa";
  }, []);

  // Prima della connessione, o se cade, si resta sull'ultima immagine o sul logo: niente errori in sala.
  if (!vista || vista.blackout) {
    return (
      <div className="pubblico">
        <div className={`palco${vista?.blackout ? " nero" : ""}`}>
          <div className="logo">LA SCOSSA</div>
        </div>
      </div>
    );
  }

  return (
    <div className="pubblico">
      <div className="palco">
        {vista.estas ? (
          <Estas e={vista.estas} />
        ) : vista.esa ? (
          <Esa e={vista.esa} />
        ) : vista.date ? (
          <ModalitaDate d={vista.date} />
        ) : vista.lascossa ? (
          <ModalitaLaScossa s={vista.lascossa} />
        ) : vista.triello ? (
          <ModalitaTriello t={vista.triello} />
        ) : vista.centos ? (
          <ModalitaCentos c={vista.centos} />
        ) : vista.ghigliottina ? (
          <ModalitaGhigliottina g={vista.ghigliottina} />
        ) : (
          <div className="logo">LA SCOSSA</div>
        )}
        {vista.riquadro.visibile && vista.riquadro.testo && (
          <div className="riquadro-pubblico">{vista.riquadro.testo}</div>
        )}
      </div>
    </div>
  );
}

// Riquadro della domanda di misura standard (29/12), uguale in Estas, ¿Cuándo fue?, La Scossa e Triellos: la
// misura non cambia mai, è il testo a rimpicciolire se non ci sta. Senza testo resta vuoto al suo posto.
function RiquadroDomanda({ testo, massimoCqw = 3.6, classe = "" }: { testo: string; massimoCqw?: number; classe?: string }) {
  const ref = useAdattaTesto<HTMLDivElement>(testo, massimoCqw, 1.8);
  return (
    <div ref={ref} className={`riquadro-domanda misura-standard ${classe}`}>
      <span className="testo-adattato">{testo}</span>
    </div>
  );
}

function Estas({ e }: { e: EstasPubblico }) {
  // Suspense: l'opzione appena confermata resta gialla per attesaEsitoMs, poi verde o rossa.
  const inAttesa = useAttesaEsito(
    `${e.categoria}|${e.oggetto}`,
    e.opzioni.map((o) => o.stato),
    e.attesaEsitoMs,
  );
  // All'apertura di una categoria solo il suo nome, grande: i conduttori possono spiegare regole e
  // dubbi senza la domanda a schermo. Tra un oggetto e l'altro niente attesa (15/12).
  if (e.stato === "AttesaOggetto") return <div className="categoria-sola">{e.categoria}</div>;
  if (e.stato !== "OggettoInGioco") return <div className="categoria-sola">Estas o non Estas</div>;
  return (
    <div className="estas-pubblico">
      <div className="categoria-pubblico" style={lunghezza(e.categoria || "Estas o non Estas")}>
        {e.categoria || "Estas o non Estas"}
      </div>
      <RiquadroDomanda testo={e.oggetto} massimoCqw={6.5} classe="oggetto-pubblico" />
      {e.opzioni.length > 0 && (
        <div className="opzioni-pubblico">
          {e.opzioni.map((o, i) => (
            <div key={o.etichetta} className={`opzione ${i === inAttesa ? "selezionata" : o.stato}`}>
              {o.etichetta}
            </div>
          ))}
        </div>
      )}
    </div>
  );
}

const INDIZI_ESA = 3; // sempre tre indizi: i riquadri restano al loro posto anche vuoti

function Esa({ e }: { e: EsaPubblico }) {
  const ora = useOraServer(e.timer.stato === "corre");
  // Nel riquadro della soluzione la definizione, già prima degli indizi; la frase la sostituisce (30/12).
  const testoSoluzione = e.frase || e.definizione;
  const soluzione = useAdattaTesto<HTMLDivElement>(testoSoluzione, e.frase ? 5.2 : 4.2, 2.4);
  if (e.stato === "Finita") return <div className="categoria-sola">ESA</div>;
  // Gli indizi compaiono uno ogni letturaIndizioMs seguendo il timer (si fermano con la pausa); a frase
  // conclusa si vedono tutti. Prima di ogni frase (29/12) la stessa schermata con i riquadri vuoti e la barra
  // piena e ferma.
  const visibili =
    e.stato === "AttesaFrase"
      ? 0
      : e.stato === "InGioco"
        ? Math.min(e.indizi.length, Math.floor(trascorso(e.timer, ora) / e.letturaIndizioMs) + 1)
        : e.indizi.length;
  // La soluzione nel suo riquadro: verde se indovinata, rossa se mostrata con "Rivela" (29/12).
  const esitoFrase = e.stato === "Indovinata" ? " indovinata" : e.stato === "Rivelata" ? " rivelata" : "";
  const timer = e.stato === "AttesaFrase" ? timerPieno(e.rispostaMs) : e.timer;
  return (
    <div className="esa-pubblico">
      <div className="categoria-pubblico" style={lunghezza(e.stato === "Scaduta" ? "Tempo scaduto" : "ESA")}>
        {e.stato === "Scaduta" ? "Tempo scaduto" : "ESA"}
      </div>
      <div className="indizi-pubblico">
        {Array.from({ length: INDIZI_ESA }, (_, i) => (
          <div key={i} className={`indizio${i < visibili ? " visibile" : ""}`}>
            {i < visibili ? (e.indizi[i] ?? "") : ""}
          </div>
        ))}
      </div>
      <div
        ref={soluzione}
        className={`soluzione-esa${e.frase ? " piena" : e.definizione ? " definizione" : ""}${esitoFrase}`}
      >
        <span className="testo-adattato">{testoSoluzione}</span>
      </div>
      <BarraTimer t={timer} ora={ora} classe="barra-pubblico" />
    </div>
  );
}

function ModalitaDate({ d }: { d: DatePubblico }) {
  // Suspense come in Estas: l'anno appena confermato resta giallo per attesaEsitoMs.
  const inAttesa = useAttesaEsito(
    `${d.aperturaRoundMs}|${d.domanda}`,
    d.anni.map((a) => a.stato),
    d.attesaEsitoMs,
  );
  // All'apertura del round gli anni compaiono uno ogni comparsaAnnoMs, contati dall'ora del server
  // dell'evento: una pagina ricaricata riprende dallo stesso punto. Con la domanda in gioco si vedono tutti.
  // Anche il primo aspetta un intervallo (29/12): al cambio delle date il riquadro resta vuoto un attimo.
  const fineComparsa = d.aperturaRoundMs + d.anni.length * d.comparsaAnnoMs;
  const inComparsa = d.stato === "AttesaDomanda" && d.comparsaAnnoMs > 0 && oraServer() < fineComparsa;
  const ora = useOraServer(inComparsa);
  const visibili = inComparsa
    ? Math.min(d.anni.length, Math.floor((ora - d.aperturaRoundMs) / d.comparsaAnnoMs))
    : d.anni.length;

  if (d.anni.length === 0) return <div className="categoria-sola">¿Cuándo fue?</div>;
  // Impaginazione propria: domanda nel riquadro in alto, i 4 anni sotto su due righe e due colonne. Il
  // riquadro resta anche senza domanda (29/12): si svuota quando cambia e resta vuoto mentre compaiono gli anni.
  return (
    <div className="date-pubblico">
      <div className="categoria-pubblico">¿Cuándo fue?</div>
      <RiquadroDomanda testo={d.domanda} classe="domanda-pubblico" />
      <div className="anni-pubblico">
        {d.anni.map((a, i) => (
          <div
            key={a.etichetta}
            className={`opzione ${i === inAttesa ? "selezionata" : a.stato}${i < visibili ? "" : " nascosto"}`}
          >
            {a.etichetta}
          </div>
        ))}
      </div>
    </div>
  );
}

const titoloRound: Record<string, string> = {
  Scossa: "⚡ Scossa! ⚡",
  Superato: "Round superato!",
  Rivelato: "Ecco la scossa",
};

const ALTERNATIVE_SCOSSA = 9; // i 9 riquadri restano al loro posto anche vuoti, tra un round e l'altro

function ModalitaLaScossa({ s }: { s: LaScossaPubblico }) {
  // Suspense come in Estas e Date: l'alternativa appena confermata resta gialla per attesaEsitoMs.
  const inAttesa = useAttesaEsito(
    `${s.aperturaMs}|${s.domanda}`,
    s.alternative.map((a) => a.stato),
    s.attesaEsitoMs,
  );
  // Con "Mostra alternative" i riquadri compaiono, con il loro testo, uno ogni comparsaAlternativaMs, contato dall'ora del
  // server dell'evento: una pagina ricaricata riprende dallo stesso punto.
  const fineComparsa = s.aperturaMs + Math.max(0, s.alternative.length - 1) * s.comparsaAlternativaMs;
  const inComparsa = s.statoRound === "Aperto" && s.comparsaAlternativaMs > 0 && oraServer() < fineComparsa;
  const ora = useOraServer(inComparsa);
  const visibili = inComparsa
    ? Math.min(s.alternative.length, Math.floor((ora - s.aperturaMs) / s.comparsaAlternativaMs) + 1)
    : s.alternative.length;
  // Le 9 alternative hanno tutte lo stesso carattere: il più grande con cui la più lunga ci sta (29/12).
  const griglia = useAdattaTesto<HTMLDivElement>(s.alternative.map((a) => a.etichetta).join("|"), 4, 1.6);

  if (s.stato === "Finita") return <div className="categoria-sola">La Scossa</div>;
  // Durante la suspense nulla deve anticipare l'esito: con l'ultima giusta (8 su 8) la scossa comparirebbe
  // subito come "soluzione", e il titolo direbbe com'è andata.
  const stato = (st: StatoOpzione, i: number): StatoOpzione =>
    i === inAttesa ? "selezionata" : inAttesa !== null && st === "soluzione" ? "neutra" : st;
  const titolo = inAttesa === null ? titoloRound[s.statoRound] : undefined;
  // Prima delle alternative, e tra un round e l'altro, resta solo il riquadro della domanda (29/12): i 9
  // riquadri occupano il loro posto ma non si vedono.
  return (
    <div className="scossa-pubblico">
      <div
        className={`categoria-pubblico${s.statoRound === "Scossa" && titolo ? " titolo-scossa" : ""}`}
        style={lunghezza(titolo ?? "La Scossa")}
      >
        {titolo ?? "La Scossa"}
      </div>
      <RiquadroDomanda testo={s.domanda} classe="domanda-pubblico" />
      <div ref={griglia} className="alternative-pubblico">
        {Array.from({ length: Math.max(ALTERNATIVE_SCOSSA, s.alternative.length) }, (_, i) => {
          const a = s.alternative[i];
          return (
            <div key={i} className={`opzione ${a ? stato(a.stato, i) : "neutra"}${a && i < visibili ? "" : " nascosto"}`}>
              <span className="testo-adattato">{a?.etichetta ?? ""}</span>
            </div>
          );
        })}
      </div>
    </div>
  );
}

const VERTICI_ESAGONO = 6; // le materie ai vertici dell'esagono; con più materie si torna alla griglia

function MaterieTriello({ t }: { t: TrielloPubblico }) {
  const nomi = t.materie.map((m) => m.nome).join("|");
  const esagono = t.materie.length <= VERTICI_ESAGONO;
  const ref = useAdattaTesto<HTMLDivElement>(nomi, 3.2, 1.6);
  // Le materie a esagono con "Triellos" al centro (29/12); quelle giocate in grigio pieno.
  return (
    <div ref={ref} className={esagono ? "esagono-materie" : "materie-pubblico"}>
      {esagono && <div className="titolo-esagono">Triellos</div>}
      {t.materie.map((m, i) => (
        <div key={i} className={`materia-pubblico vertice-${i}${m.chiusa ? " chiusa" : ""}`}>
          <span className="testo-adattato">{m.nome}</span>
        </div>
      ))}
    </div>
  );
}

function ModalitaTriello({ t }: { t: TrielloPubblico }) {
  const d = t.domanda;
  // Suspense come nelle altre modalità a scelta. La chiave non usa lo stato della macchina: con la
  // risposta giusta passa da DomandaInGioco a MateriaChiusa, e l'attesa deve continuare.
  const inAttesa = useAttesaEsito(
    `${t.aperturaMs}|${d?.testo ?? ""}`,
    d?.alternative.map((a) => a.stato) ?? [],
    t.attesaEsitoMs,
  );
  // Con "Mostra domanda" compare la domanda e poi le alternative, la prima un intervallo dopo e poi una ogni
  // comparsaAlternativaMs (29/12), contate dall'ora del server dell'evento: una pagina ricaricata riprende
  // dallo stesso punto.
  const n = d?.alternative.length ?? 0;
  const fineComparsa = t.aperturaMs + n * t.comparsaAlternativaMs;
  const inComparsa = t.statoDomanda === "Mostrata" && t.comparsaAlternativaMs > 0 && oraServer() < fineComparsa;
  const ora = useOraServer(inComparsa);
  const visibili = inComparsa ? Math.min(n, Math.floor((ora - t.aperturaMs) / t.comparsaAlternativaMs)) : n;

  // Prima della scelta (e a modalità finita) le materie, con quelle già giocate spente.
  if (t.stato === "SceltaMateria" || t.stato === "Finita") {
    const esagono = t.materie.length <= VERTICI_ESAGONO;
    return (
      <div className="triello-pubblico">
        {!esagono && <div className="categoria-pubblico">Triellos</div>}
        <MaterieTriello t={t} />
      </div>
    );
  }

  // Schermata intermedia (29/12): scelta la materia, prima di "Mostra domanda", solo il suo nome e il valore
  // in euro, grandi al centro.
  if (t.stato === "AttesaDomanda") {
    return (
      <div className="triello-presentazione">
        <div className="categoria-sola" style={lunghezza(t.materia)}>
          {t.materia}
        </div>
        {t.valore && (
          <div className={`valore-pubblico grande${t.valore.scossa ? " scossa" : ""}`}>{testoValore(t.valore)}</div>
        )}
      </div>
    );
  }

  // Con la domanda in onda la materia in alto, il valore e sotto domanda e alternative. Il valore si accende quando la risposta giusta è arrivata, non durante la
  // suspense.
  const vinto = t.statoDomanda === "Giusta" && inAttesa === null;
  return (
    <div className="triello-pubblico">
      <div className="categoria-pubblico" style={lunghezza(t.materia)}>
        {t.materia}
      </div>
      {t.valore && (
        <div className={`valore-pubblico${t.valore.scossa ? " scossa" : ""}${vinto ? " vinto" : ""}`}>
          {testoValore(t.valore)}
        </div>
      )}
      <RiquadroDomanda testo={d?.testo ?? ""} classe="domanda-pubblico" />
      {d && (
        <div className="triello-alternative">
          {d.alternative.map((a, i) => (
            <div key={i} className={`opzione ${i === inAttesa ? "selezionata" : a.stato}${i < visibili ? "" : " nascosto"}`}>
              <span className="lettera">{"ABCD"[i]}</span>
              {a.etichetta}
            </div>
          ))}
        </div>
      )}
    </div>
  );
}

function ModalitaCentos({ c }: { c: CentosPubblico }) {
  const ora = useOraServer(c.timerManche.stato === "corre" || c.timerTentativo.stato === "corre");
  if (c.stato === "TempoScaduto") return <div className="categoria-sola tempo-centos">Tempo!</div>;
  if (c.stato !== "InCorso" || c.domanda === null) return <div className="categoria-sola">Centos</div>;
  // I 5 s non ancora avviati si disegnano pieni e fermi; scaduti, la barra è vuota con "Tempo!".
  const tentativo = c.timerTentativo.stato === "spento" ? timerPieno(c.tentativoMs) : c.timerTentativo;
  const scaduto = c.timerTentativo.stato === "scaduto";
  return (
    <div className="centos-pubblico">
      <div className="categoria-pubblico">Centos</div>
      <div className="riquadro-domanda domanda-pubblico">{c.domanda}</div>
      <div className={`tentativo-pubblico${scaduto ? " scaduto" : ""}`}>
        <span />
        <BarraTimer t={tentativo} ora={ora} classe="barra-tentativo barra-tentativo-pubblico" />
        <span className="tempo-tentativo">{scaduto ? "Tempo!" : ""}</span>
      </div>
      <BarraTimer t={c.timerManche} ora={ora} classe="barra-pubblico barra-manche" />
    </div>
  );
}

function ModalitaGhigliottina({ g }: { g: GhigliottinaPubblico }) {
  // L'animazione della coppia (30/12): la chiave è la coppia in onda, che la conferma non cambia.
  const anim = useAnimazioneCoppia(
    `${g.numeroCoppie}|${g.numeroCoppia}|${g.coppia.map((p) => p.etichetta).join("|")}`,
    g.coppia.map((p) => p.stato),
    g.attesaEsitoMs,
  );
  // Le due parole entrano una dopo l'altra, contate dall'ora del server: una pagina ricaricata riprende da lì.
  const inComparsa =
    g.stato === "CoppiaInGioco" && g.comparsaParolaMs > 0 && oraServer() < g.aperturaCoppiaMs + g.comparsaParolaMs;
  const ora = useOraServer(g.timer.stato === "corre" || inComparsa);

  // Il titolo sta sempre in alto, nello stesso punto (30/12): anche nella scelta del round e a modalità finita.
  const titolo = <div className="categoria-pubblico">Ghigliottinas</div>;
  if (g.numeroCoppie === 0) return <div className="ghigliottina-pubblico">{titolo}</div>;

  // Finché dura l'animazione la colonna non riceve la parola nuova: ci entra quando la parola è uscita di scena.
  const parole = anim !== null ? g.parole.slice(0, -1) : g.parole;
  const timer = g.timer.stato === "spento" ? timerPieno(g.timerMs) : g.timer;
  const conclusa = g.statoCoppia !== "" && g.statoCoppia !== "Mostrata" && g.statoCoppia !== "Selezionata";
  const visibili = inComparsa ? 1 : 2;
  // Finite le coppie il montepremi scivola sotto la colonna delle parole (30/12): a sinistra resta il timer.
  const montepremiADestra = g.stato !== "AttesaRound" && g.stato !== "CoppiaInGioco";
  // La parola sbagliata colpisce il montepremi con peso: tutto lo schermo trema un attimo (30/12).
  const colpo = anim?.tipo === "conferma" && !anim.giusta && anim.passo >= 2;

  // Classe di ogni parola della coppia; null = non più a schermo (coppia conclusa, animazione finita).
  const classeParola = (stato: StatoOpzione, i: number): string | null => {
    if (anim === null) return conclusa ? null : `opzione ${stato}${i < visibili ? " entra" : " nascosto"}`;
    if (i !== anim.scelta) return "opzione neutra esce-sinistra";
    if (anim.tipo === "rivela") return anim.passo === 0 ? "opzione giusta rivelata" : "opzione giusta esce-sinistra";
    if (anim.passo === 0) return "opzione selezionata";
    if (anim.passo === 1) return "opzione selezionata cade";
    return anim.giusta ? "opzione giusta rimbalza" : "opzione sbagliata precipita";
  };

  let centro = null;
  if (g.stato === "AttesaRound") {
    centro = null; // solo il titolo in alto, le caselle vuote e il montepremi
  } else if (g.stato === "TempoScaduto") {
    centro = <div className="ghigliottina-tempo">Tempo!</div>;
  } else if (g.stato === "Rivelata" && g.parolaFinale !== null) {
    centro = (
      <div className="ghigliottina-finale" style={lunghezza(g.parolaFinale)}>
        {g.parolaFinale}
      </div>
    );
  } else if (g.stato !== "CoppiaInGioco") {
    // Parole complete e riflessione: al centro solo il timer, grande; le parole restano nella colonna.
    centro = (
      <div className="ghigliottina-timer">
        <div className={`ghigliottina-secondi${timer.stato === "pausa" ? " pausa" : ""}`}>
          {orologioGrande(mancaAlConto(timer, ora))}
        </div>
        <BarraTimer t={timer} ora={ora} classe="barra-pubblico barra-ghigliottina" />
      </div>
    );
  }

  return (
    <div
      className={`ghigliottina-pubblico${g.montepremi !== null && !montepremiADestra ? " con-montepremi" : ""}${colpo ? " colpo" : ""}`}
    >
      {titolo}
      {centro && <div className="ghigliottina-centro">{centro}</div>}
      {g.stato === "CoppiaInGioco" && (
        <div className="ghigliottina-coppia">
          {g.coppia.map((p, i) => {
            const classe = classeParola(p.stato, i);
            return (
              classe && (
                <div key={i} className={`${classe} posto-${i}`} style={lunghezza(p.etichetta)}>
                  {p.etichetta}
                </div>
              )
            );
          })}
        </div>
      )}
      {g.montepremi !== null && <Montepremi g={g} anim={anim} aDestra={montepremiADestra} />}
      <div className="colonna-parole">
        {Array.from({ length: g.numeroCoppie }, (_, i) => {
          const p = parole[i];
          return (
            <div key={i} className={`casella-parola${p ? ` piena ${p.stato}` : ""}`} style={p && lunghezza(p.etichetta)}>
              {p?.etichetta ?? ""}
            </div>
          );
        })}
      </div>
    </div>
  );
}

// Montepremi della Ghigliottina (30/12), solo grafica: in basso a sinistra, sotto le parole. La parola sbagliata lo
// taglia in due e lo dimezza; la giusta ci rimbalza sopra. È fatto di due metà sovrapposte, che il taglio separa.
function Montepremi({ g, anim, aDestra }: { g: GhigliottinaPubblico; anim: AnimazioneCoppia | null; aDestra: boolean }) {
  const conferma = anim?.tipo === "conferma" && anim.passo >= 2 ? anim : null;
  const tagliato = conferma !== null && !conferma.giusta;
  // Fino al taglio resta il valore di prima della coppia in onda; poi la metà.
  const valore = anim?.tipo === "conferma" && !anim.giusta && anim.passo < 3 ? g.montepremiPrima : g.montepremi ?? 0;
  const contenuto = (
    <>
      <span className="montepremi-etichetta">Montepremi</span>
      <span key={valore} className="montepremi-valore">
        {testoEuro(valore)}
      </span>
    </>
  );
  return (
    <div className={`montepremi${aDestra ? " sotto-colonna" : ""}`}>
      <div className={`montepremi-corpo${tagliato ? " tagliato" : ""}${conferma?.giusta ? " urtato" : ""}`}>
        <div className="montepremi-meta sinistra">{contenuto}</div>
        <div className="montepremi-meta destra">{contenuto}</div>
      </div>
    </div>
  );
}

// Lunghezza della parola per il CSS (--lettere): le parole lunghe rimpiccioliscono invece di spezzarsi a metà.
// La usano anche i titoli lunghi in alto (categoria di Estas, materia del Triello), per stare su una riga.
function lunghezza(parola: string): CSSProperties {
  return { "--lettere": Math.max(1, parola.length) } as CSSProperties;
}

// m:ss per il timer grande della Ghigliottina.
function orologioGrande(ms: number): string {
  const s = Math.ceil(ms / 1000);
  return `${Math.floor(s / 60)}:${String(s % 60).padStart(2, "0")}`;
}
