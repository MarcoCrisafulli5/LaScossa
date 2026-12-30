#include "lascossa/ghigliottina.hpp"

#include <string>
#include <utility>

namespace lascossa {

namespace {
constexpr std::string_view kMacchina = "Ghigliottina";

std::string non_ammesso(TipoEvento ev, std::string_view stato) {
    return std::string(nome(ev)) + " non ammesso in " + std::string(stato);
}

Esito senza_turni() {
    return Esito::rifiuto("nella Ghigliottina non ci sono turni: chi risponde lo decidono i conduttori");
}

Esito senza_giudizio() {
    return Esito::rifiuto("la Ghigliottina non giudica la parola finale: si rivela, e se è giusta lo dicono i conduttori");
}
}  // namespace

Ghigliottina::Ghigliottina(std::vector<RoundGhigliottina> round, std::int64_t timer_ms)
    : round_(std::move(round)), giocati_(round_.size(), false), timer_ms_(timer_ms) {}

std::string_view Ghigliottina::nome(Stato s) {
    switch (s) {
        case Stato::SceltaRound: return "SceltaRound";
        case Stato::AttesaRound: return "AttesaRound";
        case Stato::CoppiaInGioco: return "CoppiaInGioco";
        case Stato::ParoleComplete: return "ParoleComplete";
        case Stato::Riflessione: return "Riflessione";
        case Stato::TempoScaduto: return "TempoScaduto";
        case Stato::Rivelata: return "Rivelata";
        case Stato::Finita: return "Finita";
    }
    return "?";
}

const RoundGhigliottina* Ghigliottina::round_aperto() const {
    if (stato_ == Stato::SceltaRound || stato_ == Stato::Finita || !round_valido(corrente_)) return nullptr;
    return &round_[static_cast<std::size_t>(corrente_)];
}

const CicloDomanda* Ghigliottina::coppia() const {
    return stato_ == Stato::CoppiaInGioco && !cicli_.empty() ? &cicli_.back() : nullptr;
}

std::size_t Ghigliottina::parole_trovate() const {
    std::size_t n = 0;
    for (const CicloDomanda& c : cicli_) n += c.conclusa() ? 1 : 0;
    return n;
}

std::optional<int> Ghigliottina::primo_non_giocato() const {
    for (std::size_t i = 0; i < giocati_.size(); ++i) {
        if (!giocati_[i]) return static_cast<int>(i);
    }
    return std::nullopt;
}

void Ghigliottina::vai(Stato nuovo, TipoEvento ev, Traccia* t) {
    traccia(t, kMacchina, nome(stato_), ev, nome(nuovo));
    stato_ = nuovo;
}

// Il pubblico vede il titolo e le caselle vuote, la plancia tutte le coppie e la parola finale. Il
// round non è ancora bruciato: lo diventa quando va in onda la prima coppia.
Esito Ghigliottina::apri_round(int r, TipoEvento ev, Traccia* t) {
    if (!round_valido(r)) {
        return Esito::rifiuto("round " + std::to_string(r) + " inesistente");
    }
    if (giocati_[static_cast<std::size_t>(r)]) {
        return Esito::rifiuto("round " + std::to_string(r) + " già giocato");
    }
    corrente_ = r;
    cicli_.clear();
    timer_ = TimerGioco{};
    vai(Stato::AttesaRound, ev, t);
    return Esito::ok();
}

// Il primo round non ancora giocato, nell'ordine del CSV; se non ce ne sono la modalità è finita.
Esito Ghigliottina::prossimo_round(TipoEvento ev, Traccia* t) {
    const std::optional<int> r = primo_non_giocato();
    if (r) return apri_round(*r, ev, t);
    if (stato_ == Stato::SceltaRound) {
        return Esito::rifiuto("nessun round da giocare");
    }
    cicli_.clear();
    vai(Stato::Finita, ev, t);
    return Esito::ok();
}

void Ghigliottina::metti_in_onda_coppia(std::int64_t ora) {
    apertura_coppia_ms_ = ora;
    const RoundGhigliottina& r = round_[static_cast<std::size_t>(corrente_)];
    cicli_.emplace_back(2, r.coppie[cicli_.size()].corretta, false);
}

// Dopo una coppia conclusa: la successiva va subito in onda; dopo l'ultima restano le parole.
Esito Ghigliottina::prossima_coppia(const Evento& e, Traccia* t) {
    const TipoEvento ev = e.tipo;
    if (!cicli_.back().conclusa()) {
        return Esito::rifiuto("la coppia in gioco non è conclusa: prima \"Conferma\" o \"Rivela\"");
    }
    if (cicli_.size() < round_[static_cast<std::size_t>(corrente_)].coppie.size()) {
        metti_in_onda_coppia(e.t_ms);
        traccia(t, kMacchina, nome(stato_), ev, nome(stato_));
        return Esito::ok();
    }
    vai(Stato::ParoleComplete, ev, t);
    return Esito::ok();
}

Esito Ghigliottina::gestisci(const Evento& e, Traccia* t) {
    switch (stato_) {
        case Stato::SceltaRound: return su_scelta_round(e, t);
        case Stato::AttesaRound: return su_attesa_round(e, t);
        case Stato::CoppiaInGioco: return su_coppia_in_gioco(e, t);
        case Stato::ParoleComplete: return su_parole_complete(e, t);
        case Stato::Riflessione: return su_riflessione(e, t);
        case Stato::TempoScaduto: return su_tempo_scaduto(e, t);
        case Stato::Rivelata: return su_rivelata(e, t);
        case Stato::Finita: return su_finita(e);
    }
    return Esito::rifiuto("stato sconosciuto");
}

Esito Ghigliottina::su_scelta_round(const Evento& e, Traccia* t) {
    switch (e.tipo) {
        case TipoEvento::ScegliCategoria: return apri_round(e.arg, e.tipo, t);
        case TipoEvento::ProssimaDomanda: return prossimo_round(e.tipo, t);
        case TipoEvento::PassaTurno: return senza_turni();
        case TipoEvento::AvviaSerata:
        case TipoEvento::ScegliModalita:
        case TipoEvento::FineModalita:
        case TipoEvento::ChiudiSerata:
        case TipoEvento::PausaGenerale:
        case TipoEvento::RiprendiGenerale:
        case TipoEvento::BlackoutOn:
        case TipoEvento::BlackoutOff:
        case TipoEvento::MostraRiquadro:
        case TipoEvento::NascondiRiquadro:
        case TipoEvento::AggiornaRiquadro:
        case TipoEvento::ImpostaMontepremi:
        case TipoEvento::RicaricaContenuti:
        case TipoEvento::MostraDomanda:
        case TipoEvento::Seleziona:
        case TipoEvento::Conferma:
        case TipoEvento::ConfermaGiusta:
        case TipoEvento::ConfermaSbagliata:
        case TipoEvento::Rivela:
        case TipoEvento::AvviaTimer:
        case TipoEvento::TimerScaduto:
        case TipoEvento::PausaTimer:
        case TipoEvento::RiprendiTimer:
        case TipoEvento::MostraElenco:
        case TipoEvento::Annulla: break;
    }
    return Esito::rifiuto(non_ammesso(e.tipo, nome(stato_)));
}

// AttesaRound: il pubblico vede il titolo e le caselle vuote; i conduttori possono cambiare round.
Esito Ghigliottina::su_attesa_round(const Evento& e, Traccia* t) {
    switch (e.tipo) {
        case TipoEvento::MostraDomanda:
            giocati_[static_cast<std::size_t>(corrente_)] = true;
            metti_in_onda_coppia(e.t_ms);
            vai(Stato::CoppiaInGioco, e.tipo, t);
            return Esito::ok();
        case TipoEvento::ScegliCategoria:
            if (e.arg == corrente_) {
                return Esito::rifiuto("round già scelto");
            }
            return apri_round(e.arg, e.tipo, t);
        case TipoEvento::PassaTurno: return senza_turni();
        case TipoEvento::AvviaSerata:
        case TipoEvento::ScegliModalita:
        case TipoEvento::FineModalita:
        case TipoEvento::ChiudiSerata:
        case TipoEvento::PausaGenerale:
        case TipoEvento::RiprendiGenerale:
        case TipoEvento::BlackoutOn:
        case TipoEvento::BlackoutOff:
        case TipoEvento::MostraRiquadro:
        case TipoEvento::NascondiRiquadro:
        case TipoEvento::AggiornaRiquadro:
        case TipoEvento::ImpostaMontepremi:
        case TipoEvento::RicaricaContenuti:
        case TipoEvento::ProssimaDomanda:
        case TipoEvento::Seleziona:
        case TipoEvento::Conferma:
        case TipoEvento::ConfermaGiusta:
        case TipoEvento::ConfermaSbagliata:
        case TipoEvento::Rivela:
        case TipoEvento::AvviaTimer:
        case TipoEvento::TimerScaduto:
        case TipoEvento::PausaTimer:
        case TipoEvento::RiprendiTimer:
        case TipoEvento::MostraElenco:
        case TipoEvento::Annulla: break;
    }
    return Esito::rifiuto(non_ammesso(e.tipo, nome(stato_)));
}

// CoppiaInGioco: scelta, conferma e rivela vanno al ciclo della coppia. Una sola scelta per coppia:
// la sbagliata chiude la coppia e rivela la giusta. Il round non si cambia: è già in onda.
Esito Ghigliottina::su_coppia_in_gioco(const Evento& e, Traccia* t) {
    switch (e.tipo) {
        case TipoEvento::Seleziona:
        case TipoEvento::Conferma:
        case TipoEvento::Rivela: return cicli_.back().gestisci(e, t);
        case TipoEvento::ProssimaDomanda: return prossima_coppia(e, t);
        case TipoEvento::ScegliCategoria:
            return Esito::rifiuto("il round è in onda: si cambia round dopo aver rivelato la parola finale");
        case TipoEvento::ConfermaGiusta:
        case TipoEvento::ConfermaSbagliata:
            return Esito::rifiuto("nelle coppie giudica la macchina: si sceglie la parola e si conferma");
        case TipoEvento::PassaTurno: return senza_turni();
        case TipoEvento::AvviaSerata:
        case TipoEvento::ScegliModalita:
        case TipoEvento::FineModalita:
        case TipoEvento::ChiudiSerata:
        case TipoEvento::PausaGenerale:
        case TipoEvento::RiprendiGenerale:
        case TipoEvento::BlackoutOn:
        case TipoEvento::BlackoutOff:
        case TipoEvento::MostraRiquadro:
        case TipoEvento::NascondiRiquadro:
        case TipoEvento::AggiornaRiquadro:
        case TipoEvento::ImpostaMontepremi:
        case TipoEvento::RicaricaContenuti:
        case TipoEvento::MostraDomanda:
        case TipoEvento::AvviaTimer:
        case TipoEvento::TimerScaduto:
        case TipoEvento::PausaTimer:
        case TipoEvento::RiprendiTimer:
        case TipoEvento::MostraElenco:
        case TipoEvento::Annulla: break;
    }
    return Esito::rifiuto(non_ammesso(e.tipo, nome(stato_)));
}

// ParoleComplete: le parole sono tutte nella colonna, il timer è pieno e fermo finché non lo avviano.
Esito Ghigliottina::su_parole_complete(const Evento& e, Traccia* t) {
    switch (e.tipo) {
        case TipoEvento::AvviaTimer:
            timer_.avvia(e.t_ms, timer_ms_);
            vai(Stato::Riflessione, e.tipo, t);
            return Esito::ok();
        case TipoEvento::Rivela:
            return Esito::rifiuto("la parola finale si rivela dopo aver avviato il timer");
        case TipoEvento::ConfermaGiusta:
        case TipoEvento::ConfermaSbagliata: return senza_giudizio();
        case TipoEvento::PassaTurno: return senza_turni();
        case TipoEvento::AvviaSerata:
        case TipoEvento::ScegliModalita:
        case TipoEvento::FineModalita:
        case TipoEvento::ChiudiSerata:
        case TipoEvento::PausaGenerale:
        case TipoEvento::RiprendiGenerale:
        case TipoEvento::BlackoutOn:
        case TipoEvento::BlackoutOff:
        case TipoEvento::MostraRiquadro:
        case TipoEvento::NascondiRiquadro:
        case TipoEvento::AggiornaRiquadro:
        case TipoEvento::ImpostaMontepremi:
        case TipoEvento::RicaricaContenuti:
        case TipoEvento::ScegliCategoria:
        case TipoEvento::MostraDomanda:
        case TipoEvento::ProssimaDomanda:
        case TipoEvento::Seleziona:
        case TipoEvento::Conferma:
        case TipoEvento::TimerScaduto:
        case TipoEvento::PausaTimer:
        case TipoEvento::RiprendiTimer:
        case TipoEvento::MostraElenco:
        case TipoEvento::Annulla: break;
    }
    return Esito::rifiuto(non_ammesso(e.tipo, nome(stato_)));
}

// Riflessione: il timer corre. Il concorrente può rispondere prima: "Rivela" ferma il timer.
Esito Ghigliottina::su_riflessione(const Evento& e, Traccia* t) {
    switch (e.tipo) {
        case TipoEvento::TimerScaduto:
            if (!timer_.scadi(e.t_ms)) {
                return Esito::rifiuto("il timer non è ancora scaduto");
            }
            vai(Stato::TempoScaduto, e.tipo, t);
            return Esito::ok();
        case TipoEvento::Rivela:
            timer_.ferma(e.t_ms);
            vai(Stato::Rivelata, e.tipo, t);
            return Esito::ok();
        case TipoEvento::AvviaTimer: return Esito::rifiuto("il timer della parola finale si avvia una volta sola");
        case TipoEvento::ConfermaGiusta:
        case TipoEvento::ConfermaSbagliata: return senza_giudizio();
        case TipoEvento::PassaTurno: return senza_turni();
        case TipoEvento::AvviaSerata:
        case TipoEvento::ScegliModalita:
        case TipoEvento::FineModalita:
        case TipoEvento::ChiudiSerata:
        case TipoEvento::PausaGenerale:
        case TipoEvento::RiprendiGenerale:
        case TipoEvento::BlackoutOn:
        case TipoEvento::BlackoutOff:
        case TipoEvento::MostraRiquadro:
        case TipoEvento::NascondiRiquadro:
        case TipoEvento::AggiornaRiquadro:
        case TipoEvento::ImpostaMontepremi:
        case TipoEvento::RicaricaContenuti:
        case TipoEvento::ScegliCategoria:
        case TipoEvento::MostraDomanda:
        case TipoEvento::ProssimaDomanda:
        case TipoEvento::Seleziona:
        case TipoEvento::Conferma:
        case TipoEvento::PausaTimer:
        case TipoEvento::RiprendiTimer:
        case TipoEvento::MostraElenco:
        case TipoEvento::Annulla: break;
    }
    return Esito::rifiuto(non_ammesso(e.tipo, nome(stato_)));
}

// TempoScaduto: sul pubblico "Tempo!"; resta da rivelare la parola finale.
Esito Ghigliottina::su_tempo_scaduto(const Evento& e, Traccia* t) {
    switch (e.tipo) {
        case TipoEvento::Rivela: vai(Stato::Rivelata, e.tipo, t); return Esito::ok();
        case TipoEvento::AvviaTimer: return Esito::rifiuto("il timer della parola finale si avvia una volta sola");
        case TipoEvento::ConfermaGiusta:
        case TipoEvento::ConfermaSbagliata: return senza_giudizio();
        case TipoEvento::PassaTurno: return senza_turni();
        case TipoEvento::AvviaSerata:
        case TipoEvento::ScegliModalita:
        case TipoEvento::FineModalita:
        case TipoEvento::ChiudiSerata:
        case TipoEvento::PausaGenerale:
        case TipoEvento::RiprendiGenerale:
        case TipoEvento::BlackoutOn:
        case TipoEvento::BlackoutOff:
        case TipoEvento::MostraRiquadro:
        case TipoEvento::NascondiRiquadro:
        case TipoEvento::AggiornaRiquadro:
        case TipoEvento::ImpostaMontepremi:
        case TipoEvento::RicaricaContenuti:
        case TipoEvento::ScegliCategoria:
        case TipoEvento::MostraDomanda:
        case TipoEvento::ProssimaDomanda:
        case TipoEvento::Seleziona:
        case TipoEvento::Conferma:
        case TipoEvento::TimerScaduto:
        case TipoEvento::PausaTimer:
        case TipoEvento::RiprendiTimer:
        case TipoEvento::MostraElenco:
        case TipoEvento::Annulla: break;
    }
    return Esito::rifiuto(non_ammesso(e.tipo, nome(stato_)));
}

// Rivelata: la parola finale è in onda; si passa a un altro round.
Esito Ghigliottina::su_rivelata(const Evento& e, Traccia* t) {
    switch (e.tipo) {
        case TipoEvento::ScegliCategoria: return apri_round(e.arg, e.tipo, t);
        case TipoEvento::ProssimaDomanda: return prossimo_round(e.tipo, t);
        case TipoEvento::PassaTurno: return senza_turni();
        case TipoEvento::AvviaSerata:
        case TipoEvento::ScegliModalita:
        case TipoEvento::FineModalita:
        case TipoEvento::ChiudiSerata:
        case TipoEvento::PausaGenerale:
        case TipoEvento::RiprendiGenerale:
        case TipoEvento::BlackoutOn:
        case TipoEvento::BlackoutOff:
        case TipoEvento::MostraRiquadro:
        case TipoEvento::NascondiRiquadro:
        case TipoEvento::AggiornaRiquadro:
        case TipoEvento::ImpostaMontepremi:
        case TipoEvento::RicaricaContenuti:
        case TipoEvento::MostraDomanda:
        case TipoEvento::Seleziona:
        case TipoEvento::Conferma:
        case TipoEvento::ConfermaGiusta:
        case TipoEvento::ConfermaSbagliata:
        case TipoEvento::Rivela:
        case TipoEvento::AvviaTimer:
        case TipoEvento::TimerScaduto:
        case TipoEvento::PausaTimer:
        case TipoEvento::RiprendiTimer:
        case TipoEvento::MostraElenco:
        case TipoEvento::Annulla: break;
    }
    return Esito::rifiuto(non_ammesso(e.tipo, nome(stato_)));
}

// Finita: tutti i round sono stati giocati; resta solo "Fine modalità" (gestito dalla serata).
Esito Ghigliottina::su_finita(const Evento& e) {
    return Esito::rifiuto(non_ammesso(e.tipo, nome(stato_)) + ": tutti i round sono stati giocati");
}

}  // namespace lascossa
