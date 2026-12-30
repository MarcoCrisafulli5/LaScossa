#include "lascossa/lascossa.hpp"

#include <string>
#include <utility>

namespace lascossa {

namespace {
constexpr std::string_view kMacchinaRound = "RoundScossa";
constexpr std::string_view kMacchina = "LaScossa";

std::string non_ammesso(TipoEvento ev, std::string_view stato) {
    return std::string(nome(ev)) + " non ammesso in " + std::string(stato);
}
}  // namespace

// ------------------------------------------------------------ CicloScossa

std::string_view CicloScossa::nome(Stato s) {
    switch (s) {
        case Stato::Aperto: return "Aperto";
        case Stato::Selezionata: return "Selezionata";
        case Stato::Superato: return "Superato";
        case Stato::Scossa: return "Scossa";
        case Stato::Rivelato: return "Rivelato";
    }
    return "?";
}

int CicloScossa::prese() const {
    int n = 0;
    for (bool p : prese_) n += p ? 1 : 0;
    return n;
}

void CicloScossa::vai(Stato nuovo, TipoEvento ev, Traccia* t) {
    traccia(t, kMacchinaRound, nome(stato_), ev, nome(nuovo));
    stato_ = nuovo;
}

Esito CicloScossa::gestisci(const Evento& e, Traccia* t) {
    switch (stato_) {
        case Stato::Aperto: return su_aperto(e, t);
        case Stato::Selezionata: return su_selezionata(e, t);
        case Stato::Superato:
        case Stato::Scossa:
        case Stato::Rivelato: return su_concluso(e);
    }
    return Esito::rifiuto("stato sconosciuto");
}

Esito CicloScossa::seleziona(int i, TipoEvento ev, Traccia* t) {
    if (!valida(i)) {
        return Esito::rifiuto("alternativa " + std::to_string(i) + " inesistente");
    }
    if (prese_[static_cast<std::size_t>(i)]) {
        return Esito::rifiuto("alternativa " + std::to_string(i) + " già giusta");
    }
    selezionata_ = i;
    vai(Stato::Selezionata, ev, t);
    return Esito::ok();
}

// La macchina confronta con la scossa: verde e si continua, oppure rosso e il round finisce.
Esito CicloScossa::conferma(TipoEvento ev, Traccia* t) {
    if (selezionata_ == scossa_) {
        vai(Stato::Scossa, ev, t);
        return Esito::ok();
    }
    prese_[static_cast<std::size_t>(selezionata_)] = true;
    vai(prese() == static_cast<int>(kAlternativeScossa) - 1 ? Stato::Superato : Stato::Aperto, ev, t);
    return Esito::ok();
}

// Aperto: si aspetta la prossima scelta di un concorrente.
Esito CicloScossa::su_aperto(const Evento& e, Traccia* t) {
    switch (e.tipo) {
        case TipoEvento::Seleziona: return seleziona(e.arg, e.tipo, t);
        case TipoEvento::Rivela: vai(Stato::Rivelato, e.tipo, t); return Esito::ok();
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
        case TipoEvento::Conferma:
        case TipoEvento::ConfermaGiusta:
        case TipoEvento::ConfermaSbagliata:
        case TipoEvento::PassaTurno:
        case TipoEvento::AvviaTimer:
        case TipoEvento::TimerScaduto:
        case TipoEvento::PausaTimer:
        case TipoEvento::RiprendiTimer:
        case TipoEvento::MostraElenco:
        case TipoEvento::Annulla: break;
    }
    return Esito::rifiuto(non_ammesso(e.tipo, nome(stato_)));
}

// Selezionata (giallo): il conduttore può correggere la selezione o confermarla.
Esito CicloScossa::su_selezionata(const Evento& e, Traccia* t) {
    switch (e.tipo) {
        case TipoEvento::Seleziona: return seleziona(e.arg, e.tipo, t);
        case TipoEvento::Conferma: return conferma(e.tipo, t);
        case TipoEvento::Rivela: vai(Stato::Rivelato, e.tipo, t); return Esito::ok();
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
        case TipoEvento::ConfermaGiusta:
        case TipoEvento::ConfermaSbagliata:
        case TipoEvento::PassaTurno:
        case TipoEvento::AvviaTimer:
        case TipoEvento::TimerScaduto:
        case TipoEvento::PausaTimer:
        case TipoEvento::RiprendiTimer:
        case TipoEvento::MostraElenco:
        case TipoEvento::Annulla: break;
    }
    return Esito::rifiuto(non_ammesso(e.tipo, nome(stato_)));
}

// Superato, Scossa e Rivelato: il round è finito, si va avanti solo dalla modalità.
Esito CicloScossa::su_concluso(const Evento& e) {
    return Esito::rifiuto(non_ammesso(e.tipo, nome(stato_)) + ": round concluso");
}

// ------------------------------------------------------------ LaScossa

LaScossa::LaScossa(std::vector<RoundScossa> round) : round_(std::move(round)), giocati_(round_.size(), false) {}

std::string_view LaScossa::nome(Stato s) {
    switch (s) {
        case Stato::SceltaRound: return "SceltaRound";
        case Stato::AttesaRound: return "AttesaRound";
        case Stato::RoundInGioco: return "RoundInGioco";
        case Stato::Finita: return "Finita";
    }
    return "?";
}

const RoundScossa* LaScossa::round_aperto() const {
    if (stato_ != Stato::AttesaRound && stato_ != Stato::RoundInGioco) return nullptr;
    if (!round_valido(corrente_)) return nullptr;
    return &round_[static_cast<std::size_t>(corrente_)];
}

std::optional<int> LaScossa::primo_non_giocato() const {
    for (std::size_t i = 0; i < giocati_.size(); ++i) {
        if (!giocati_[i]) return static_cast<int>(i);
    }
    return std::nullopt;
}

void LaScossa::vai(Stato nuovo, TipoEvento ev, Traccia* t) {
    traccia(t, kMacchina, nome(stato_), ev, nome(nuovo));
    stato_ = nuovo;
}

// Il pubblico vede la domanda, la plancia anche le alternative con la scossa. Il round non è ancora
// bruciato: lo diventa quando le alternative vanno in onda.
Esito LaScossa::apri_round(int r, TipoEvento ev, Traccia* t) {
    if (!round_valido(r)) {
        return Esito::rifiuto("round " + std::to_string(r) + " inesistente");
    }
    if (giocati_[static_cast<std::size_t>(r)]) {
        return Esito::rifiuto("round " + std::to_string(r) + " già giocato");
    }
    corrente_ = r;
    ciclo_.reset();
    vai(Stato::AttesaRound, ev, t);
    return Esito::ok();
}

// Il primo round non ancora giocato, nell'ordine del CSV; se non ce ne sono la modalità è finita.
Esito LaScossa::prossimo_round(TipoEvento ev, Traccia* t) {
    const std::optional<int> r = primo_non_giocato();
    if (r) return apri_round(*r, ev, t);
    if (stato_ == Stato::SceltaRound) {
        return Esito::rifiuto("nessun round da giocare");
    }
    ciclo_.reset();
    vai(Stato::Finita, ev, t);
    return Esito::ok();
}

Esito LaScossa::mostra_alternative(const Evento& e, Traccia* t) {
    const auto r = static_cast<std::size_t>(corrente_);
    giocati_[r] = true;
    apertura_ms_ = e.t_ms;
    ciclo_.emplace(round_[r].scossa);
    vai(Stato::RoundInGioco, e.tipo, t);
    return Esito::ok();
}

Esito LaScossa::gestisci(const Evento& e, Traccia* t) {
    switch (stato_) {
        case Stato::SceltaRound: return su_scelta_round(e, t);
        case Stato::AttesaRound: return su_attesa_round(e, t);
        case Stato::RoundInGioco: return su_round_in_gioco(e, t);
        case Stato::Finita: return su_finita(e);
    }
    return Esito::rifiuto("stato sconosciuto");
}

Esito LaScossa::su_scelta_round(const Evento& e, Traccia* t) {
    switch (e.tipo) {
        case TipoEvento::ScegliCategoria: return apri_round(e.arg, e.tipo, t);
        case TipoEvento::ProssimaDomanda: return prossimo_round(e.tipo, t);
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
        case TipoEvento::PassaTurno:
        case TipoEvento::AvviaTimer:
        case TipoEvento::TimerScaduto:
        case TipoEvento::PausaTimer:
        case TipoEvento::RiprendiTimer:
        case TipoEvento::MostraElenco:
        case TipoEvento::Annulla: break;
    }
    return Esito::rifiuto(non_ammesso(e.tipo, nome(stato_)));
}

// AttesaRound: il pubblico vede solo la domanda, i conduttori possono spiegarla o cambiare round.
Esito LaScossa::su_attesa_round(const Evento& e, Traccia* t) {
    switch (e.tipo) {
        case TipoEvento::MostraDomanda: return mostra_alternative(e, t);
        case TipoEvento::ScegliCategoria:
            if (e.arg == corrente_) {
                return Esito::rifiuto("round già scelto");
            }
            return apri_round(e.arg, e.tipo, t);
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
        case TipoEvento::PassaTurno:
        case TipoEvento::AvviaTimer:
        case TipoEvento::TimerScaduto:
        case TipoEvento::PausaTimer:
        case TipoEvento::RiprendiTimer:
        case TipoEvento::MostraElenco:
        case TipoEvento::Annulla: break;
    }
    return Esito::rifiuto(non_ammesso(e.tipo, nome(stato_)));
}

// RoundInGioco: le scelte vanno al ciclo del round; si cambia round solo a round concluso
// (scossa, 8 giuste o rivelato).
Esito LaScossa::su_round_in_gioco(const Evento& e, Traccia* t) {
    switch (e.tipo) {
        case TipoEvento::Seleziona:
        case TipoEvento::Conferma:
        case TipoEvento::Rivela: return ciclo_->gestisci(e, t);
        case TipoEvento::ScegliCategoria:
            if (!ciclo_->concluso()) {
                return Esito::rifiuto("il round in gioco non è concluso: prima \"Rivela\"");
            }
            return apri_round(e.arg, e.tipo, t);
        case TipoEvento::ProssimaDomanda:
            if (!ciclo_->concluso()) {
                return Esito::rifiuto("il round in gioco non è concluso: prima \"Rivela\"");
            }
            return prossimo_round(e.tipo, t);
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
        case TipoEvento::ConfermaGiusta:
        case TipoEvento::ConfermaSbagliata:
        case TipoEvento::PassaTurno:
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
Esito LaScossa::su_finita(const Evento& e) {
    return Esito::rifiuto(non_ammesso(e.tipo, nome(stato_)) + ": tutti i round sono stati giocati");
}

}  // namespace lascossa
