import { StrictMode } from "react";
import { createRoot } from "react-dom/client";
import "./stile.css";
import { Plancia } from "./plancia/Plancia";
import { Pubblico } from "./pubblico/Pubblico";
import { Debug } from "./debug/Debug";
import { PlanciaDuello } from "./plancia/PlanciaDuello";
import { PubblicoDuello } from "./pubblico/PubblicoDuello";

// Pagine dello stesso server, scelte dall'indirizzo: /plancia (default), /pubblico, /debug e, per i
// Duelli (partita a parte, 15/12), /plancia-duello e /pubblico-duello.
function Pagina() {
  const percorso = location.pathname;
  if (percorso.startsWith("/plancia-duello")) return <PlanciaDuello />;
  if (percorso.startsWith("/pubblico-duello")) return <PubblicoDuello />;
  if (percorso.startsWith("/pubblico")) return <Pubblico />;
  if (percorso.startsWith("/debug")) return <Debug />;
  return <Plancia />;
}

const radice = document.getElementById("app");
if (!radice) throw new Error("manca l'elemento #app");
createRoot(radice).render(
  <StrictMode>
    <Pagina />
  </StrictMode>,
);
