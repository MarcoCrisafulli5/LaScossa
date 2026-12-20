// Modalità 6 in plancia: manche di 100 s, 5 s per il concorrente avviati da qui (al massimo avviiPerDomanda
// volte per domanda), "Prossima domanda" e la pausa dei timer (20/12): congela i due timer ma lascia cambiare
// domanda. La pausa generale resta nella barra in alto e blocca tutto. Nessun giudizio: chi risponde e se è
// giusto lo dicono i conduttori.

import { BarraTimer, Tacche, timerPieno } from "../BarraTimer";
import { useOraServer } from "../orologio";
import { ammesso, type CentosPlancia as Centos, type DomandaCentosPlancia, type VistaPlancia } from "../protocollo";
import type { Invia } from "./Plancia";

export function CentosPlancia({ v, c, invia }: { v: VistaPlancia; c: Centos; invia: Invia }) {
  const ora = useOraServer(c.timerManche.stato === "corre" || c.timerTentativo.stato === "corre");

  if (c.stato === "Finita") {
    return <p>Domande finite ({c.totale}): chiudi la modalità con "Fine modalità".</p>;
  }

  const tentativo = c.timerTentativo.stato === "spento" ? timerPieno(c.tentativoMs) : c.timerTentativo;
  // Pausa dei timer di Centos: la manche è ferma ma la serata non è in pausa generale.
  const timerInPausa = c.stato === "InCorso" && c.timerManche.stato === "pausa" && !v.pausa;
  const secondi = Math.round(c.tentativoMs / 1000);
  const etichettaAvvio =
    c.avvii === 0
      ? `Avvia ${secondi} s (1° concorrente)`
      : c.avvii < c.avviiPerDomanda
        ? `Riavvia ${secondi} s (${c.avvii + 1}° concorrente)`
        : `${secondi} s già avviati ${c.avvii} volte`;

  return (
    <div className="centos">
      <p className="tenue" style={{ margin: 0 }}>
        Domanda {c.domanda ? c.domanda.numero : c.giocate} di {c.totale} · manche {Math.max(1, c.manche)} · stato:{" "}
        <b>{c.stato}</b>
        {c.stato === "Pronta" && (
          <>
            {" "}
            · <b>il pubblico vede solo il titolo</b>
          </>
        )}
      </p>

      {c.stato !== "Pronta" && (
        <div className="timer-centos">
          <span className="tenue">Manche</span>
          <BarraTimer t={c.timerManche} ora={ora} />
          <span className="tenue">Concorrente</span>
          <div className="tentativo-plancia">
            <Tacche avvii={c.avvii} massimo={c.avviiPerDomanda} />
            <BarraTimer t={tentativo} ora={ora} classe="barra-tentativo" />
          </div>
        </div>
      )}

      {c.stato === "TempoScaduto" && <p className="esito-round">Tempo scaduto: fine della manche {c.manche}</p>}

      {c.domanda && <Domanda d={c.domanda} />}

      <div className="azioni" style={{ marginTop: "1rem" }}>
        {c.stato === "InCorso" ? (
          <>
            <button className="primario grande" disabled={!ammesso(v, "AVVIA_TIMER")} onClick={() => invia("AVVIA_TIMER")}>
              {etichettaAvvio}
            </button>
            <button className="grande" disabled={!ammesso(v, "PROSSIMA_DOMANDA")} onClick={() => invia("PROSSIMA_DOMANDA")}>
              {c.anteprima ? "Prossima domanda ▶" : "Ultima domanda: chiudi la modalità"}
            </button>
          </>
        ) : (
          <button className="primario grande" disabled={!ammesso(v, "MOSTRA_DOMANDA")} onClick={() => invia("MOSTRA_DOMANDA")}>
            {c.stato === "Pronta" ? "Avvia la manche" : "Nuova manche"} (prima domanda in onda)
          </button>
        )}
        {c.stato === "InCorso" &&
          (timerInPausa ? (
            <button className="grande attivo" disabled={!ammesso(v, "RIPRENDI_TIMER")} onClick={() => invia("RIPRENDI_TIMER")}>
              ▶ Riprendi timer
            </button>
          ) : (
            <button className="grande" disabled={!ammesso(v, "PAUSA_TIMER")} onClick={() => invia("PAUSA_TIMER")}>
              ❚❚ Pausa timer
            </button>
          ))}
      </div>
      {timerInPausa && (
        <p className="tenue" style={{ fontSize: "0.85em" }}>
          Timer in pausa: puoi cambiare domanda, il pubblico la vede subito. Ripartono con "Riprendi timer".
        </p>
      )}

      {c.anteprima ? (
        <div className="anteprima-centos">
          <h3>{c.stato === "InCorso" ? "Prossima" : "In arrivo"}</h3>
          <Domanda d={c.anteprima} />
        </div>
      ) : (
        c.stato !== "InCorso" && <p className="tenue">Non ci sono altre domande per una nuova manche.</p>
      )}
    </div>
  );
}

function Domanda({ d }: { d: DomandaCentosPlancia }) {
  return (
    <div className="domanda-centos">
      <div className="testo">{d.testo}</div>
      {d.risposta ? (
        <span className="soluzione-plancia">Risposta: {d.risposta}</span>
      ) : (
        <span className="tenue">(risposta non indicata nel CSV)</span>
      )}
    </div>
  );
}
