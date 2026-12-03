// Modalità 3 in plancia: round (i 4 anni), domanda con l'anno giusto, anno scelto dal concorrente.
// L'anno sbagliato resta rosso e si riprova; "prossima domanda" solo a domanda conclusa.
// Niente turni: chi risponde lo decidono i conduttori.

import { useAttesaEsito } from "../attesaEsito";
import { ammesso, type DatePlancia as VistaDate, type VistaPlancia } from "../protocollo";
import type { Invia } from "./Plancia";

export function DatePlancia({ v, d, invia }: { v: VistaPlancia; d: VistaDate; invia: Invia }) {
  // Durante la suspense (anno giallo sul pubblico prima di verde/rosso) restano spenti gli altri anni,
  // "Rivela", "Prossima domanda" e il cambio round: un clic rapido taglierebbe l'attesa in sala.
  const inAttesa =
    useAttesaEsito(
      `${d.roundCorrente}|${d.domanda?.testo ?? ""}`,
      d.anni.map((a) => a.stato),
      d.attesaEsitoMs,
    ) !== null;
  const round = d.round[d.roundCorrente];

  return (
    <div className="date">
      <div>
        <h3>Round</h3>
        <div className="categorie">
          {d.round.map((r, i) => (
            <button
              key={r.nome}
              className={i === d.roundCorrente ? "attivo" : undefined}
              disabled={inAttesa || !ammesso(v, "SCEGLI_CATEGORIA", i)}
              onClick={() => invia("SCEGLI_CATEGORIA", i)}
            >
              <span>{r.nome}</span>
              <span className="tenue">
                {r.giocate}/{r.totale}
              </span>
            </button>
          ))}
        </div>
        <p className="tenue" style={{ fontSize: "0.85em" }}>
          Si cambia round solo quando la domanda in gioco ha la risposta giusta (o è rivelata).
        </p>
      </div>

      <div>
        {d.stato === "SceltaRound" && <p className="tenue">Scegli un round per iniziare.</p>}
        {d.stato === "RoundFinito" && (
          <p>
            Round <b>{round?.nome}</b> finito: scegline un altro.
          </p>
        )}

        {d.stato === "AttesaDomanda" && d.anteprima && (
          <>
            <p className="tenue" style={{ margin: 0 }}>
              Domanda {(round?.giocate ?? 0) + 1} di {round?.totale} · <b>il pubblico vede solo gli anni</b>
            </p>
            <div className="anteprima-oggetto">
              <span className="tenue">In arrivo:</span> {d.anteprima.testo}
            </div>
            <span className="soluzione-plancia">Risposta: {d.anteprima.annoCorretto}</span>
            <Anni d={d} />
            <div className="azioni">
              <button className="primario" disabled={!ammesso(v, "MOSTRA_DOMANDA")} onClick={() => invia("MOSTRA_DOMANDA")}>
                Mostra domanda
              </button>
            </div>
          </>
        )}

        {d.stato === "DomandaInGioco" && d.domanda && (
          <>
            <p className="tenue" style={{ margin: 0 }}>
              Domanda {round?.giocate} di {round?.totale} · domanda: <b>{d.statoDomanda}</b>
            </p>
            <div className="domanda-plancia">{d.domanda.testo}</div>
            <span className="soluzione-plancia">Risposta: {d.domanda.annoCorretto}</span>

            <h3>Anno detto dal concorrente</h3>
            <div className="opzioni-plancia anni-plancia">
              {d.anni.map((a, i) => (
                <button
                  key={a.etichetta}
                  className={`opzione ${a.stato}`}
                  disabled={inAttesa || !ammesso(v, "SELEZIONA", i)}
                  onClick={() => invia("SELEZIONA", i)}
                >
                  {a.etichetta}
                  {a.corretta && <span className="corretta-segno">✓ giusto</span>}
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
                  Se è sbagliato resta rosso: il prossimo concorrente sceglie tra gli altri anni.
                </p>
              </div>
              <div>
                <h3 style={{ marginTop: 0 }}>Mostra</h3>
                <div className="azioni">
                  <button disabled={inAttesa || !ammesso(v, "RIVELA")} onClick={() => invia("RIVELA")}>
                    Rivela anno
                  </button>
                  <button
                    disabled={inAttesa || !ammesso(v, "PROSSIMA_DOMANDA")}
                    onClick={() => invia("PROSSIMA_DOMANDA")}
                  >
                    Prossima domanda (prima gli anni)
                  </button>
                </div>
                {inAttesa && <p className="tenue">Il pubblico sta per vedere l'esito…</p>}
              </div>
            </div>
          </>
        )}
      </div>
    </div>
  );
}

// Gli anni del round in attesa della domanda, con quello giusto per la domanda in arrivo.
function Anni({ d }: { d: VistaDate }) {
  return (
    <div className="opzioni-plancia anni-plancia">
      {d.anni.map((a) => (
        <div key={a.etichetta} className="opzione anno-plancia">
          {a.etichetta}
          {a.corretta && <span className="corretta-segno">✓ giusto</span>}
        </div>
      ))}
    </div>
  );
}
