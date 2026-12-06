// Modalità 4 in plancia: round (una domanda e 9 alternative, una sola sbagliata: la scossa),
// alternativa scelta dal concorrente, conferma. Le giuste restano verdi e il round continua; il round
// finisce con la scossa, con 8 giuste su 8 o con "Rivela scossa". Niente turni: li decidono i conduttori.

import { useAttesaEsito } from "../attesaEsito";
import { ammesso, type LaScossaPlancia as VistaScossa, type VistaPlancia } from "../protocollo";
import type { Invia } from "./Plancia";

const esitoRound: Record<string, string> = {
  Scossa: "⚡ Scossa! Il round è finito.",
  Superato: "Tutte e 8 le giuste trovate: round superato.",
  Rivelato: "Scossa rivelata: il round è finito.",
};

export function LaScossaPlancia({ v, s, invia }: { v: VistaPlancia; s: VistaScossa; invia: Invia }) {
  // Durante la suspense (alternativa gialla sul pubblico prima di verde/rosso) restano spenti le altre
  // alternative, "Rivela", "Prossimo round" e il cambio round: un clic rapido taglierebbe l'attesa in sala.
  const inAttesa =
    useAttesaEsito(
      `${s.roundCorrente}|${s.stato}`,
      s.alternative.map((a) => a.stato),
      s.attesaEsitoMs,
    ) !== null;

  return (
    <div className="lascossa">
      <div>
        <h3>Round</h3>
        <div className="categorie">
          {s.round.map((r, i) => (
            <button
              key={i}
              className={i === s.roundCorrente ? "attivo" : undefined}
              disabled={inAttesa || !ammesso(v, "SCEGLI_CATEGORIA", i)}
              onClick={() => invia("SCEGLI_CATEGORIA", i)}
            >
              <span>{r.domanda}</span>
              <span className="tenue">{r.giocato ? "giocato" : ""}</span>
            </button>
          ))}
        </div>
        <p className="tenue" style={{ fontSize: "0.85em" }}>
          Un round giocato non torna. Si cambia round solo a round finito (scossa, 8 su 8 o rivelato).
        </p>
      </div>

      <div>
        {s.stato === "SceltaRound" && <p className="tenue">Scegli un round, o parti dal primo.</p>}
        {s.stato === "Finita" && <p>Tutti i round sono stati giocati: "Fine modalità" per tornare alla scelta.</p>}

        {s.stato === "AttesaRound" && (
          <>
            <p className="tenue" style={{ margin: 0 }}>
              <b>Il pubblico vede solo la domanda</b>: le alternative compaiono con "Mostra alternative".
            </p>
            <div className="domanda-plancia">{s.domanda}</div>
            <Alternative s={s} />
            <div className="azioni">
              <button className="primario" disabled={!ammesso(v, "MOSTRA_DOMANDA")} onClick={() => invia("MOSTRA_DOMANDA")}>
                Mostra alternative
              </button>
            </div>
          </>
        )}

        {s.stato === "RoundInGioco" && (
          <>
            <p className="tenue" style={{ margin: 0 }}>
              Giuste trovate: <b>{s.prese}/8</b> · round: <b>{s.statoRound}</b>
            </p>
            <div className="domanda-plancia">{s.domanda}</div>
            {s.roundConcluso && !inAttesa && <p className="esito-round">{esitoRound[s.statoRound]}</p>}

            <h3>Alternativa detta dal concorrente</h3>
            <div className="opzioni-plancia alternative-plancia">
              {s.alternative.map((a, i) => (
                <button
                  key={i}
                  className={`opzione ${a.stato}`}
                  disabled={inAttesa || !ammesso(v, "SELEZIONA", i)}
                  onClick={() => invia("SELEZIONA", i)}
                >
                  {a.etichetta}
                  {!a.corretta && <span className="scossa-segno">⚡ scossa</span>}
                </button>
              ))}
            </div>

            <div className="gruppi">
              <div>
                <h3 style={{ marginTop: 0 }}>Segna</h3>
                <div className="azioni">
                  <button className="primario" disabled={!ammesso(v, "CONFERMA")} onClick={() => invia("CONFERMA")}>
                    Conferma risposta
                  </button>
                </div>
                <p className="tenue" style={{ fontSize: "0.9em" }}>
                  Se è giusta resta verde e si continua; se è la scossa il round finisce.
                </p>
              </div>
              <div>
                <h3 style={{ marginTop: 0 }}>Mostra</h3>
                <div className="azioni">
                  <button disabled={inAttesa || !ammesso(v, "RIVELA")} onClick={() => invia("RIVELA")}>
                    Rivela scossa
                  </button>
                  <button
                    disabled={inAttesa || !ammesso(v, "PROSSIMA_DOMANDA")}
                    onClick={() => invia("PROSSIMA_DOMANDA")}
                  >
                    Prossimo round
                  </button>
                </div>
                {inAttesa && <p className="tenue">Il pubblico sta per vedere l'esito…</p>}
              </div>
            </div>
          </>
        )}

        {s.stato === "SceltaRound" && (
          <div className="azioni">
            <button className="primario" disabled={!ammesso(v, "PROSSIMA_DOMANDA")} onClick={() => invia("PROSSIMA_DOMANDA")}>
              Primo round
            </button>
          </div>
        )}
      </div>
    </div>
  );
}

// Le alternative del round in attesa, con la scossa segnata: solo per i conduttori.
function Alternative({ s }: { s: VistaScossa }) {
  return (
    <div className="opzioni-plancia alternative-plancia">
      {s.alternative.map((a, i) => (
        <div key={i} className="opzione anno-plancia">
          {a.etichetta}
          {!a.corretta && <span className="scossa-segno">⚡ scossa</span>}
        </div>
      ))}
    </div>
  );
}
