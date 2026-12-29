// Motore audio degli schermi del pubblico (soundboard, 15/12). Esegue i messaggi "audio" del server:
// precarica il catalogo, suona effetti e sottofondi, li ferma sfumando, regola il volume generale.
// Nessuna logica di gioco e nessuna libreria: Web Audio del browser.
//
// I browser non lasciano suonare una pagina che nessuno ha toccato (autoplay). Il motore prova a partire
// da solo (Firefox con media.autoplay.default = 0, come nel profilo di sala/avvia.command; Chrome con
// --autoplay-policy=no-user-gesture-required; Safari con "Consenti tutta la riproduzione automatica" per il
// sito); altrimenti si sblocca al primo clic o tasto sullo schermo.
// Lo stato (sbloccato o no) va al server, che lo mostra sulla soundboard.

import { useEffect } from "react";
import type { MessaggioAudio } from "./protocollo";

type Voce = Extract<MessaggioAudio, { azione: "stato" }>["catalogo"][number];

interface Riproduzione {
  sorgente: AudioBufferSourceNode;
  guadagno: GainNode;
}

const SFUMATURA_EFFETTO_S = 0.08; // fermare un effetto senza "clic"
const SFUMATURA_FERMA_TUTTO_S = 0.3; // "Ferma tutto" è un'emergenza: breve
const ATTESA_MASSIMA_EFFETTO_MS = 1000; // un effetto non ancora caricato non parte in ritardo oltre questo

// Volume in percentuale → guadagno: il quadrato segue meglio l'orecchio di una retta.
const guadagno = (percento: number) => (Math.max(0, Math.min(100, percento)) / 100) ** 2;

class MotoreAudio {
  private ctx: AudioContext | null = null;
  private generale: GainNode | null = null;
  private catalogo = new Map<string, Voce>();
  private buffer = new Map<string, Promise<AudioBuffer | null>>(); // per file
  private attive = new Map<string, Riproduzione[]>(); // per nome
  private sottofondiVoluti = new Set<string>(); // devono suonare: partono appena l'audio è sbloccato
  private volume = 80;
  private sfumaturaS = 1.5;
  private segnala: (sbloccato: boolean) => boolean = () => false;

  get sbloccato() {
    return this.ctx?.state === "running";
  }

  impostaSegnalatore(f: (sbloccato: boolean) => boolean) {
    this.segnala = f;
  }

  // Al primo gesto sulla pagina (il browser lo richiede per sbloccare l'audio).
  sblocca() {
    void this.contesto().resume();
  }

  gestisci(m: MessaggioAudio) {
    switch (m.azione) {
      case "stato":
        this.stato(m.catalogo, m.volume, m.sfumaturaMs, m.sottofondi);
        break;
      case "suona":
        this.suona(m.nome);
        break;
      case "ferma":
        this.ferma(m.nome, this.catalogo.get(m.nome)?.sottofondo ? this.sfumaturaS : SFUMATURA_EFFETTO_S);
        break;
      case "fermaTutto":
        this.sottofondiVoluti.clear();
        for (const nome of [...this.attive.keys()]) this.ferma(nome, SFUMATURA_FERMA_TUTTO_S);
        break;
      case "volume":
        this.impostaVolume(m.valore);
        break;
    }
  }

  private contesto(): AudioContext {
    if (!this.ctx) {
      this.ctx = new AudioContext();
      this.generale = this.ctx.createGain();
      this.generale.gain.value = guadagno(this.volume);
      this.generale.connect(this.ctx.destination);
      this.ctx.onstatechange = () => {
        if (this.sbloccato) this.avviaSottofondiMancanti();
        this.segnala(this.sbloccato);
      };
      void this.ctx.resume(); // con l'autoplay permesso parte subito, senza clic
    }
    return this.ctx;
  }

  // Dopo ogni hello: catalogo nuovo (si precarica), volume, sottofondi che sull'uscita devono suonare.
  private stato(catalogo: Voce[], volume: number, sfumaturaMs: number, sottofondi: string[]) {
    this.contesto();
    this.catalogo = new Map(catalogo.map((v) => [v.nome, v]));
    for (const v of catalogo) this.carica(v.file);
    this.sfumaturaS = sfumaturaMs / 1000;
    this.impostaVolume(volume);
    // Il server è la verità: si ferma ciò che non c'è più, riparte ciò che manca.
    for (const nome of [...this.attive.keys()]) {
      if (!sottofondi.includes(nome)) this.ferma(nome, SFUMATURA_EFFETTO_S);
    }
    this.sottofondiVoluti = new Set(sottofondi.filter((n) => this.catalogo.get(n)?.sottofondo));
    if (this.sbloccato) this.avviaSottofondiMancanti();
    this.segnala(this.sbloccato); // il server, a ogni hello, riparte da "bloccato"
  }

  private carica(file: string): Promise<AudioBuffer | null> {
    let p = this.buffer.get(file);
    if (!p) {
      const ctx = this.contesto();
      p = fetch(`/suoni/${encodeURIComponent(file)}`)
        .then((r) => (r.ok ? r.arrayBuffer() : Promise.reject(new Error(`${r.status}`))))
        .then((dati) => ctx.decodeAudioData(dati))
        .catch((e: unknown) => {
          console.warn(`suono ${file} non caricato:`, e);
          this.buffer.delete(file); // si riprova al prossimo stato
          return null;
        });
      this.buffer.set(file, p);
    }
    return p;
  }

  private suona(nome: string) {
    const voce = this.catalogo.get(nome);
    if (!voce) return;
    if (voce.sottofondo) {
      this.sottofondiVoluti.add(nome);
      if (this.sbloccato && !this.attive.has(nome)) void this.avvia(voce, Date.now());
      return;
    }
    // Un effetto con l'audio bloccato si perde: suonarlo più tardi, allo sblocco, sarebbe peggio.
    if (!this.sbloccato) return;
    this.ferma(nome, SFUMATURA_EFFETTO_S); // ripremuto: riparte da capo
    void this.avvia(voce, Date.now());
  }

  private async avvia(voce: Voce, richiesto: number) {
    const buffer = await this.carica(voce.file);
    const ctx = this.ctx;
    if (!buffer || !ctx || !this.generale || !this.sbloccato) return;
    if (voce.sottofondo) {
      if (!this.sottofondiVoluti.has(voce.nome) || this.attive.has(voce.nome)) return; // fermato o già partito
    } else if (Date.now() - richiesto > ATTESA_MASSIMA_EFFETTO_MS) {
      return;
    }
    const sorgente = ctx.createBufferSource();
    sorgente.buffer = buffer;
    sorgente.loop = voce.sottofondo;
    const g = ctx.createGain();
    g.gain.value = guadagno(voce.volume);
    sorgente.connect(g).connect(this.generale);
    const r: Riproduzione = { sorgente, guadagno: g };
    this.attive.set(voce.nome, [...(this.attive.get(voce.nome) ?? []), r]);
    sorgente.onended = () => {
      const rimaste = (this.attive.get(voce.nome) ?? []).filter((x) => x !== r);
      if (rimaste.length > 0) this.attive.set(voce.nome, rimaste);
      else this.attive.delete(voce.nome);
    };
    sorgente.start();
  }

  private avviaSottofondiMancanti() {
    for (const nome of this.sottofondiVoluti) {
      const voce = this.catalogo.get(nome);
      if (voce && !this.attive.has(nome)) void this.avvia(voce, Date.now());
    }
  }

  private ferma(nome: string, sfumaturaS: number) {
    this.sottofondiVoluti.delete(nome);
    const ctx = this.ctx;
    const attive = this.attive.get(nome);
    if (!ctx || !attive) return;
    this.attive.delete(nome); // un "suona" subito dopo parte da capo, senza aspettare la fine della sfumatura
    const ora = ctx.currentTime;
    for (const { sorgente, guadagno: g } of attive) {
      sorgente.onended = null;
      g.gain.cancelScheduledValues(ora);
      g.gain.setValueAtTime(g.gain.value, ora);
      g.gain.linearRampToValueAtTime(0, ora + sfumaturaS);
      sorgente.stop(ora + sfumaturaS);
    }
  }

  private impostaVolume(percento: number) {
    this.volume = percento;
    if (this.ctx && this.generale) this.generale.gain.setTargetAtTime(guadagno(percento), this.ctx.currentTime, 0.05);
  }
}

export const motoreAudio = new MotoreAudio();

// Per gli schermi del pubblico: collega il motore alla connessione e sblocca l'audio al primo gesto.
// Davanti alla sala non compare nulla (niente messaggi sul proiettore): se l'audio è bloccato lo dice
// la soundboard.
export function useAudioPubblico(inviaStatoAudio: (sbloccato: boolean) => boolean) {
  useEffect(() => {
    motoreAudio.impostaSegnalatore(inviaStatoAudio);
    const gesto = () => motoreAudio.sblocca();
    window.addEventListener("pointerdown", gesto);
    window.addEventListener("keydown", gesto);
    return () => {
      window.removeEventListener("pointerdown", gesto);
      window.removeEventListener("keydown", gesto);
    };
  }, [inviaStatoAudio]);
}

export const suAudio = (m: MessaggioAudio) => motoreAudio.gestisci(m);
