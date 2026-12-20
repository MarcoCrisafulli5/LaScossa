// Regole della modalità (20/12): un pulsante piccolo in plancia apre un banner con le regole scritte in
// dati/contenuti/regole.md. Solo per i conduttori: il pubblico non le vede e non passano da eventi o registro.

import { useState } from "react";

// Chiavi delle sezioni di regole.md, nell'ordine degli id delle modalità (come chiave_modalita nel server).
const CHIAVI = ["estas", "esa", "date", "lascossa", "triello", "centos", "ghigliottina", "duelli"];

export function Regole({ regole, id, nome }: { regole: string[]; id: number; nome: string }) {
  const [aperte, setAperte] = useState(false);
  // Cambiando modalità il banner si richiude da solo.
  const [perId, setPerId] = useState(id);
  if (perId !== id) {
    setPerId(id);
    setAperte(false);
  }
  const testo = regole[id] ?? "";
  return (
    <>
      <button className={`regole-pulsante${aperte ? " attivo" : ""}`} onClick={() => setAperte(!aperte)}>
        {aperte ? "Chiudi regole" : "Regole"}
      </button>
      {aperte && (
        <div className="banner-regole" role="note" aria-label={`Regole di ${nome}`}>
          <div className="banner-regole-titolo">Regole · {nome}</div>
          {testo ? (
            <div className="banner-regole-testo">{testo}</div>
          ) : (
            <p className="tenue" style={{ margin: 0 }}>
              Regole non ancora scritte: aggiungile in <code>dati/contenuti/regole.md</code> nella sezione{" "}
              <code>## {CHIAVI[id] ?? "?"}</code>, poi fai una nuova partita.
            </p>
          )}
        </div>
      )}
    </>
  );
}
