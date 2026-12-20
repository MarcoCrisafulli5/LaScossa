// Modalità 5 in plancia: materie (di solito una domanda ciascuna), domanda con 4 alternative e un
// valore (punti o scossa). La materia si sceglie a scatola chiusa: il valore va in onda con la domanda.
// L'alternativa sbagliata resta rossa e si riprova; la giusta chiude la materia. Niente turni: chi
// risponde lo decidono i conduttori.

import { useAttesaEsito } from "../attesaEsito";
import {
  ammesso,
  testoValore,
  type DomandaTrielloPlancia,
  type TrielloPlancia as VistaTriello,
  type VistaPlancia,
} from "../protocollo";
import type { Invia } from "./Plancia";

export function TrielloPlancia({ v, t, invia }: { v: VistaPlancia; t: VistaTriello; invia: Invia }) {
  // Durante la suspense (alternativa gialla sul pubblico prima di verde/rosso) restano spenti le altre
  // alternative, "Rivela", "Prossima" e il cambio materia. La chiave non usa lo stato della macchina:
  // con la risposta giusta passa da DomandaInGioco a MateriaChiusa, e l'attesa deve continuare.
  const inAttesa =
    useAttesaEsito(
      `${t.materiaCorrente}|${t.domanda?.numero ?? 0}`,
      t.domanda?.alternative.map((a) => a.stato) ?? [],
      t.attesaEsitoMs,
    ) !== null;
  const materia = t.materiaCorrente >= 0 ? t.materie[t.materiaCorrente] : undefined;

  return (
    <div className="triello">
      <div>
        <h3>Materie</h3>
        <div className="categorie">
          {t.materie.map((m, i) => (
            <button
              key={i}
              className={i === t.materiaCorrente ? "attivo" : undefined}
              disabled={inAttesa || !ammesso(v, "SCEGLI_CATEGORIA", i)}
              onClick={() => invia("SCEGLI_CATEGORIA", i)}
            >
              <span>{m.nome}</span>
              <span className="tenue">
                {m.vinta ? "vinta" : m.chiusa ? "chiusa" : m.totale > 1 ? `${m.giocate}/${m.totale}` : ""}
              </span>
            </button>
          ))}
        </div>
        <p className="tenue" style={{ fontSize: "0.85em" }}>
          Una materia chiusa non torna. Si cambia materia solo in attesa o a domanda conclusa.
        </p>
      </div>

      <div>
        {t.stato === "SceltaMateria" && (
          <>
            <p className="tenue">Scegli una materia, o parti dalla prima. Il pubblico vede l'elenco delle materie.</p>
            <div className="azioni">
              <button
                className="primario"
                disabled={!ammesso(v, "PROSSIMA_DOMANDA")}
                onClick={() => invia("PROSSIMA_DOMANDA")}
              >
                Prima materia
              </button>
            </div>
          </>
        )}
        {t.stato === "Finita" && <p>Tutte le materie sono state giocate: "Fine modalità" per tornare alla scelta.</p>}

        {t.stato === "AttesaDomanda" && t.anteprima && (
          <>
            <p className="tenue" style={{ margin: 0 }}>
              <b>Il pubblico vede solo la materia</b> ({materia?.nome}): domanda, alternative e valore compaiono con
              "Mostra domanda".
            </p>
            <Valore d={t.anteprima} />
            <div className="domanda-plancia">{t.anteprima.testo}</div>
            <div className="opzioni-plancia triello-plancia">
              {t.anteprima.alternative.map((a, i) => (
                <div key={i} className="opzione anno-plancia">
                  <span className="lettera">{lettera(i)}</span> {a.etichetta}
                  {a.corretta && <span className="corretta-segno">✓ giusta</span>}
                </div>
              ))}
            </div>
            <div className="azioni">
              <button className="primario" disabled={!ammesso(v, "MOSTRA_DOMANDA")} onClick={() => invia("MOSTRA_DOMANDA")}>
                Mostra domanda
              </button>
              <button disabled={!ammesso(v, "MOSTRA_ELENCO")} onClick={() => invia("MOSTRA_ELENCO")}>
                Torna all'elenco delle materie
              </button>
            </div>
          </>
        )}

        {(t.stato === "DomandaInGioco" || t.stato === "MateriaChiusa") && t.domanda && (
          <>
            <p className="tenue" style={{ margin: 0 }}>
              {materia?.nome}
              {materia && materia.totale > 1 ? ` · domanda ${t.domanda.numero} di ${materia.totale}` : ""} · domanda:{" "}
              <b>{t.statoDomanda}</b>
            </p>
            <Valore d={t.domanda} />
            <div className="domanda-plancia">{t.domanda.testo}</div>
            {!inAttesa && <Esito t={t} />}

            <h3>Alternativa detta dal concorrente</h3>
            <div className="opzioni-plancia triello-plancia">
              {t.domanda.alternative.map((a, i) => (
                <button
                  key={i}
                  className={`opzione ${a.stato}`}
                  disabled={inAttesa || !ammesso(v, "SELEZIONA", i)}
                  onClick={() => invia("SELEZIONA", i)}
                >
                  <span className="lettera">{lettera(i)}</span> {a.etichetta}
                  {a.corretta && <span className="corretta-segno">✓ giusta</span>}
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
                  Se è sbagliata resta rossa e risponde un altro concorrente; se è giusta la materia è chiusa.
                </p>
              </div>
              <div>
                <h3 style={{ marginTop: 0 }}>Mostra</h3>
                <div className="azioni">
                  <button disabled={inAttesa || !ammesso(v, "RIVELA")} onClick={() => invia("RIVELA")}>
                    Rivela risposta
                  </button>
                  <button
                    disabled={inAttesa || !ammesso(v, "PROSSIMA_DOMANDA")}
                    onClick={() => invia("PROSSIMA_DOMANDA")}
                  >
                    {t.stato === "MateriaChiusa" ? "Prossima materia" : "Prossima domanda"}
                  </button>
                  <button disabled={inAttesa || !ammesso(v, "MOSTRA_ELENCO")} onClick={() => invia("MOSTRA_ELENCO")}>
                    Mostra l'elenco delle materie
                  </button>
                </div>
                <p className="tenue" style={{ fontSize: "0.85em" }}>
                  L'elenco torna sul pubblico per far scegliere la prossima materia al concorrente.
                </p>
                {inAttesa && <p className="tenue">Il pubblico sta per vedere l'esito…</p>}
              </div>
            </div>
          </>
        )}
      </div>
    </div>
  );
}

const lettera = (i: number) => "ABCD"[i] ?? "?";

function Valore({ d }: { d: DomandaTrielloPlancia }) {
  return (
    <p style={{ margin: "0.4em 0" }}>
      Valore: <span className={`valore-plancia${d.valore.scossa ? " scossa" : ""}`}>{testoValore(d.valore)}</span>
    </p>
  );
}

function Esito({ t }: { t: VistaTriello }) {
  const m = t.materiaCorrente >= 0 ? t.materie[t.materiaCorrente] : undefined;
  if (t.stato === "MateriaChiusa") {
    return (
      <p className="esito-round">
        {m?.vinta ? "Risposta giusta: materia vinta." : "Risposta rivelata: materia chiusa senza vincitore."}
      </p>
    );
  }
  if (t.statoDomanda === "Rivelata") {
    return <p className="esito-round">Risposta rivelata: si passa alla domanda successiva della materia.</p>;
  }
  return null;
}
