// Plancia dei Duelli (/plancia-duello, deciso il 15/12): una partita a parte, con registro, Annulla e
// Pausa generale propri. Si prepara in background mentre la serata va avanti; in sala si passa alla
// scheda /pubblico-duello. Come la plancia della serata abilita solo gli eventi in vista.ammessi.

import { useEffect, useState, type ReactNode } from "react";
import { useConnessione, type StatoConnessione } from "../connessione";
import { mancaOrologio, testoOrologio, useOraServer } from "../orologio";
import { RichiestaPin } from "./Plancia";
import { Regole } from "./Regole";

const ID_DUELLI = 7; // posizione dei Duelli tra le modalità (IdModalita) e nelle regole
import { ammesso, type DuellanteVista, type NomeEvento, type VistaPlanciaDuello } from "../protocollo";

const DURATA_MESSAGGIO_RIFIUTO_MS = 6000;

type Invia = (evento: NomeEvento, arg?: number) => void;

export function PlanciaDuello() {
  const c = useConnessione("plancia-duello");
  const [rifiutoVisibile, setRifiutoVisibile] = useState(false);

  useEffect(() => {
    document.title = "La Scossa · Plancia del duello";
  }, []);

  useEffect(() => {
    if (!c.rifiuto) return;
    setRifiutoVisibile(true);
    const t = window.setTimeout(() => setRifiutoVisibile(false), DURATA_MESSAGGIO_RIFIUTO_MS);
    return () => window.clearTimeout(t);
  }, [c.rifiuto]);

  if (c.pinRichiesto) return <RichiestaPin onPin={c.impostaPin} errore={c.rifiuto?.motivo} />;
  if (!c.vista) {
    return (
      <div className="pin">
        <Connessione stato={c.stato} />
        <p className="tenue">In attesa del server…</p>
      </div>
    );
  }

  const v = c.vista;
  const invia: Invia = (evento, arg) => c.invia(evento, arg);
  return (
    <div className="plancia plancia-duello">
      <header className="barra">
        <span className="marchio">LA SCOSSA · DUELLO</span>
        <Connessione stato={c.stato} />
        <span className="stato">
          Duello: <b>{v.stato}</b>
        </span>
        <span className="spazio" />
        <Pulsante v={v} invia={invia} evento="ANNULLA">
          ↶ Annulla ultima azione
        </Pulsante>
        {v.pausa ? (
          <Pulsante v={v} invia={invia} evento="RIPRENDI_GENERALE" className="attivo">
            ▶ Riprendi
          </Pulsante>
        ) : (
          <Pulsante v={v} invia={invia} evento="PAUSA_GENERALE">
            ❚❚ Pausa
          </Pulsante>
        )}
      </header>
      <div className="messaggi">
        {rifiutoVisibile && c.rifiuto && <div className="messaggio-rifiuto">Non eseguito: {c.rifiuto.motivo}</div>}
        {v.pausa && <div className="messaggio-pausa">DUELLO IN PAUSA: orologi e lettere fermi</div>}
        {v.server.serataTimerCorre && v.stato === "Pronti" && (
          <div className="messaggio-pausa">Un timer della serata sta correndo: metti in pausa la serata prima del Via</div>
        )}
      </div>
      <div className="contenuto contenuto-duello">
        <main className="pannello">
          <div className="azioni regole-riga">
            <Regole regole={v.server.regole} id={ID_DUELLI} nome="Duelli" />
          </div>
          {v.stato === "SceltaDuellanti" && <SceltaDuellanti v={v} invia={invia} />}
          {v.stato !== "SceltaDuellanti" && <Duello v={v} invia={invia} />}
        </main>
      </div>
      <footer className="piede">
        <span>
          Registro: {v.server.registro} ({v.debug.lunghezzaRegistro} eventi)
        </span>
        <span>
          Parole: {v.server.paroleDisponibili} disponibili su {v.paroleTotali} · {v.server.paroleUsate} nello storico
          (duelli/usate.csv)
        </span>
        <a href="/pubblico-duello" target="_blank" rel="noreferrer">
          Apri pubblico del duello
        </a>
        <a href="/plancia">Plancia della serata</a>
        <a href="/plancia-suoni" target="_blank" rel="noreferrer">
          Suoni
        </a>
      </footer>
    </div>
  );
}

function Connessione({ stato }: { stato: StatoConnessione }) {
  return <span className={`connessione ${stato === "connesso" ? "connesso" : stato}`}>{stato}</span>;
}

function Pulsante(props: {
  v: VistaPlanciaDuello;
  invia: Invia;
  evento: NomeEvento;
  arg?: number;
  className?: string;
  disabilitato?: boolean;
  children: ReactNode;
}) {
  const arg = props.arg ?? -1;
  return (
    <button
      className={props.className}
      disabled={props.disabilitato || !ammesso(props.v, props.evento, arg)}
      onClick={() => props.invia(props.evento, arg)}
    >
      {props.children}
    </button>
  );
}

function SceltaDuellanti({ v, invia }: { v: VistaPlanciaDuello; invia: Invia }) {
  const sinistra = v.indiceSinistra >= 0 ? v.concorrenti[v.indiceSinistra] : undefined;
  return (
    <section>
      <h2>Nuovo duello</h2>
      <p>
        {sinistra ? (
          <>
            Sinistra: <b>{sinistra.nome}</b> (comincia). Ora scegli chi sta a <b>destra</b>.
          </>
        ) : (
          <>
            Scegli chi sta a <b>sinistra</b>: comincia lui o lei. Il pubblico del duello mostra solo il logo.
          </>
        )}
      </p>
      {v.concorrenti.length < 2 && <p className="tenue">Servono almeno 2 concorrenti in contenuti/concorrenti.csv.</p>}
      <div className="griglia-modalita">
        {v.concorrenti.map((c, i) => (
          <Pulsante key={i} v={v} invia={invia} evento="SCEGLI_CATEGORIA" arg={i}>
            {c.nome}
            <small>{i === v.indiceSinistra ? "a sinistra" : c.foto ? "con foto" : "senza foto"}</small>
          </Pulsante>
        ))}
      </div>
      {sinistra && (
        <div className="azioni" style={{ marginTop: "1rem" }}>
          <Pulsante v={v} invia={invia} evento="FINE_MODALITA">
            Ricomincia la scelta
          </Pulsante>
        </div>
      )}
      <Avvisi avvisi={v.server.avvisi} />
    </section>
  );
}

function Duello({ v, invia }: { v: VistaPlanciaDuello; invia: Invia }) {
  const ora = useOraServer(v.stato === "ParolaInGioco" && !v.pausa);
  const e = v.ultimoEsito;
  // Dopo una giusta o un rivela la parola chiusa resta sul pubblico per cambioParolaMs: intanto i
  // pulsanti di giudizio restano spenti, così un doppio clic non giudica la parola nuova.
  const cambio = e !== null && e.tipo !== "sbagliata" && ora < e.t + v.cambioParolaMs;
  const lampo = e !== null && e.tipo === "sbagliata" && ora < e.t + 1200;
  const prossimaLettera = v.lettera.corre ? Math.ceil(mancaOrologio(v.lettera, ora) / 1000) : null;

  return (
    <section className="duello-plancia">
      <div className="duellanti-plancia">
        <Lato d={v.sinistra} lato={0} v={v} ora={ora} lampo={lampo && e?.lato === 0} />
        <div className="duello-centro-plancia">
          {v.stato === "Pronti" && <p className="esito-round">Pronti: il pubblico vede i due duellanti</p>}
          {v.stato === "Finito" && (
            <p className="esito-round">Vince {v.vincitore === 0 ? v.sinistra?.nome : v.destra?.nome}!</p>
          )}
          {v.stato === "ParoleFinite" && <p className="esito-round">Parole finite: decidono i conduttori</p>}
          {cambio && e && (
            <p className={`esito-duello ${e.tipo}`}>
              {e.tipo === "giusta" ? "Giusta" : "Rivelata"}: {e.parola} · cambio parola…
            </p>
          )}
        </div>
        <Lato d={v.destra} lato={1} v={v} ora={ora} lampo={lampo && e?.lato === 1} />
      </div>

      {v.parola && (
        <div className="parola-plancia">
          <div className="definizione-plancia">{v.definizione}</div>
          <div className="caselle-plancia">
            {v.caselle.map((c, i) => (
              <span
                key={i}
                className={`casella-plancia${c.lettera ? "" : " segno"}${c.scoperta ? " scoperta" : ""}${c.prossima ? " prossima" : ""}`}
              >
                {c.testo}
              </span>
            ))}
          </div>
          <p className="tenue">
            Lettere scoperte {v.scoperte} di {v.lettere}
            {prossimaLettera !== null
              ? ` · prossima tra ${prossimaLettera} s (riquadrata)`
              : v.stato === "ParolaInGioco"
                ? " · l'ultima si scopre solo con Rivela"
                : ""}
          </p>
        </div>
      )}

      <div className="azioni" style={{ marginTop: "1rem" }}>
        {v.stato === "Pronti" && (
          <Pulsante v={v} invia={invia} evento="MOSTRA_DOMANDA" className="primario grande">
            Via! (prima parola alla sinistra)
          </Pulsante>
        )}
        {v.stato === "ParolaInGioco" && (
          <>
            <Pulsante v={v} invia={invia} evento="CONFERMA_GIUSTA" className="grande giusta" disabilitato={cambio}>
              ✓ Giusta
            </Pulsante>
            <Pulsante v={v} invia={invia} evento="RIVELA" className="grande" disabilitato={cambio}>
              Rivela la parola
            </Pulsante>
          </>
        )}
        {(v.stato === "Finito" || v.stato === "ParoleFinite") && (
          <Pulsante v={v} invia={invia} evento="FINE_MODALITA" className="primario grande">
            Nuovo duello
          </Pulsante>
        )}
        {(v.stato === "Pronti" || v.stato === "ParolaInGioco") && (
          <Pulsante v={v} invia={invia} evento="FINE_MODALITA" className="pericolo">
            Chiudi il duello
          </Pulsante>
        )}
      </div>
      {v.stato === "ParolaInGioco" && (
        <p className="tenue" style={{ fontSize: "0.85em" }}>
          Risposta sbagliata: non si segna, chi ha la palla continua a provare con il suo orologio.
        </p>
      )}
      <p className="tenue">
        Orologi da {Math.round(v.orologioMs / 1000)} s; l'iniziale si vede subito, la seconda lettera dopo{" "}
        {Math.round(v.secondaLetteraMs / 1000)} s, poi una ogni {Math.round(v.letteraMs / 1000)} s (dati/config.json, sezione
        duelli).
      </p>
    </section>
  );
}

function Lato(props: { d: DuellanteVista | null; lato: number; v: VistaPlanciaDuello; ora: number; lampo: boolean }) {
  const { d, lato, v, ora, lampo } = props;
  if (!d) return <div className="lato-plancia" />;
  const palla = v.palla === lato && v.stato === "ParolaInGioco";
  const vince = v.stato === "Finito" && v.vincitore === lato;
  const ms = mancaOrologio(d.orologio, ora);
  return (
    <div className={`lato-plancia${palla ? " palla" : ""}${vince ? " vince" : ""}${lampo ? " lampo-sbagliata" : ""}`}>
      <div className="nome-lato">
        {lato === 0 ? "◀ " : ""}
        {d.nome}
        {lato === 1 ? " ▶" : ""}
      </div>
      <div className={`orologio-plancia${palla && v.pausa ? " pausa" : ""}`}>{testoOrologio(ms)}</div>
      <div className="tenue">{palla ? (v.pausa ? "palla · in pausa" : "ha la palla") : " "}</div>
    </div>
  );
}

function Avvisi({ avvisi }: { avvisi: string[] }) {
  if (avvisi.length === 0) return null;
  return (
    <ul className="lista-avvisi">
      {avvisi.map((a) => (
        <li key={a}>{a}</li>
      ))}
    </ul>
  );
}
