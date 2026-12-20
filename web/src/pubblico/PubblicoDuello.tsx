// Schermo pubblico dei Duelli (/pubblico-duello, deciso il 15/12): una scheda a parte sul proiettore,
// a cui si passa quando il duello è pronto. Due lati (foto, nome, orologio a scalare), al centro la
// definizione e le caselle della parola. Riceve solo le lettere scoperte, mai la parola intera prima
// che sia chiusa (giusta, rivelata o duello finito).

import { useEffect, type CSSProperties } from "react";
import { suAudio, useAudioPubblico } from "../audio";
import { useConnessione } from "../connessione";
import { mancaOrologio, testoOrologio, useOraServer } from "../orologio";
import type { DuellanteVista, DuelloPubblico } from "../protocollo";

const DURATA_LAMPO_MS = 1200; // lampo rosso sul lato di chi ha sbagliato

export function PubblicoDuello() {
  const { vista, inviaStatoAudio } = useConnessione("pubblico-duello", { suAudio });
  useAudioPubblico(inviaStatoAudio);  // suoni della soundboard, se l'uscita scelta è il duello

  useEffect(() => {
    document.title = "La Scossa · Duello";
  }, []);

  // Prima della connessione e finché non ci sono i due duellanti: solo il logo (niente errori in sala).
  if (!vista || vista.stato === "SceltaDuellanti" || !vista.sinistra || !vista.destra) {
    return (
      <div className="pubblico">
        <div className="palco">
          <div className="logo">LA SCOSSA</div>
        </div>
      </div>
    );
  }
  return (
    <div className="pubblico">
      <div className="palco palco-duello">
        <Duello v={vista} sinistra={vista.sinistra} destra={vista.destra} />
      </div>
    </div>
  );
}

function Duello({ v, sinistra, destra }: { v: DuelloPubblico; sinistra: DuellanteVista; destra: DuellanteVista }) {
  const ora = useOraServer(v.stato === "ParolaInGioco");
  const e = v.ultimoEsito;
  const cambio = v.stato === "ParolaInGioco" && e !== null && e.tipo !== "sbagliata" && ora < e.t + v.cambioParolaMs;
  const lampo = e !== null && e.tipo === "sbagliata" && ora < e.t + DURATA_LAMPO_MS ? e.lato : -1;

  // Al centro definizione o esito; le caselle su una riga a tutta larghezza sotto, così anche una
  // parola lunga (o più parole) resta leggibile.
  let centro;
  let caselle = null;
  if (v.stato === "Pronti") {
    centro = <div className="duello-titolo">Duello</div>;
  } else if (cambio && e) {
    // La parola appena chiusa resta a schermo, intera e colorata; la nuova arriva finito il cambio.
    centro = <div className={`duello-esito ${e.tipo}`}>{e.tipo === "giusta" ? "Giusta!" : "Era…"}</div>;
    caselle = (
      <Caselle caselle={Array.from(e.parola).map((c) => ({ testo: c, lettera: /[\p{L}\p{N}]/u.test(c) }))} classe={e.tipo} />
    );
  } else {
    const fine = v.stato === "Finito" || v.stato === "ParoleFinite";
    centro = (
      <>
        <div className="riquadro-domanda definizione-pubblico">{v.definizione}</div>
        {v.stato === "ParoleFinite" && <div className="duello-esito">Fine del duello</div>}
      </>
    );
    caselle = <Caselle caselle={v.caselle} classe={fine ? "rivelata" : ""} />;
  }

  return (
    <div className="duello-pubblico">
      <Lato d={sinistra} lato={0} v={v} ora={ora} lampo={lampo === 0} />
      <div className="duello-centro">{centro}</div>
      <Lato d={destra} lato={1} v={v} ora={ora} lampo={lampo === 1} />
      <div className="duello-parola">{caselle}</div>
    </div>
  );
}

function Lato(props: { d: DuellanteVista; lato: number; v: DuelloPubblico; ora: number; lampo: boolean }) {
  const { d, lato, v, ora, lampo } = props;
  const palla = v.palla === lato && v.stato === "ParolaInGioco";
  const vince = v.stato === "Finito" && v.vincitore === lato;
  const perde = v.stato === "Finito" && v.vincitore !== lato;
  const ms = mancaOrologio(d.orologio, ora);
  const frazione = d.orologio.durataMs > 0 ? ms / d.orologio.durataMs : 0;
  const classi = ["lato-duello", palla && "palla", vince && "vince", perde && "perde", lampo && "lampo-sbagliata"];
  return (
    <div className={classi.filter(Boolean).join(" ")}>
      <Foto d={d} />
      <div className="nome-duello">{d.nome}</div>
      <div className={`orologio-duello${palla && v.pausa ? " pausa" : ""}${palla && ms <= 10000 ? " finale" : ""}`}>
        {palla && v.pausa ? "❚❚ " : ""}
        {testoOrologio(ms)}
      </div>
      <div className="barra-duello">
        <div className="barra-duello-pieno" style={{ width: `${frazione * 100}%` }} />
      </div>
      {vince && <div className="vince-duello">Vince!</div>}
    </div>
  );
}

function Foto({ d }: { d: DuellanteVista }) {
  if (d.foto) return <img className="foto-duello" src={`/foto/${encodeURIComponent(d.foto)}`} alt="" />;
  const iniziali = d.nome
    .split(/\s+/)
    .filter(Boolean)
    .slice(0, 2)
    .map((p) => Array.from(p)[0]?.toUpperCase() ?? "")
    .join("");
  return <div className="foto-duello iniziali">{iniziali}</div>;
}

function Caselle({ caselle, classe }: { caselle: { testo: string; lettera: boolean }[]; classe: string }) {
  // --lettere: con parole lunghe le caselle si stringono invece di andare a capo.
  const stile = { "--lettere": Math.max(1, caselle.length) } as CSSProperties;
  return (
    <div className={`caselle-duello ${classe}`} style={stile}>
      {caselle.map((c, i) =>
        c.lettera ? (
          <span key={i} className={`casella-duello${c.testo ? " scoperta" : ""}`}>
            {c.testo}
          </span>
        ) : (
          <span key={i} className="segno-duello">
            {c.testo}
          </span>
        ),
      )}
    </div>
  );
}
