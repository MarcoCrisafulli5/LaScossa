// Modalità 7 in plancia: round (coppie di parole e parola finale), parola scelta dal concorrente e
// conferma; la parola giusta di ogni coppia va nella colonna del pubblico anche se il concorrente
// sbaglia. Finite le coppie, "Avvia" il timer e "Rivela la parola finale", un pulsante a parte e
// diverso dal "Rivela" della coppia. Niente turni né giudizio finale: li tengono i conduttori.
// Il montepremi (30/12) è solo grafica: lo scrivono i conduttori all'inizio, il pubblico lo dimezza a ogni parola
// sbagliata.

import { useEffect, useState } from "react";
import { useAnimazioneCoppia } from "../animazioneGhigliottina";
import { BarraTimer, timerPieno } from "../BarraTimer";
import { useOraServer } from "../orologio";
import { ammesso, testoEuro, type GhigliottinaPlancia as VistaGhigliottina, type VistaPlancia } from "../protocollo";
import type { Invia } from "./Plancia";

const esitoCoppia: Record<string, string> = {
  Giusta: "Parola giusta: va nella colonna.",
  Sbagliata: "Parola sbagliata: la giusta si rivela e va nella colonna.",
  Rivelata: "Coppia rivelata: la parola giusta va nella colonna.",
};

export function GhigliottinaPlancia({ v, g, invia }: { v: VistaPlancia; g: VistaGhigliottina; invia: Invia }) {
  const coppia = g.coppiaCorrente >= 0 ? g.coppie[g.coppiaCorrente] : null;
  // Suspense e animazione del pubblico (30/12): la chiave è la coppia in onda, che non cambia con la conferma.
  const inAttesa =
    useAnimazioneCoppia(
      `${g.roundCorrente}|${g.coppiaCorrente}`,
      coppia?.parole.map((p) => p.stato) ?? [],
      g.attesaEsitoMs,
    ) !== null;
  const ora = useOraServer(g.timer.stato === "corre");
  const minuti = formatoTempo(g.timerMs);
  const ultima = g.coppiaCorrente === g.coppie.length - 1;
  const finale = g.stato === "Riflessione" || g.stato === "TempoScaduto";

  return (
    <div className="ghigliottina">
      <div>
        <h3>Round</h3>
        <div className="categorie">
          {g.round.map((r, i) => (
            <button
              key={i}
              className={i === g.roundCorrente ? "attivo" : undefined}
              disabled={!ammesso(v, "SCEGLI_CATEGORIA", i)}
              onClick={() => invia("SCEGLI_CATEGORIA", i)}
            >
              <span>{r.nome}</span>
              <span className="tenue">{r.giocati > 0 ? "giocato" : `${r.totale} coppie`}</span>
            </button>
          ))}
        </div>
        <p className="tenue" style={{ fontSize: "0.85em" }}>
          Un round giocato non torna. Si cambia round prima di mostrare la prima coppia o dopo la parola finale.
        </p>
        <Montepremi v={v} g={g} invia={invia} />
      </div>

      <div>
        {g.stato === "SceltaRound" && (
          <>
            <p className="tenue">Scegli un round, o parti dal primo.</p>
            <div className="azioni">
              <button className="primario" disabled={!ammesso(v, "PROSSIMA_DOMANDA")} onClick={() => invia("PROSSIMA_DOMANDA")}>
                Primo round
              </button>
            </div>
          </>
        )}
        {g.stato === "Finita" && <p>Tutti i round sono stati giocati: "Fine modalità" per tornare alla scelta.</p>}

        {g.stato !== "SceltaRound" && g.stato !== "Finita" && (
          <>
            <p className="tenue" style={{ margin: 0 }}>
              Parole nella colonna: <b>{g.paroleTrovate}/{g.coppie.length}</b> · stato: <b>{g.stato}</b>
              {g.stato === "AttesaRound" && (
                <>
                  {" "}
                  · <b>il pubblico vede il titolo e le caselle vuote</b>
                </>
              )}
            </p>
            <p style={{ margin: "0.5rem 0" }}>
              Parola finale: <span className="soluzione-plancia parola-finale-plancia">{g.parolaFinale}</span>
            </p>
          </>
        )}

        {g.stato === "AttesaRound" && (
          <>
            <Coppie g={g} />
            <div className="azioni">
              <button className="primario grande" disabled={!ammesso(v, "MOSTRA_DOMANDA")} onClick={() => invia("MOSTRA_DOMANDA")}>
                Mostra la prima coppia
              </button>
            </div>
          </>
        )}

        {g.stato === "CoppiaInGioco" && coppia && (
          <>
            <h3>
              Coppia {g.coppiaCorrente + 1} di {g.coppie.length}: parola detta dal concorrente
            </h3>
            <div className="opzioni-plancia">
              {coppia.parole.map((p, i) => (
                <button
                  key={i}
                  className={`opzione ${p.stato}`}
                  disabled={inAttesa || !ammesso(v, "SELEZIONA", i)}
                  onClick={() => invia("SELEZIONA", i)}
                >
                  {p.etichetta}
                  {p.corretta && <span className="corretta-segno">✓ giusta</span>}
                </button>
              ))}
            </div>
            {g.coppiaConclusa && !inAttesa && <p className="esito-round">{esitoCoppia[coppia.stato]}</p>}

            <div className="gruppi">
              <div>
                <h3 style={{ marginTop: 0 }}>Segna</h3>
                <div className="azioni">
                  <button className="primario" disabled={!ammesso(v, "CONFERMA")} onClick={() => invia("CONFERMA")}>
                    Conferma parola
                  </button>
                </div>
                <p className="tenue" style={{ fontSize: "0.9em" }}>
                  Una sola scelta per coppia: giusta verde, sbagliata rossa e la giusta si rivela.
                </p>
              </div>
              <div>
                <h3 style={{ marginTop: 0 }}>Mostra</h3>
                <div className="azioni">
                  <button disabled={inAttesa || !ammesso(v, "RIVELA")} onClick={() => invia("RIVELA")}>
                    Rivela coppia
                  </button>
                  <button
                    disabled={inAttesa || !ammesso(v, "PROSSIMA_DOMANDA")}
                    onClick={() => invia("PROSSIMA_DOMANDA")}
                  >
                    {ultima ? "Fine coppie: parole complete ▶" : "Prossima coppia ▶"}
                  </button>
                </div>
                {inAttesa && <p className="tenue">Il pubblico sta per vedere l'esito…</p>}
              </div>
            </div>
            <Coppie g={g} />
          </>
        )}

        {(g.stato === "ParoleComplete" || finale || g.stato === "Rivelata") && (
          <>
            <BarraTimer t={g.timer.stato === "spento" ? timerPieno(g.timerMs) : g.timer} ora={ora} />
            {g.stato === "TempoScaduto" && <p className="esito-round">Tempo scaduto: rivela la parola finale.</p>}
            {g.stato === "Rivelata" && <p className="esito-round">Parola finale in onda: {g.parolaFinale}</p>}
            <div className="azioni">
              {g.stato === "ParoleComplete" && (
                <button className="primario grande" disabled={!ammesso(v, "AVVIA_TIMER")} onClick={() => invia("AVVIA_TIMER")}>
                  Avvia {minuti}
                </button>
              )}
              {finale && (
                <button className="rivela-finale" disabled={!ammesso(v, "RIVELA")} onClick={() => invia("RIVELA")}>
                  Rivela la parola finale
                </button>
              )}
              {g.stato === "Riflessione" &&
                (v.pausa ? (
                  <button className="grande attivo" disabled={!ammesso(v, "RIPRENDI_GENERALE")} onClick={() => invia("RIPRENDI_GENERALE")}>
                    ▶ Riprendi
                  </button>
                ) : (
                  <button className="grande" disabled={!ammesso(v, "PAUSA_GENERALE")} onClick={() => invia("PAUSA_GENERALE")}>
                    ❚❚ Pausa
                  </button>
                ))}
              {g.stato === "Rivelata" && (
                <button className="primario grande" disabled={!ammesso(v, "PROSSIMA_DOMANDA")} onClick={() => invia("PROSSIMA_DOMANDA")}>
                  Prossimo round
                </button>
              )}
            </div>
            {g.stato === "Riflessione" && (
              <p className="tenue" style={{ fontSize: "0.9em" }}>
                Se il concorrente risponde prima, "Rivela la parola finale" ferma il timer.
              </p>
            )}
            <Coppie g={g} />
          </>
        )}
      </div>
    </div>
  );
}

// Montepremi (30/12), solo grafica: si scrive all'inizio della Ghigliottina e vale per ogni round, dimezzato a ogni
// parola sbagliata del round. 0 lo toglie dal pubblico. Come il riquadro, Annulla non lo tocca.
function Montepremi({ v, g, invia }: { v: VistaPlancia; g: VistaGhigliottina; invia: Invia }) {
  const [testo, setTesto] = useState(g.montepremi > 0 ? String(g.montepremi) : "");
  useEffect(() => setTesto(g.montepremi > 0 ? String(g.montepremi) : ""), [g.montepremi]);
  const cifre = testo.replace(/\D/g, "");
  const euro = cifre === "" ? 0 : Number(cifre);
  const valido = Number.isSafeInteger(euro) && euro <= 2_000_000_000;
  return (
    <div className="montepremi-plancia">
      <h3>Montepremi</h3>
      <div className="azioni">
        <input
          inputMode="numeric"
          placeholder="es. 25000"
          value={testo}
          onChange={(e) => setTesto(e.target.value)}
          aria-label="Montepremi in euro"
        />
        <button
          disabled={!valido || euro === g.montepremi || !ammesso(v, "IMPOSTA_MONTEPREMI", 0)}
          onClick={() => invia("IMPOSTA_MONTEPREMI", euro)}
        >
          Imposta
        </button>
      </div>
      <p className="tenue" style={{ fontSize: "0.85em" }}>
        {g.montepremi > 0 ? (
          <>
            Sul pubblico: <b>{testoEuro(g.montepremiAttuale)}</b>
            {g.montepremiAttuale !== g.montepremi && ` (impostato ${testoEuro(g.montepremi)}, dimezzato a ogni sbagliata)`}
          </>
        ) : (
          "Nessun montepremi: scrivilo prima della prima coppia. Solo grafica: una parola sbagliata lo dimezza."
        )}
      </p>
    </div>
  );
}

// Tutte le coppie del round con la parola giusta segnata e, per quelle già giocate, l'esito.
function Coppie({ g }: { g: VistaGhigliottina }) {
  return (
    <div className="coppie-plancia">
      {g.coppie.map((c, i) => (
        <div key={i} className={`coppia-plancia${i === g.coppiaCorrente ? " corrente" : ""}`}>
          <span className="tenue">{i + 1}.</span>
          {c.parole.map((p, k) => (
            <span key={k} className={p.corretta ? "giusta-plancia" : "tenue"}>
              {p.etichetta}
            </span>
          ))}
          <span className="tenue esito-coppia">{c.stato === "Mostrata" || c.stato === "Selezionata" ? "in gioco" : c.stato}</span>
        </div>
      ))}
    </div>
  );
}

function formatoTempo(ms: number): string {
  const s = Math.round(ms / 1000);
  if (s % 60 === 0) return s === 60 ? "1 minuto" : `${s / 60} minuti`;
  return `${s} s`;
}
