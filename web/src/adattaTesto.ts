// Testo che si adatta al suo riquadro (29/12): i riquadri del pubblico hanno una misura fissa, ed è il testo a
// rimpicciolire quando non ci sta. Solo misure del browser, nessuna regola di gioco.

import { useLayoutEffect, useRef } from "react";

const PASSO_CQW = 0.1;

/**
 * Scrive in `font-size` sul contenitore (in cqw del palco) la misura più grande, tra `massimoCqw` e
 * `minimoCqw`, con cui ogni `.testo-adattato` dentro il contenitore sta nel riquadro che lo contiene, senza
 * uscire né in larghezza né in altezza. I testi ereditano la misura: più riquadri nello stesso contenitore
 * hanno quindi tutti lo stesso carattere (le alternative della Scossa). Si rifà quando cambia `chiave` (il
 * testo) o la misura del contenitore.
 */
export function useAdattaTesto<T extends HTMLElement>(chiave: string, massimoCqw: number, minimoCqw: number) {
  const ref = useRef<T>(null);
  useLayoutEffect(() => {
    const contenitore = ref.current;
    if (!contenitore) return;
    const adatta = () => {
      const testi = Array.from(contenitore.querySelectorAll<HTMLElement>(".testo-adattato"));
      let misura = massimoCqw;
      for (;;) {
        contenitore.style.fontSize = `${misura.toFixed(2)}cqw`;
        if (misura <= minimoCqw || testi.every(staNelRiquadro)) break;
        misura = Math.max(minimoCqw, misura - PASSO_CQW);
      }
    };
    adatta();
    // Il font del palco può arrivare dopo la prima misura, ed è più largo di quello di riserva: si rimisura.
    let attivo = true;
    void document.fonts.ready.then(() => {
      if (attivo) adatta();
    });
    const osservatore = new ResizeObserver(adatta);
    osservatore.observe(contenitore);
    return () => {
      attivo = false;
      osservatore.disconnect();
    };
  }, [chiave, massimoCqw, minimoCqw]);
  return ref;
}

function staNelRiquadro(testo: HTMLElement): boolean {
  const riquadro = testo.parentElement;
  if (!riquadro) return true;
  const stile = getComputedStyle(riquadro);
  const altezza = riquadro.clientHeight - parseFloat(stile.paddingTop) - parseFloat(stile.paddingBottom);
  return testo.scrollWidth <= testo.clientWidth + 1 && testo.offsetHeight <= altezza + 1;
}
