// Prova end-to-end del protocollo: una plancia e un pubblico veri via WebSocket contro un server
// avviato su una partita NUOVA (Lobby) con i dati di esempio di dati/.
//
//   ./lascossa-server --dati <copia di dati/> --web web/dist --porta 8099 --nuova
//   node server/test/e2e.mjs [porta]
//
// Usa una copia di dati/: la prova scrive un registro in <dati>/partite/.
// Richiede Node 22 o successivo (WebSocket e fetch globali).

const PORTA = process.argv[2] ?? "8099";
const WS = `ws://127.0.0.1:${PORTA}/ws`;
const HTTP = `http://127.0.0.1:${PORTA}`;
const attendi = (ms) => new Promise((r) => setTimeout(r, ms));

function client(ruolo) {
  const ws = new WebSocket(WS);
  const c = { ws, ricevuti: [], vista: null };
  ws.onmessage = (e) => {
    const m = JSON.parse(e.data);
    c.ricevuti.push(m);
    if (m.vista) c.vista = m.vista;
  };
  return new Promise((ok, ko) => {
    ws.onerror = () => ko(new Error(`server non raggiungibile su ${WS}`));
    ws.onopen = () => {
      ws.send(JSON.stringify({ tipo: "hello", ruolo }));
      ok(c);
    };
  });
}

let n = 0;
async function invia(p, evento, arg = -1, testo = "") {
  const id = "e2e-" + ++n;
  const prima = p.ricevuti.length;
  const t0 = performance.now();
  p.ws.send(JSON.stringify({ tipo: "event", id, evento, arg, testo }));
  while (!p.ricevuti.slice(prima).some((m) => m.id === id)) await attendi(5);
  const esito = p.ricevuti.slice(prima).find((m) => m.id === id);
  await attendi(30); // lascia arrivare gli update
  return { ...esito, ms: performance.now() - t0 };
}

const fallimenti = [];
const verifica = (cond, msg) => {
  console.log((cond ? "OK   " : "FAIL ") + msg);
  if (!cond) fallimenti.push(msg);
};

const plancia = await client("plancia");
const pubblico = await client("pubblico");
await attendi(200);
verifica(plancia.vista?.statoSerata === "Lobby", "snapshot plancia: Lobby (avviare il server con --nuova)");
verifica(pubblico.vista?.modalita === null, "pubblico: schermata di attesa");

let r = await invia(plancia, "AVVIA_SERATA");
verifica(r.tipo === "ack" && r.ms < 500, `AVVIA_SERATA ack in ${r.ms.toFixed(1)} ms (requisito RC-01: < 500 ms)`);
r = await invia(plancia, "SCEGLI_MODALITA", 7);  // Duelli: partita a parte, non una modalità della serata
verifica(r.tipo === "reject" && r.motivo.includes("plancia del duello"), `Duelli non si scelgono dalla serata: "${r.motivo}"`);
await invia(plancia, "SCEGLI_MODALITA", 0);
const cat = plancia.vista.estas.categorie.length - 1;
await invia(plancia, "SCEGLI_CATEGORIA", cat);
const inArrivo = plancia.vista.estas.anteprima;
verifica(
  pubblico.vista.estas.stato === "AttesaOggetto" && pubblico.vista.estas.oggetto === "" && pubblico.vista.estas.categoria !== "",
  "attesa: il pubblico vede solo la categoria",
);
verifica(typeof inArrivo === "string" && !JSON.stringify(pubblico.ricevuti).includes(`"${inArrivo}"`),
  `attesa: "${inArrivo}" è in anteprima in plancia ma non arriva al pubblico`);
await invia(plancia, "MOSTRA_DOMANDA");
const oggetto = plancia.vista.estas.oggetto;
const giusta = plancia.vista.estas.oggettoAppartiene ? 0 : 1;
const sbagliata = 1 - giusta;
verifica(typeof oggetto === "string" && pubblico.vista.estas.oggetto === oggetto, `pubblico vede l'oggetto "${oggetto}"`);
verifica(!JSON.stringify(pubblico.ricevuti).match(/appartiene|corretta/), "pubblico: nessun campo con la soluzione");
verifica(Number.isInteger(pubblico.vista.estas.attesaEsitoMs) &&
         pubblico.vista.estas.attesaEsitoMs === plancia.vista.estas.attesaEsitoMs,
  `attesa dell'esito da config uguale su plancia e pubblico (${pubblico.vista.estas.attesaEsitoMs} ms)`);
verifica((await invia(plancia, "PASSA_TURNO")).tipo === "reject", "Estas: il turno lo gestiscono i conduttori");

await invia(plancia, "SELEZIONA", sbagliata);
verifica(pubblico.vista.estas.opzioni[sbagliata].stato === "selezionata", "selezione in giallo");
await invia(plancia, "CONFERMA");
verifica(pubblico.vista.estas.opzioni[sbagliata].stato === "sbagliata", "risposta sbagliata in rosso");
verifica(pubblico.vista.estas.opzioni[giusta].stato === "neutra", "la giusta resta nascosta");
await invia(plancia, "ANNULLA");
verifica(pubblico.vista.estas.opzioni[sbagliata].stato === "selezionata", "annulla: torna giallo");
await invia(plancia, "ANNULLA");
await invia(plancia, "SELEZIONA", giusta);
await invia(plancia, "CONFERMA");
verifica(pubblico.vista.estas.opzioni[giusta].stato === "giusta", "risposta giusta in verde");
const dopoEstas = plancia.vista.estas.anteprima;
verifica(typeof dopoEstas === "string" && !JSON.stringify(pubblico.ricevuti).includes(`"${dopoEstas}"`),
  `oggetto in gioco: la plancia vede già il prossimo ("${dopoEstas}"), il pubblico no`);
await invia(plancia, "PROSSIMA_DOMANDA");
verifica(pubblico.vista.estas.stato === "OggettoInGioco" && pubblico.vista.estas.oggetto === dopoEstas &&
         pubblico.vista.estas.opzioni.every((o) => o.stato === "neutra"),
  "prossimo oggetto: subito in onda, senza tornare alla sola categoria");
await invia(plancia, "RIVELA");
verifica(pubblico.vista.estas.opzioni.some((o) => o.stato === "soluzione"), "rivela mostra la soluzione");

await invia(plancia, "AGGIORNA_RIQUADRO", -1, "Anna 1000 – Bruno 500");
await invia(plancia, "MOSTRA_RIQUADRO");
verifica(pubblico.vista.riquadro.visibile && pubblico.vista.riquadro.testo.includes("Anna"), "riquadro punteggio");
await invia(plancia, "BLACKOUT_ON");
verifica(pubblico.vista.blackout, "blackout");
await invia(plancia, "BLACKOUT_OFF");
await invia(plancia, "PAUSA_GENERALE");
r = await invia(plancia, "PROSSIMA_DOMANDA");
verifica(r.tipo === "reject", `in pausa gli eventi di gioco sono rifiutati: "${r.motivo}"`);
await invia(plancia, "RIPRENDI_GENERALE");
r = await invia(plancia, "NUOVA_PARTITA");
verifica(r.tipo === "reject", "nuova partita rifiutata durante il gioco");

// --- ESA: indizi e timer di gioco del server; la frase al pubblico solo dopo
await invia(plancia, "FINE_MODALITA");
r = await invia(plancia, "SCEGLI_MODALITA", 1);
verifica(r.tipo === "ack" && pubblico.vista.esa?.stato === "AttesaFrase", "ESA: in attesa il pubblico vede solo il titolo");
const soluzioneEsa = plancia.vista.esa.anteprima.soluzione;
verifica(pubblico.vista.esa.indizi.length === 0, "ESA: in attesa nessun indizio al pubblico");
verifica(pubblico.vista.esa.definizione === plancia.vista.esa.anteprima.definizione && pubblico.vista.esa.frase === "",
  `ESA: in attesa la definizione è già sul pubblico, la frase no ("${pubblico.vista.esa.definizione}")`);
r = await invia(plancia, "MOSTRA_DOMANDA");
const t = pubblico.vista.esa.timer;
const oraMostra = pubblico.ricevuti.at(-1).oraServer;
verifica(pubblico.vista.esa.indizi.length === 3 && t.stato === "corre", "ESA: tre indizi e timer che corre");
verifica(t.scadenzaMs - oraMostra === t.totaleMs && t.totaleMs - t.durataMs === 3 * pubblico.vista.esa.letturaIndizioMs,
  `ESA: il conto alla rovescia (${t.durataMs / 1000} s) parte dopo i 3 indizi`);
verifica(!JSON.stringify(pubblico.ricevuti).includes(soluzioneEsa), "ESA: la frase non arriva al pubblico prima del tempo");
r = await invia(plancia, "TIMER_SCADUTO");
verifica(r.tipo === "reject", `ESA: la plancia non può far scadere il timer: "${r.motivo}"`);
r = await invia(plancia, "CONFERMA_SBAGLIATA");
verifica(r.tipo === "reject", "ESA: una risposta sbagliata non chiude la frase");
await invia(plancia, "PAUSA_GENERALE");
verifica(pubblico.vista.esa.timer.stato === "pausa", "ESA: la pausa generale ferma il timer");
await invia(plancia, "RIPRENDI_GENERALE");
await invia(plancia, "RIVELA");
verifica(pubblico.vista.esa.frase === soluzioneEsa && pubblico.vista.esa.timer.stato === "fermo",
  "ESA: rivela mostra la frase e ferma il timer");

// --- Date: anni del round, l'anno sbagliato resta rosso, si va avanti solo con quello giusto
await invia(plancia, "FINE_MODALITA");
r = await invia(plancia, "SCEGLI_MODALITA", 2);
verifica(r.tipo === "ack" && pubblico.vista.date?.stato === "SceltaRound", "Date: si sceglie il round");
r = await invia(plancia, "SCEGLI_CATEGORIA", 0);
const oraRound = pubblico.ricevuti.at(-1).oraServer;
const anteprimaDate = plancia.vista.date.anteprima;
verifica(pubblico.vista.date.anni.length === 4 && pubblico.vista.date.domanda === "" &&
         Math.abs(pubblico.vista.date.aperturaRoundMs - oraRound) < 1000,
  "Date: in attesa il pubblico vede i 4 anni (compaiono dall'apertura del round), senza domanda");
verifica(!JSON.stringify(pubblico.ricevuti).includes(anteprimaDate.testo), "Date: la domanda in arrivo resta in plancia");
await invia(plancia, "MOSTRA_DOMANDA");
const giustoDate = plancia.vista.date.anni.findIndex((a) => a.corretta);
const sbagliatoDate = (giustoDate + 1) % 4;
verifica(pubblico.vista.date.domanda === anteprimaDate.testo && !JSON.stringify(pubblico.vista.date).match(/corrett/),
  "Date: domanda al pubblico, senza l'anno giusto");
await invia(plancia, "SELEZIONA", sbagliatoDate);
await invia(plancia, "CONFERMA");
verifica(pubblico.vista.date.anni[sbagliatoDate].stato === "sbagliata", "Date: anno sbagliato in rosso");
r = await invia(plancia, "PROSSIMA_DOMANDA");
verifica(r.tipo === "reject", `Date: niente domanda nuova prima della risposta giusta: "${r.motivo}"`);
r = await invia(plancia, "PASSA_TURNO");
verifica(r.tipo === "reject", "Date: il turno lo gestiscono i conduttori");
await invia(plancia, "SELEZIONA", giustoDate);
await invia(plancia, "CONFERMA");
verifica(pubblico.vista.date.anni[giustoDate].stato === "giusta" &&
         pubblico.vista.date.anni[sbagliatoDate].stato === "sbagliata", "Date: giusto in verde, il rosso resta");
r = await invia(plancia, "PROSSIMA_DOMANDA");
verifica(r.tipo === "ack" && pubblico.vista.date.anni.every((a) => a.stato === "neutra"),
  "Date: domanda successiva con gli anni di nuovo neutri");

// --- La Scossa: 9 alternative, una sola sbagliata; le giuste restano verdi, la scossa chiude il round
await invia(plancia, "FINE_MODALITA");
r = await invia(plancia, "SCEGLI_MODALITA", 3);
verifica(r.tipo === "ack" && pubblico.vista.lascossa?.stato === "SceltaRound", "La Scossa: si sceglie il round");
r = await invia(plancia, "PROSSIMA_DOMANDA");
const roundScossa = plancia.vista.lascossa;
verifica(r.tipo === "ack" && roundScossa.stato === "AttesaRound" && roundScossa.scossa >= 0,
  "La Scossa: \"Primo round\" apre il primo, la plancia vede la scossa");
verifica(pubblico.vista.lascossa.domanda === roundScossa.domanda && pubblico.vista.lascossa.alternative.length === 0,
  "La Scossa: in attesa il pubblico vede solo la domanda");
const oraAlternative = Date.now();
await invia(plancia, "MOSTRA_DOMANDA");
const scossa = plancia.vista.lascossa.scossa;
const giuste = [0, 1, 2, 3, 4, 5, 6, 7, 8].filter((i) => i !== scossa);
verifica(pubblico.vista.lascossa.alternative.length === 9 &&
         Math.abs(pubblico.vista.lascossa.aperturaMs - oraAlternative) < 1000 &&
         !JSON.stringify(pubblico.vista.lascossa).match(/corrett|"scossa"|sbagliata|soluzione/),
  "La Scossa: 9 alternative al pubblico, senza la scossa");
await invia(plancia, "SELEZIONA", giuste[0]);
await invia(plancia, "CONFERMA");
verifica(pubblico.vista.lascossa.alternative[giuste[0]].stato === "giusta" && pubblico.vista.lascossa.statoRound === "Aperto",
  "La Scossa: giusta in verde, il round continua");
r = await invia(plancia, "PROSSIMA_DOMANDA");
verifica(r.tipo === "reject", `La Scossa: niente round nuovo a round aperto: "${r.motivo}"`);
r = await invia(plancia, "SELEZIONA", giuste[0]);
verifica(r.tipo === "reject", "La Scossa: un'alternativa verde non si sceglie più");
await invia(plancia, "SELEZIONA", scossa);
await invia(plancia, "CONFERMA");
verifica(pubblico.vista.lascossa.alternative[scossa].stato === "sbagliata" && pubblico.vista.lascossa.statoRound === "Scossa",
  "La Scossa: la scossa in rosso chiude il round");
r = await invia(plancia, "PROSSIMA_DOMANDA");
verifica(r.tipo === "ack" && plancia.vista.lascossa.roundCorrente === 1 && pubblico.vista.lascossa.alternative.length === 0,
  "La Scossa: prossimo round, di nuovo solo la domanda");

// --- Triello: materia e valore prima della domanda, l'errore resta rosso, la giusta chiude la materia
await invia(plancia, "FINE_MODALITA");
r = await invia(plancia, "SCEGLI_MODALITA", 4);
verifica(r.tipo === "ack" && pubblico.vista.triello?.stato === "SceltaMateria" && pubblico.vista.triello.materie.length > 0,
  "Triello: il pubblico vede l'elenco delle materie");
r = await invia(plancia, "SCEGLI_CATEGORIA", 0);
const anteprimaTriello = plancia.vista.triello.anteprima;
verifica(r.tipo === "ack" && anteprimaTriello && anteprimaTriello.alternative.some((a) => a.corretta),
  "Triello: la plancia vede domanda, valore e risposta in arrivo");
verifica(pubblico.vista.triello.materia === plancia.vista.triello.materie[0].nome && pubblico.vista.triello.domanda === null &&
         JSON.stringify(pubblico.vista.triello.valore) === JSON.stringify(anteprimaTriello.valore) &&
         !JSON.stringify(pubblico.vista).includes(anteprimaTriello.testo),
  "Triello: in attesa il pubblico vede la materia e il valore, non la domanda");
await invia(plancia, "MOSTRA_DOMANDA");
const giustaTriello = plancia.vista.triello.domanda.alternative.findIndex((a) => a.corretta);
const sbagliataTriello = (giustaTriello + 1) % 4;
verifica(pubblico.vista.triello.domanda?.alternative.length === 4 &&
         JSON.stringify(pubblico.vista.triello.valore) === JSON.stringify(anteprimaTriello.valore) &&
         !JSON.stringify(pubblico.vista.triello).match(/corrett|giusta|soluzione/),
  "Triello: in onda domanda, 4 alternative e valore, senza la risposta giusta");
await invia(plancia, "SELEZIONA", sbagliataTriello);
await invia(plancia, "CONFERMA");
verifica(pubblico.vista.triello.domanda.alternative[sbagliataTriello].stato === "sbagliata" &&
         pubblico.vista.triello.stato === "DomandaInGioco",
  "Triello: la sbagliata resta rossa e la domanda resta aperta");
r = await invia(plancia, "PROSSIMA_DOMANDA");
verifica(r.tipo === "reject", `Triello: niente materia nuova a domanda aperta: "${r.motivo}"`);
await invia(plancia, "SELEZIONA", giustaTriello);
await invia(plancia, "CONFERMA");
verifica(pubblico.vista.triello.domanda.alternative[giustaTriello].stato === "giusta" &&
         pubblico.vista.triello.stato === "MateriaChiusa" && plancia.vista.triello.materie[0].vinta,
  "Triello: la giusta in verde chiude la materia");
r = await invia(plancia, "MOSTRA_ELENCO");
verifica(r.tipo === "ack" && pubblico.vista.triello.stato === "SceltaMateria" && pubblico.vista.triello.materie[0].chiusa,
  "Triello: tra una materia e l'altra il pubblico rivede l'elenco, con la materia giocata chiusa");
r = await invia(plancia, "PROSSIMA_DOMANDA");
verifica(r.tipo === "ack" && plancia.vista.triello.materiaCorrente === 1 && pubblico.vista.triello.domanda === null,
  "Triello: prossima materia, di nuovo a scatola chiusa");

// --- Centos: manche che corre, 5 s avviati dalla plancia, la risposta e la domanda successiva mai al pubblico
await invia(plancia, "FINE_MODALITA");
r = await invia(plancia, "SCEGLI_MODALITA", 5);
verifica(r.tipo === "ack" && pubblico.vista.centos?.stato === "Pronta" && pubblico.vista.centos.domanda === null,
  "Centos: prima dell'avvio il pubblico vede solo il titolo");
const primaCentos = plancia.vista.centos.anteprima;
verifica(primaCentos && !JSON.stringify(pubblico.vista).includes(primaCentos.testo),
  "Centos: la prima domanda è in anteprima in plancia ma non sul pubblico");
r = await invia(plancia, "MOSTRA_DOMANDA");
const inOnda = plancia.vista.centos.domanda;
const dopo = plancia.vista.centos.anteprima;
verifica(r.tipo === "ack" && pubblico.vista.centos.domanda === inOnda.testo &&
         pubblico.vista.centos.timerManche.stato === "corre" && pubblico.vista.centos.timerTentativo.stato === "spento",
  "Centos: domanda in onda, manche che corre, 5 s pieni e fermi");
const manche = pubblico.vista.centos.timerManche;
verifica(manche.totaleMs - manche.durataMs === 1500,
  `Centos: i ${manche.durataMs / 1000} s partono 1,5 s dopo la domanda (centos.ritardoAvvioMs)`);
verifica(!JSON.stringify(pubblico.vista).match(/risposta|anteprima/) &&
         (inOnda.risposta === "" || !JSON.stringify(pubblico.vista).includes(inOnda.risposta)) &&
         (!dopo || !JSON.stringify(pubblico.vista).includes(dopo.testo)),
  "Centos: il pubblico non riceve né la risposta né la domanda successiva");
r = await invia(plancia, "AVVIA_TIMER");
verifica(r.tipo === "ack" && pubblico.vista.centos.timerTentativo.stato === "corre" && pubblico.vista.centos.avvii === 1,
  "Centos: i 5 s partono dalla plancia");
const attesaTentativo = pubblico.vista.centos.tentativoMs + 2000;
const t0Centos = performance.now();
while (pubblico.vista.centos.timerTentativo.stato !== "scaduto" && performance.now() - t0Centos < attesaTentativo) {
  await attendi(50);
}
verifica(pubblico.vista.centos.timerTentativo.stato === "scaduto" && pubblico.vista.centos.domanda === inOnda.testo,
  `Centos: il server fa scadere i 5 s (${(performance.now() - t0Centos).toFixed(0)} ms) e la domanda resta`);
verifica((await invia(plancia, "AVVIA_TIMER")).tipo === "ack" && pubblico.vista.centos.avvii === 2,
  "Centos: i 5 s ripartono per il secondo concorrente");
r = await invia(plancia, "AVVIA_TIMER");
verifica(r.tipo === "reject", `Centos: un terzo avvio è rifiutato: "${r.motivo}"`);
verifica((await invia(plancia, "CONFERMA_GIUSTA")).tipo === "reject", "Centos: il giudizio lo danno i conduttori");
await invia(plancia, "PAUSA_GENERALE");
verifica(pubblico.vista.centos.timerManche.stato === "pausa" && pubblico.vista.centos.timerTentativo.stato === "pausa",
  "Centos: la pausa congela i due timer");
verifica((await invia(plancia, "PROSSIMA_DOMANDA")).tipo === "reject", "Centos: in pausa niente domanda nuova");
await invia(plancia, "RIPRENDI_GENERALE");
r = await invia(plancia, "PROSSIMA_DOMANDA");
verifica(r.tipo === "ack" && pubblico.vista.centos.domanda === dopo?.testo &&
         pubblico.vista.centos.timerTentativo.stato === "spento" && pubblico.vista.centos.avvii === 0 &&
         pubblico.vista.centos.timerManche.stato === "corre",
  "Centos: prossima domanda con i 5 s di nuovo pieni, la manche continua");
await invia(plancia, "AVVIA_TIMER");
r = await invia(plancia, "PAUSA_TIMER");
verifica(r.tipo === "ack" && !pubblico.vista.pausa && pubblico.vista.centos.timerManche.stato === "pausa" &&
         pubblico.vista.centos.timerTentativo.stato === "pausa",
  "Centos: la pausa dei timer congela manche e 5 s senza pausa generale");
const primaDellaPausa = pubblico.vista.centos.domanda;
r = await invia(plancia, "PROSSIMA_DOMANDA");
verifica(r.tipo === "ack" && pubblico.vista.centos.domanda !== primaDellaPausa && pubblico.vista.centos.timerManche.stato === "pausa",
  "Centos: in pausa dei timer si cambia domanda e il pubblico la vede subito");
verifica((await invia(plancia, "AVVIA_TIMER")).tipo === "reject", "Centos: in pausa dei timer i 5 s non partono");
r = await invia(plancia, "RIPRENDI_TIMER");
verifica(r.tipo === "ack" && pubblico.vista.centos.timerManche.stato === "corre", "Centos: Riprendi timer fa ripartire la manche");

// --- Ghigliottina: coppie, colonna delle parole, timer dal server e parola finale solo con Rivela.
// Per vedere la scadenza nella prova, ghigliottina.timerSec corto nella copia di dati/ (con 120 s si rivela prima).
await invia(plancia, "FINE_MODALITA");
r = await invia(plancia, "SCEGLI_MODALITA", 6);
verifica(r.tipo === "ack" && pubblico.vista.ghigliottina?.stato === "SceltaRound", "Ghigliottina: scelta del round");
r = await invia(plancia, "PROSSIMA_DOMANDA");
const roundG = plancia.vista.ghigliottina;
const finale = roundG.parolaFinale;
verifica(r.tipo === "ack" && pubblico.vista.ghigliottina.stato === "AttesaRound" &&
         pubblico.vista.ghigliottina.numeroCoppie === roundG.coppie.length && pubblico.vista.ghigliottina.coppia.length === 0,
  "Ghigliottina: in attesa il pubblico vede solo le caselle vuote");
const senzaFinale = () => !JSON.stringify(pubblico.vista).includes(finale) && pubblico.vista.ghigliottina.parolaFinale === null;
verifica(finale && senzaFinale() && !JSON.stringify(pubblico.vista).includes(roundG.coppie[0].parole[0].etichetta),
  "Ghigliottina: né la parola finale né le coppie arrivano al pubblico prima della messa in onda");
r = await invia(plancia, "IMPOSTA_MONTEPREMI", 25000);
verifica(r.tipo === "ack" && pubblico.vista.ghigliottina.montepremi === 25000 && plancia.vista.ghigliottina.montepremi === 25000,
  "Ghigliottina: il montepremi scritto in plancia arriva al pubblico");
await invia(plancia, "MOSTRA_DOMANDA");
verifica(pubblico.vista.ghigliottina.coppia.length === 2 && !JSON.stringify(pubblico.vista).includes('"corretta"') && senzaFinale(),
  "Ghigliottina: la coppia in onda senza dire quale parola è giusta");
const giustaG = roundG.coppie[0].parole.findIndex((p) => p.corretta);
await invia(plancia, "SELEZIONA", 1 - giustaG);
await invia(plancia, "CONFERMA");
verifica(pubblico.vista.ghigliottina.montepremi === 12500 && pubblico.vista.ghigliottina.montepremiPrima === 25000,
  "Ghigliottina: la parola sbagliata dimezza il montepremi (il valore di prima resta per il taglio)");
verifica(pubblico.vista.ghigliottina.coppia[1 - giustaG].stato === "sbagliata" &&
         pubblico.vista.ghigliottina.coppia[giustaG].stato === "soluzione" &&
         pubblico.vista.ghigliottina.parole[0]?.etichetta === roundG.coppie[0].parole[giustaG].etichetta,
  "Ghigliottina: sbagliata rossa, la giusta si rivela e va nella colonna");
for (let i = 1; i < roundG.coppie.length; i++) {
  await invia(plancia, "PROSSIMA_DOMANDA");
  await invia(plancia, "RIVELA");
}
r = await invia(plancia, "PROSSIMA_DOMANDA");
verifica(r.tipo === "ack" && pubblico.vista.ghigliottina.stato === "ParoleComplete" &&
         pubblico.vista.ghigliottina.parole.length === roundG.coppie.length && senzaFinale(),
  "Ghigliottina: tutte le parole nella colonna, timer pieno e fermo");
verifica((await invia(plancia, "RIVELA")).tipo === "reject", "Ghigliottina: la parola finale non si rivela prima del timer");
r = await invia(plancia, "AVVIA_TIMER");
verifica(r.tipo === "ack" && pubblico.vista.ghigliottina.timer.stato === "corre", "Ghigliottina: il timer parte dalla plancia");
verifica((await invia(plancia, "AVVIA_TIMER")).tipo === "reject", "Ghigliottina: il timer si avvia una volta sola");
const timerG = pubblico.vista.ghigliottina.timerMs;
if (timerG <= 15000) {
  const t0G = performance.now();
  while (pubblico.vista.ghigliottina.stato !== "TempoScaduto" && performance.now() - t0G < timerG + 2000) await attendi(50);
  verifica(pubblico.vista.ghigliottina.stato === "TempoScaduto" && senzaFinale(),
    `Ghigliottina: il server fa scadere il timer (${(performance.now() - t0G).toFixed(0)} ms), la parola finale resta nascosta`);
} else {
  console.log(`(timer di ${timerG / 1000} s: scadenza non provata, si rivela prima)`);
}
r = await invia(plancia, "RIVELA");
verifica(r.tipo === "ack" && pubblico.vista.ghigliottina.stato === "Rivelata" && pubblico.vista.ghigliottina.parolaFinale === finale,
  "Ghigliottina: Rivela la parola finale");

// --- Duelli (15/12): partita a parte con plancia e pubblico propri; la serata resta dov'era.
const planciaD = await client("plancia-duello");
const pubblicoD = await client("pubblico-duello");
await attendi(200);
const registroSerata = plancia.vista.debug.lunghezzaRegistro;
verifica(planciaD.vista?.stato === "SceltaDuellanti" && pubblicoD.vista?.stato === "SceltaDuellanti",
  "Duelli: plancia e pubblico del duello collegati, in scelta dei duellanti");
await invia(planciaD, "SCEGLI_CATEGORIA", 0);
r = await invia(planciaD, "SCEGLI_CATEGORIA", 1);
verifica(r.tipo === "ack" && pubblicoD.vista.stato === "Pronti" && pubblicoD.vista.sinistra?.nome === planciaD.vista.concorrenti[0].nome,
  `Duelli: ${pubblicoD.vista.sinistra?.nome} a sinistra, ${pubblicoD.vista.destra?.nome} a destra`);
r = await invia(planciaD, "MOSTRA_DOMANDA", -1, "Ombrello");
const parolaD = planciaD.vista.parola;
const senzaParola = (p) => !JSON.stringify(pubblicoD.ricevuti).toLowerCase().includes(`"${p.toLowerCase()}"`);
const lettereVisibili = () => pubblicoD.vista.caselle.filter((c) => c.testo !== "" && c.lettera).length;
verifica(r.tipo === "ack" && pubblicoD.vista.stato === "ParolaInGioco" && pubblicoD.vista.palla === 0 &&
  lettereVisibili() === 1 && pubblicoD.vista.caselle[0].testo.toLowerCase() === parolaD[0].toLowerCase(),
  `Duelli: Via, "${parolaD}" scelta dal server, sul pubblico solo l'iniziale`);
verifica(senzaParola(parolaD) && !JSON.stringify(pubblico.ricevuti).toLowerCase().includes(parolaD.toLowerCase()),
  "Duelli: la parola non arriva a nessun pubblico");
const secondaMs = planciaD.vista.secondaLetteraMs;
const t0D = performance.now();
while (lettereVisibili() === 1 && performance.now() - t0D < secondaMs + 2000) await attendi(50);
verifica(lettereVisibili() === 2,
  `Duelli: la seconda lettera scoperta dal server dopo ${(performance.now() - t0D).toFixed(0)} ms (attesa ${secondaMs} ms)`);
r = await invia(planciaD, "CONFERMA_SBAGLIATA");
verifica(r.tipo === "reject" && pubblicoD.vista.palla === 0 && pubblicoD.vista.sinistra.orologio.corre === true,
  `Duelli: la sbagliata non si segna, la palla resta a sinistra: "${r.motivo}"`);
r = await invia(planciaD, "CONFERMA_GIUSTA");
verifica(r.tipo === "ack" && pubblicoD.vista.palla === 1 && pubblicoD.vista.ultimoEsito?.parola === parolaD &&
  planciaD.vista.parola !== parolaD && senzaParola(planciaD.vista.parola),
  "Duelli: giusta, parola chiusa al pubblico e parola nuova (coperta) alla destra");
const partenzaD = pubblicoD.vista.destra.orologio.partenzaMs - pubblicoD.vista.ultimoEsito.t;
verifica(partenzaD === planciaD.vista.cambioParolaMs + 1000,
  `Duelli: l'orologio della destra parte dopo il cambio parola più 1 s di definizione (${partenzaD} ms)`);
r = await invia(planciaD, "ANNULLA");
verifica(r.tipo === "ack" && planciaD.vista.parola === parolaD && planciaD.vista.pausa,
  "Duelli: Annulla torna alla parola di prima, in pausa");
verifica(plancia.vista.debug.lunghezzaRegistro === registroSerata, "Duelli: il registro della serata non è toccato");
verifica((await invia(planciaD, "NUOVA_PARTITA")).tipo === "reject", "Duelli: la nuova partita si apre solo dalla serata");
verifica((await fetch(`${HTTP}/pubblico-duello`)).ok, "HTTP /pubblico-duello serve l'interfaccia");
verifica((await fetch(`${HTTP}/foto/..%2Fconfig.json`)).status === 404, "HTTP: /foto non esce da dati/foto");

// --- Suoni (15/12): la soundboard suona sull'uscita scelta, fuori dalle partite
async function comando(c, azione, dati = {}) {
  const id = "e2e-s" + ++n;
  const prima = c.ricevuti.length;
  c.ws.send(JSON.stringify({ tipo: "suono", id, azione, ...dati }));
  while (!c.ricevuti.slice(prima).some((m) => m.id === id)) await attendi(5);
  await attendi(30);
  return c.ricevuti.slice(prima).find((m) => m.id === id);
}
const audioDa = (c, prima) => c.ricevuti.slice(prima).filter((m) => m.tipo === "audio");
const suoni = await client("plancia-suoni");
await attendi(100);
const catalogo = suoni.vista?.catalogo ?? [];
const effetto = catalogo.find((s) => !s.sottofondo);
const sottofondo = catalogo.find((s) => s.sottofondo);
verifica(effetto !== undefined && sottofondo !== undefined, `Suoni: catalogo da suoni.csv (${catalogo.length} suoni)`);
const statoAudio = pubblico.ricevuti.find((m) => m.tipo === "audio" && m.azione === "stato");
verifica(statoAudio?.catalogo.length === catalogo.length, "Suoni: il pubblico riceve il catalogo da precaricare");
const file = await fetch(`${HTTP}/suoni/${encodeURIComponent(effetto.file)}`);
verifica(file.ok && (file.headers.get("content-type") ?? "").startsWith("audio/"),
  `Suoni: /suoni/${effetto.file} servito come ${file.headers.get("content-type")}`);
verifica((await fetch(`${HTTP}/suoni/..%2Fconfig.json`)).status === 404, "HTTP: /suoni non esce da dati/suoni");

pubblico.ws.send(JSON.stringify({ tipo: "statoAudio", sbloccato: true }));
await attendi(100);
verifica(suoni.vista.uscite.find((u) => u.id === "serata").sbloccati === 1, "Suoni: la soundboard vede l'audio sbloccato");

let primaP = pubblico.ricevuti.length;
let primaD = pubblicoD.ricevuti.length;
r = await comando(suoni, "suona", { nome: effetto.nome });
verifica(r.tipo === "ack" && audioDa(pubblico, primaP).some((m) => m.azione === "suona" && m.nome === effetto.nome) &&
  audioDa(pubblicoD, primaD).length === 0, `Suoni: "${effetto.nome}" solo sul pubblico della serata`);
await comando(suoni, "uscita", { uscita: "duello" });
primaP = pubblico.ricevuti.length;
primaD = pubblicoD.ricevuti.length;
r = await comando(suoni, "suona", { nome: sottofondo.nome });
verifica(r.tipo === "ack" && audioDa(pubblicoD, primaD).some((m) => m.nome === sottofondo.nome) &&
  audioDa(pubblico, primaP).length === 0 && suoni.vista.inCorso[0]?.uscita === "duello",
  `Suoni: sottofondo "${sottofondo.nome}" sull'uscita del duello, in corso in soundboard`);
r = await comando(suoni, "fermaTutto");
verifica(r.tipo === "ack" && audioDa(pubblico, primaP).some((m) => m.azione === "fermaTutto") &&
  audioDa(pubblicoD, primaD).some((m) => m.azione === "fermaTutto") && suoni.vista.inCorso.length === 0,
  "Suoni: Ferma tutto arriva a entrambi i pubblici");
await comando(suoni, "uscita", { uscita: "serata" });
verifica((await comando(suoni, "suona", { nome: "Non esiste" })).tipo === "reject", "Suoni: suono sconosciuto rifiutato");
verifica((await invia(suoni, "AVVIA_SERATA")).tipo === "reject", "Suoni: la soundboard non manda eventi di gioco");
verifica((await fetch(`${HTTP}/plancia-suoni`)).ok, "HTTP /plancia-suoni serve l'interfaccia");
suoni.ws.close();

planciaD.ws.close();
pubblicoD.ws.close();

plancia.ws.send(JSON.stringify({ tipo: "ping" }));
await attendi(100);
verifica(plancia.ricevuti.some((m) => m.tipo === "pong"), "ping/pong");

const pagina = await fetch(`${HTTP}/plancia`);
verifica(pagina.ok && (await pagina.text()).includes('id="app"'), "HTTP /plancia serve l'interfaccia");
verifica((await fetch(`${HTTP}/assets/non-esiste.js`)).status === 404, "HTTP file mancante: 404");
const fuga = await fetch(`${HTTP}/..%2F..%2Fdati%2Fconfig.json`);
verifica(fuga.status === 404 || !(await fuga.text()).includes("concorrenti"), "HTTP: niente file fuori da web/dist");

plancia.ws.close();
pubblico.ws.close();
console.log(fallimenti.length ? `\n${fallimenti.length} FALLITI` : "\nTUTTO OK");
process.exit(fallimenti.length ? 1 : 0);
