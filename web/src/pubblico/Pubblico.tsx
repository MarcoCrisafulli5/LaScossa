// Schermo pubblico sul proiettore: disegna la vista che riceve, senza logica propria.
// Non riceve mai soluzioni: il server gliele nasconde (VistaPubblico non ha campi per la soluzione).

import { useEffect, type CSSProperties } from "react";
import { useAttesaEsito } from "../attesaEsito";
import { suAudio, useAudioPubblico } from "../audio";
import { BarraTimer, Tacche, timerPieno } from "../BarraTimer";
import { useConnessione } from "../connessione";
import { mancaAlConto, oraServer, trascorso, useOraServer } from "../orologio";
import {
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
      <div className="riquadro-domanda oggetto-pubblico">{e.oggetto}</div>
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

function Esa({ e }: { e: EsaPubblico }) {
  const ora = useOraServer(e.timer.stato === "corre");
  if (e.stato === "AttesaFrase" || e.stato === "Finita" || e.indizi.length === 0) {
    return <div className="categoria-sola">ESA</div>;
  }
  // Gli indizi compaiono uno ogni letturaIndizioMs seguendo il timer (si fermano con la pausa);
  // a frase conclusa si vedono tutti.
  const visibili =
    e.stato === "InGioco"
      ? Math.min(e.indizi.length, Math.floor(trascorso(e.timer, ora) / e.letturaIndizioMs) + 1)
      : e.indizi.length;
  return (
    <>
      <div className="categoria-pubblico" style={lunghezza(e.stato === "Scaduta" ? "Tempo scaduto" : "ESA")}>
        {e.stato === "Scaduta" ? "Tempo scaduto" : "ESA"}
      </div>
      <div className="esa-centro">
        <div className="indizi-pubblico">
          {e.indizi.map((indizio, i) => (
            <div key={i} className={`indizio${i < visibili ? " visibile" : ""}`}>
              {i < visibili ? indizio : ""}
            </div>
          ))}
        </div>
        {e.frase && <div className={`frase-pubblico ${e.stato.toLowerCase()}`}>{e.frase}</div>}
      </div>
      <BarraTimer t={e.timer} ora={ora} classe="barra-pubblico" />
    </>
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
  const fineComparsa = d.aperturaRoundMs + Math.max(0, d.anni.length - 1) * d.comparsaAnnoMs;
  const inComparsa = d.stato === "AttesaDomanda" && d.comparsaAnnoMs > 0 && oraServer() < fineComparsa;
  const ora = useOraServer(inComparsa);
  const visibili = inComparsa
    ? Math.min(d.anni.length, Math.floor((ora - d.aperturaRoundMs) / d.comparsaAnnoMs) + 1)
    : d.anni.length;

  if (d.anni.length === 0) return <div className="categoria-sola">¿Cuándo fue?</div>;
  // Impaginazione propria: domanda nel riquadro in alto, i 4 anni sotto su due righe e due colonne.
  return (
    <div className="date-pubblico">
      <div className="categoria-pubblico">¿Cuándo fue?</div>
      {d.domanda && <div className="riquadro-domanda domanda-pubblico">{d.domanda}</div>}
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

function ModalitaLaScossa({ s }: { s: LaScossaPubblico }) {
  // Suspense come in Estas e Date: l'alternativa appena confermata resta gialla per attesaEsitoMs.
  const inAttesa = useAttesaEsito(
    `${s.aperturaMs}|${s.domanda}`,
    s.alternative.map((a) => a.stato),
    s.attesaEsitoMs,
  );
  // Con "Mostra alternative" compaiono una ogni comparsaAlternativaMs, contate dall'ora del server
  // dell'evento: una pagina ricaricata riprende dallo stesso punto.
  const fineComparsa = s.aperturaMs + Math.max(0, s.alternative.length - 1) * s.comparsaAlternativaMs;
  const inComparsa = s.statoRound === "Aperto" && s.comparsaAlternativaMs > 0 && oraServer() < fineComparsa;
  const ora = useOraServer(inComparsa);
  const visibili = inComparsa
    ? Math.min(s.alternative.length, Math.floor((ora - s.aperturaMs) / s.comparsaAlternativaMs) + 1)
    : s.alternative.length;

  if (!s.domanda) return <div className="categoria-sola">La Scossa</div>;
  // Durante la suspense nulla deve anticipare l'esito: con l'ultima giusta (8 su 8) la scossa comparirebbe
  // subito come "soluzione", e il titolo direbbe com'è andata.
  const stato = (st: StatoOpzione, i: number): StatoOpzione =>
    i === inAttesa ? "selezionata" : inAttesa !== null && st === "soluzione" ? "neutra" : st;
  const titolo = inAttesa === null ? titoloRound[s.statoRound] : undefined;
  return (
    <div className="scossa-pubblico">
      <div
        className={`categoria-pubblico${s.statoRound === "Scossa" && titolo ? " titolo-scossa" : ""}`}
        style={lunghezza(titolo ?? "La Scossa")}
      >
        {titolo ?? "La Scossa"}
      </div>
      <div className="riquadro-domanda domanda-pubblico">{s.domanda}</div>
      <div className="alternative-pubblico">
        {s.alternative.map((a, i) => (
          <div key={i} className={`opzione ${stato(a.stato, i)}${i < visibili ? "" : " nascosto"}`}>
            {a.etichetta}
          </div>
        ))}
      </div>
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
  // Con "Mostra domanda" le alternative compaiono una ogni comparsaAlternativaMs, contate dall'ora del
  // server dell'evento: una pagina ricaricata riprende dallo stesso punto.
  const n = d?.alternative.length ?? 0;
  const fineComparsa = t.aperturaMs + Math.max(0, n - 1) * t.comparsaAlternativaMs;
  const inComparsa = t.statoDomanda === "Mostrata" && t.comparsaAlternativaMs > 0 && oraServer() < fineComparsa;
  const ora = useOraServer(inComparsa);
  const visibili = inComparsa ? Math.min(n, Math.floor((ora - t.aperturaMs) / t.comparsaAlternativaMs) + 1) : n;

  // Prima della scelta (e a modalità finita) l'elenco delle materie, con quelle già giocate spente.
  if (t.stato === "SceltaMateria" || t.stato === "Finita") {
    return (
      <div className="triello-pubblico">
        <div className="categoria-pubblico">Triellos</div>
        <div className="materie-pubblico">
          {t.materie.map((m, i) => (
            <div key={i} className={`materia-pubblico${m.chiusa ? " chiusa" : ""}`}>
              {m.nome}
            </div>
          ))}
        </div>
      </div>
    );
  }
  // Materia scelta a scatola chiusa: solo il suo nome, grande. Valore e domanda arrivano con "Mostra domanda".
  if (!d) return <div className="categoria-sola">{t.materia}</div>;

  // Il valore si accende quando la risposta giusta è arrivata, non durante la suspense.
  const vinto = t.statoDomanda === "Giusta" && inAttesa === null;
  return (
    <div className="triello-pubblico">
      <div className="categoria-pubblico" style={lunghezza(t.materia)}>
        {t.materia}
      </div>
      <div className={`valore-pubblico${d.valore.scossa ? " scossa" : ""}${vinto ? " vinto" : ""}`}>
        {testoValore(d.valore)}
      </div>
      <div className="riquadro-domanda domanda-pubblico">{d.testo}</div>
      <div className="triello-alternative">
        {d.alternative.map((a, i) => (
          <div key={i} className={`opzione ${i === inAttesa ? "selezionata" : a.stato}${i < visibili ? "" : " nascosto"}`}>
            <span className="lettera">{"ABCD"[i]}</span>
            {a.etichetta}
          </div>
        ))}
      </div>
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
        <Tacche avvii={c.avvii} massimo={c.avviiPerDomanda} classe="tacche-pubblico" />
        <BarraTimer t={tentativo} ora={ora} classe="barra-tentativo barra-tentativo-pubblico" />
        <span className="tempo-tentativo">{scaduto ? "Tempo!" : ""}</span>
      </div>
      <BarraTimer t={c.timerManche} ora={ora} classe="barra-pubblico barra-manche" />
    </div>
  );
}

function ModalitaGhigliottina({ g }: { g: GhigliottinaPubblico }) {
  // Suspense come nelle altre modalità a scelta: la chiave è la coppia in onda, che la conferma non cambia.
  const inAttesa = useAttesaEsito(
    `${g.numeroCoppie}|${g.numeroCoppia}|${g.coppia.map((p) => p.etichetta).join("|")}`,
    g.coppia.map((p) => p.stato),
    g.attesaEsitoMs,
  );
  const ora = useOraServer(g.timer.stato === "corre");

  if (g.numeroCoppie === 0) return <div className="categoria-sola">Ghigliottinas</div>;

  // Durante la suspense nulla anticipa l'esito: la parola scelta resta gialla, la giusta non si rivela,
  // la lama non cala e la colonna non riceve la parola nuova.
  const stato = (st: StatoOpzione, i: number): StatoOpzione =>
    i === inAttesa ? "selezionata" : inAttesa !== null ? "neutra" : st;
  const parole = inAttesa !== null ? g.parole.slice(0, -1) : g.parole;
  const timer = g.timer.stato === "spento" ? timerPieno(g.timerMs) : g.timer;

  let centro;
  if (g.stato === "AttesaRound") {
    centro = <div className="ghigliottina-titolo">Ghigliottinas</div>;
  } else if (g.stato === "CoppiaInGioco") {
    centro = (
      <div className="ghigliottina-coppia">
        {g.coppia.map((p, i) => (
          <div key={i} className={`opzione ${stato(p.stato, i)}`} style={lunghezza(p.etichetta)}>
            {p.etichetta}
          </div>
        ))}
      </div>
    );
  } else if (g.stato === "TempoScaduto") {
    centro = <div className="ghigliottina-tempo">Tempo!</div>;
  } else if (g.stato === "Rivelata" && g.parolaFinale !== null) {
    centro = (
      <div className="ghigliottina-finale" style={lunghezza(g.parolaFinale)}>
        {g.parolaFinale}
      </div>
    );
  } else {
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
    <div className="ghigliottina-pubblico">
      {g.stato !== "AttesaRound" && <div className="categoria-pubblico">Ghigliottinas</div>}
      <div className="ghigliottina-centro">{centro}</div>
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
