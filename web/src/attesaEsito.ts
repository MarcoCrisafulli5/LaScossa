// Suspense dell'esito (RC-06): quando il conduttore conferma, l'opzione passa da "selezionata"
// a "giusta" o "sbagliata". Per attesaEsitoMs (da config.json, per modalità) il pubblico la mostra
// ancora gialla e la plancia tiene bloccato il passaggio all'oggetto successivo.
//
// È solo presentazione: il server ha già deciso e registrato l'esito. Per questo il ritardo vive
// nel browser e non nella macchina a stati. Una vista arrivata già giudicata (pagina ricaricata,
// riconnessione) non fa attendere: l'esito si vede subito.

import { useEffect, useState } from "react";
import type { StatoOpzione } from "./protocollo";

const giudicata = (s: StatoOpzione | undefined) => s === "giusta" || s === "sbagliata";

/**
 * Restituisce l'indice dell'opzione appena giudicata finché dura l'attesa, altrimenti null.
 * `chiave` identifica la domanda: se cambia (nuovo oggetto), l'attesa si azzera.
 */
export function useAttesaEsito(chiave: string, stati: StatoOpzione[], attesaMs: number): number | null {
  // `stati` è rappresentato da `firma`: l'attesa si ricalcola solo se le opzioni cambiano davvero,
  // non a ogni vista (riquadro, turno, debug) che arriva durante l'attesa.
  const firma = stati.join(",");
  const [prec, setPrec] = useState({ chiave, firma, stati });
  const [inAttesa, setInAttesa] = useState<number | null>(null);

  // L'attesa si decide durante il render, non in un effetto: un effetto gira dopo che il DOM ha già
  // ricevuto la classe verde o rossa, e per un fotogramma l'esito comparirebbe (con transizioni,
  // tremolio, ⚡ e lama già partiti) prima di tornare giallo. Il setState durante il render fa
  // ridisegnare React subito, prima di toccare il DOM.
  if (prec.chiave !== chiave || prec.firma !== firma) {
    const i =
      prec.chiave === chiave && attesaMs > 0
        ? stati.findIndex((s, k) => giudicata(s) && prec.stati[k] === "selezionata")
        : -1;
    setPrec({ chiave, firma, stati });
    // Qualsiasi altro cambiamento delle opzioni (annulla, nuova selezione, rivela) chiude l'attesa.
    setInAttesa(i < 0 ? null : i);
  }

  useEffect(() => {
    if (inAttesa === null) return;
    const t = setTimeout(() => setInAttesa(null), attesaMs);
    return () => clearTimeout(t);
  }, [inAttesa, chiave, firma, attesaMs]);

  return inAttesa;
}
