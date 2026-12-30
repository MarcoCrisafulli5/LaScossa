// Animazione della coppia della Ghigliottina sul pubblico (30/12). Solo presentazione, come la suspense
// (attesaEsito.ts): il server ha già deciso e registrato l'esito; l'animazione parte nel browser quando arriva la
// vista con l'esito, e una vista arrivata già giudicata (pagina ricaricata) non la ripete.
//
// Conferma: la parola non scelta esce a sinistra e intanto dura la suspense (passo 0); la scelta cade sul
// montepremi (1); all'urto la giusta diventa verde, rimbalza ed esce a sinistra, la sbagliata diventa rossa, taglia
// il montepremi ed esce in basso (2 e 3: al passo 3 il montepremi tagliato mostra la sua metà). Poi la parola
// giusta entra nella colonna.
// Rivela senza scelta: la sbagliata esce a sinistra e la giusta si illumina di verde (0), poi esce anche lei (1).
//
// La plancia usa lo stesso hook per tenere spenti "Prossima coppia" e "Rivela" finché l'animazione non finisce.

import { useEffect, useState } from "react";
import type { StatoOpzione } from "./protocollo";

export const USCITA_MS = 500; // la parola non scelta esce a sinistra (dentro la suspense)
export const CADUTA_MS = 600; // la scelta cade sul montepremi
export const URTO_MS = 400; // dall'urto al taglio: il montepremi mostra ancora il valore di prima
export const DOPO_URTO_MS = 700; // la parola esce di scena, il montepremi tagliato mostra la sua metà
export const RIVELA_VERDE_MS = 800; // rivela: la giusta resta verde a schermo
export const RIVELA_USCITA_MS = 500;

export interface AnimazioneCoppia {
  tipo: "conferma" | "rivela";
  scelta: number; // la parola scelta (conferma) o quella giusta (rivela)
  giusta: boolean; // conferma: la scelta era giusta
  passo: number;
}

/** Durata di ogni passo, in ordine. La suspense dura almeno quanto l'uscita della parola non scelta. */
export function passiAnimazione(tipo: AnimazioneCoppia["tipo"], attesaMs: number): number[] {
  return tipo === "conferma"
    ? [Math.max(attesaMs, USCITA_MS), CADUTA_MS, URTO_MS, DOPO_URTO_MS]
    : [RIVELA_VERDE_MS, RIVELA_USCITA_MS];
}

const giudicata = (s: StatoOpzione | undefined) => s === "giusta" || s === "sbagliata";

/**
 * L'animazione in corso della coppia in onda, o null. `chiave` identifica la coppia: se cambia, l'animazione si
 * azzera. Qualsiasi altro cambiamento delle parole (annulla, nuova selezione) la chiude.
 */
export function useAnimazioneCoppia(chiave: string, stati: StatoOpzione[], attesaMs: number): AnimazioneCoppia | null {
  const firma = stati.join(",");
  const [prec, setPrec] = useState({ chiave, firma, stati });
  const [anim, setAnim] = useState<AnimazioneCoppia | null>(null);

  // Deciso durante il render, come la suspense: un effetto lascerebbe un fotogramma con l'esito già colorato.
  if (prec.chiave !== chiave || prec.firma !== firma) {
    let nuova: AnimazioneCoppia | null = null;
    if (prec.chiave === chiave) {
      const scelta = stati.findIndex((s, k) => giudicata(s) && prec.stati[k] === "selezionata");
      if (scelta >= 0) {
        nuova = { tipo: "conferma", scelta, giusta: stati[scelta] === "giusta", passo: 0 };
      } else if (stati.includes("soluzione") && !prec.stati.includes("soluzione")) {
        nuova = { tipo: "rivela", scelta: stati.indexOf("soluzione"), giusta: true, passo: 0 };
      }
    }
    setPrec({ chiave, firma, stati });
    setAnim(nuova);
  }

  useEffect(() => {
    if (anim === null) return;
    const passi = passiAnimazione(anim.tipo, attesaMs);
    const t = setTimeout(
      () => setAnim((a) => (a === null ? null : a.passo + 1 < passi.length ? { ...a, passo: a.passo + 1 } : null)),
      passi[anim.passo],
    );
    return () => clearTimeout(t);
  }, [anim, attesaMs]);

  return anim;
}
