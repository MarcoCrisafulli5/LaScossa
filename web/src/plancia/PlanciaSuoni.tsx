// Plancia dei suoni (/plancia-suoni, soundboard, 15/12). Una pagina a parte, anche su un altro dispositivo:
// un pulsante per suono, raggruppati come in contenuti/suoni.csv. Si sceglie l'uscita (schermo pubblico
// della serata o del duello) e il suono esce da lì. Niente partite: i suoni non vanno nel registro e
// Annulla non li tocca. Scorciatoie: il tasto scritto nel CSV, Esc = ferma tutto.

import { useEffect, useRef, useState } from "react";
import { useConnessione, type Connessione as ConnessioneServer, type StatoConnessione } from "../connessione";
import { RichiestaPin } from "./Plancia";
import type { SuonoCatalogo, UscitaAudio, VistaSuoni } from "../protocollo";

type InviaSuono = ConnessioneServer<VistaSuoni>["inviaSuono"];

const DURATA_MESSAGGIO_RIFIUTO_MS = 6000;
const DURATA_LAMPO_MS = 350; // il pulsante di un effetto si illumina un attimo al clic
const INTERVALLO_VOLUME_MS = 120; // mentre si trascina il cursore, un invio ogni tanto

const NOME_USCITA: Record<UscitaAudio, string> = { serata: "Serata", duello: "Duello" };
const PAGINA_USCITA: Record<UscitaAudio, string> = { serata: "/pubblico", duello: "/pubblico-duello" };

export function PlanciaSuoni() {
  const c = useConnessione("plancia-suoni");
  const [rifiutoVisibile, setRifiutoVisibile] = useState(false);

  useEffect(() => {
    document.title = "La Scossa · Suoni";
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
  return (
    <Soundboard
      v={c.vista}
      stato={c.stato}
      inviaSuono={c.inviaSuono}
      rifiuto={rifiutoVisibile ? (c.rifiuto?.motivo ?? null) : null}
    />
  );
}

function Soundboard({
  v,
  stato,
  inviaSuono,
  rifiuto,
}: {
  v: VistaSuoni;
  stato: StatoConnessione;
  inviaSuono: InviaSuono;
  rifiuto: string | null;
}) {
  const [lampo, setLampo] = useState<string | null>(null);
  const inCorso = (nome: string) => v.inCorso.find((s) => s.nome === nome);

  // Un sottofondo in corso si ferma (sfumando); tutto il resto suona.
  const premi = (s: SuonoCatalogo) => {
    if (s.sottofondo && inCorso(s.nome)) {
      inviaSuono("ferma", { nome: s.nome });
      return;
    }
    inviaSuono("suona", { nome: s.nome });
    if (!s.sottofondo) {
      setLampo(s.nome);
      window.setTimeout(() => setLampo((x) => (x === s.nome ? null : x)), DURATA_LAMPO_MS);
    }
  };

  // Scorciatoie: in un ref, così il gestore vede sempre la vista corrente senza riagganciarsi.
  const tasti = useRef({ v, premi, inviaSuono });
  tasti.current = { v, premi, inviaSuono };
  useEffect(() => {
    const suTasto = (e: KeyboardEvent) => {
      if (e.ctrlKey || e.metaKey || e.altKey || e.repeat) return; // Ctrl+1/Ctrl+2 restano al browser
      if (e.target instanceof HTMLInputElement) return;
      const { v: vista, premi: p, inviaSuono: invia } = tasti.current;
      if (e.key === "Escape") {
        e.preventDefault();
        invia("fermaTutto");
        return;
      }
      const s = vista.catalogo.find((x) => x.tasto !== "" && x.tasto === e.key.toLowerCase());
      if (s) {
        e.preventDefault();
        p(s);
      }
    };
    window.addEventListener("keydown", suTasto);
    return () => window.removeEventListener("keydown", suTasto);
  }, []);

  const gruppi: [string, SuonoCatalogo[]][] = [];
  for (const s of v.catalogo) {
    const g = gruppi.find(([nome]) => nome === s.gruppo);
    if (g) g[1].push(s);
    else gruppi.push([s.gruppo, [s]]);
  }

  const scelta = v.uscite.find((u) => u.id === v.uscita);
  return (
    <div className="plancia plancia-suoni">
      <header className="barra">
        <span className="marchio">LA SCOSSA · SUONI</span>
        <Connessione stato={stato} />
        <span className="spazio" />
        <span className="stato">Suona su:</span>
        {(["serata", "duello"] as const).map((u) => (
          <button
            key={u}
            className={v.uscita === u ? "attivo" : undefined}
            onClick={() => inviaSuono("uscita", { uscita: u })}
          >
            {NOME_USCITA[u]}
          </button>
        ))}
        <Volume volume={v.volume} inviaSuono={inviaSuono} />
        <button className="pericolo" onClick={() => inviaSuono("fermaTutto")}>
          ■ Ferma tutto <small>Esc</small>
        </button>
      </header>
      <div className="messaggi">
        {rifiuto && <div className="messaggio-rifiuto">Non eseguito: {rifiuto}</div>}
        {scelta && scelta.collegati === 0 && (
          <div className="messaggio-pausa">
            Nessuno schermo {NOME_USCITA[v.uscita]} collegato: apri{" "}
            <a href={PAGINA_USCITA[v.uscita]} target="_blank" rel="noreferrer">
              {PAGINA_USCITA[v.uscita]}
            </a>{" "}
            sul proiettore
          </div>
        )}
        {scelta && scelta.sbloccati < scelta.collegati && (
          <div className="messaggio-pausa">
            Audio bloccato dal browser su {scelta.collegati - scelta.sbloccati} di {scelta.collegati} schermi{" "}
            {NOME_USCITA[v.uscita]}: fai un clic sullo schermo del pubblico
          </div>
        )}
      </div>
      <div className="contenuto contenuto-suoni">
        <main className="pannello">
          {v.catalogo.length === 0 ? (
            <p className="tenue">
              Nessun suono. Metti i file in <b>dati/suoni/</b> e una riga per suono in{" "}
              <b>dati/contenuti/suoni.csv</b> (nome;file;tipo;gruppo;volume;tasto), poi riavvia il server o apri una
              nuova partita.
            </p>
          ) : (
            gruppi.map(([gruppo, suoni]) => (
              <section key={gruppo}>
                <h3>{gruppo}</h3>
                <div className="griglia-suoni">
                  {suoni.map((s) => {
                    const corre = inCorso(s.nome);
                    const classi = ["suono", s.sottofondo ? "sottofondo" : "effetto"];
                    if (corre) classi.push("in-corso");
                    if (lampo === s.nome) classi.push("lampo");
                    return (
                      <button key={s.nome} className={classi.join(" ")} onClick={() => premi(s)}>
                        <span className="nome-suono">{s.nome}</span>
                        <span className="dettagli-suono">
                          {s.sottofondo
                            ? corre
                              ? `in corso su ${NOME_USCITA[corre.uscita]} · premi per fermare`
                              : "sottofondo in loop"
                            : "effetto"}
                        </span>
                        {s.tasto && <kbd>{s.tasto.toUpperCase()}</kbd>}
                      </button>
                    );
                  })}
                </div>
              </section>
            ))
          )}
        </main>
        <aside className="pannello">
          <h2>Schermi del pubblico</h2>
          {v.uscite.map((u) => (
            <p key={u.id} className={`uscita-audio${u.id === v.uscita ? " scelta" : ""}`}>
              <b>{NOME_USCITA[u.id]}</b>{" "}
              {u.collegati === 0
                ? "nessuno schermo collegato"
                : `${u.collegati} ${u.collegati === 1 ? "schermo" : "schermi"}, audio attivo su ${u.sbloccati}`}
            </p>
          ))}
          <p className="tenue" style={{ fontSize: "0.85em" }}>
            Per non dover cliccare sul proiettore: sul Mac della sala avvia con sala/avvia.command, che apre il
            pubblico in un Firefox con la riproduzione automatica consentita. In un altro Firefox: icona a sinistra
            dell'indirizzo, Riproduzione automatica, Consenti audio e video.
          </p>
          {v.server.avvisi.length > 0 && (
            <>
              <h3>Avvisi</h3>
              <ul className="avvisi">
                {v.server.avvisi.map((a) => (
                  <li key={a}>{a}</li>
                ))}
              </ul>
            </>
          )}
        </aside>
      </div>
      <footer className="piede">
        <span>{v.catalogo.length} suoni (contenuti/suoni.csv)</span>
        <a href="/pubblico" target="_blank" rel="noreferrer">
          Pubblico della serata
        </a>
        <a href="/pubblico-duello" target="_blank" rel="noreferrer">
          Pubblico del duello
        </a>
        <a href="/plancia">Plancia della serata</a>
        <a href="/plancia-duello">Plancia del duello</a>
      </footer>
    </div>
  );
}

// Il cursore segue la mano subito; al server va un valore ogni INTERVALLO_VOLUME_MS e l'ultimo al rilascio.
function Volume({
  volume,
  inviaSuono,
}: {
  volume: number;
  inviaSuono: InviaSuono;
}) {
  const [locale, setLocale] = useState<number | null>(null);
  const ultimoInvio = useRef(0);
  const invia = (valore: number) => {
    ultimoInvio.current = Date.now();
    inviaSuono("volume", { valore });
  };
  return (
    <label className="volume-suoni">
      Volume
      <input
        type="range"
        min={0}
        max={100}
        value={locale ?? volume}
        onChange={(e) => {
          const valore = Number(e.target.value);
          setLocale(valore);
          if (Date.now() - ultimoInvio.current > INTERVALLO_VOLUME_MS) invia(valore);
        }}
        onPointerUp={() => {
          if (locale !== null) invia(locale);
          setLocale(null);
        }}
        onKeyUp={() => {
          if (locale !== null) invia(locale);
          setLocale(null);
        }}
      />
      <span>{locale ?? volume}</span>
    </label>
  );
}

function Connessione({ stato }: { stato: StatoConnessione }) {
  return <span className={`connessione ${stato === "connesso" ? "connesso" : stato}`}>{stato}</span>;
}
