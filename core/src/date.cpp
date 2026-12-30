#include "lascossa/date.hpp"

#include <string>
#include <utility>

namespace lascossa {

namespace {
constexpr std::string_view kMacchina = "Date";

Esito non_ammesso(TipoEvento ev, Date::Stato s) {
    return Esito::rifiuto(std::string(nome(ev)) + " non ammesso in " + std::string(Date::nome(s)));
}
}  // namespace

std::string nome_round(const RoundDate& r) {
    std::string n;
    for (const std::string& a : r.anni) {
        if (!n.empty()) n += " \xC2\xB7 ";  // " · "
        n += a;
    }
    return n;
}

Date::Date(std::vector<RoundDate> round) : round_(std::move(round)), prossima_(round_.size(), 0) {}

std::string_view Date::nome(Stato s) {
    switch (s) {
        case Stato::SceltaRound: return "SceltaRound";
        case Stato::AttesaDomanda: return "AttesaDomanda";
        case Stato::DomandaInGioco: return "DomandaInGioco";
        case Stato::RoundFinito: return "RoundFinito";
    }
    return "?";
}

const DomandaDate* Date::domanda_corrente() const {
    if (stato_ != Stato::DomandaInGioco || !round_valido(corrente_)) {
        return nullptr;
    }
    return &round_[static_cast<std::size_t>(corrente_)].domande[domanda_idx_];
}

const DomandaDate* Date::prossima_domanda() const {
    if (stato_ != Stato::AttesaDomanda || !round_valido(corrente_) || !ha_domande(corrente_)) {
        return nullptr;
    }
    const auto r = static_cast<std::size_t>(corrente_);
    return &round_[r].domande[prossima_[r]];
}

bool Date::ha_domande(int i) const {
    const auto idx = static_cast<std::size_t>(i);
    return prossima_[idx] < round_[idx].domande.size();
}

void Date::vai(Stato nuovo, TipoEvento ev, Traccia* t) {
    traccia(t, kMacchina, nome(stato_), ev, nome(nuovo));
    stato_ = nuovo;
}

// Apre un round: il pubblico vede i suoi 4 anni comparire uno alla volta, nessuna domanda consumata.
// Un round ripreso continua dalla domanda successiva all'ultima giocata.
Esito Date::apri_round(const Evento& e, Traccia* t) {
    if (!round_valido(e.arg)) {
        return Esito::rifiuto("round " + std::to_string(e.arg) + " inesistente");
    }
    if (!ha_domande(e.arg)) {
        return Esito::rifiuto("round " + std::to_string(e.arg) + " senza domande da giocare");
    }
    corrente_ = e.arg;
    apertura_ms_ = e.t_ms;
    domanda_.reset();
    vai(Stato::AttesaDomanda, e.tipo, t);
    return Esito::ok();
}

// Porta in gioco la prossima domanda del round: da qui il pubblico la vede.
Esito Date::apri_domanda(TipoEvento ev, Traccia* t) {
    const auto r = static_cast<std::size_t>(corrente_);
    domanda_idx_ = prossima_[r]++;
    domanda_.emplace(static_cast<int>(kAnniDate), round_[r].domande[domanda_idx_].corretta,
                     /*riprova_dopo_errore=*/true);
    vai(Stato::DomandaInGioco, ev, t);
    return Esito::ok();
}

Esito Date::gestisci(const Evento& e, Traccia* t) {
    switch (stato_) {
        case Stato::SceltaRound: return su_scelta_round(e, t);
        case Stato::AttesaDomanda: return su_attesa_domanda(e, t);
        case Stato::DomandaInGioco: return su_domanda_in_gioco(e, t);
        case Stato::RoundFinito: return su_round_finito(e, t);
    }
    return Esito::rifiuto("stato sconosciuto");
}

Esito Date::su_scelta_round(const Evento& e, Traccia* t) {
    switch (e.tipo) {
        case TipoEvento::ScegliCategoria: return apri_round(e, t);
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
    return non_ammesso(e.tipo, stato_);
}

// AttesaDomanda: il pubblico vede solo gli anni del round, la plancia la domanda in arrivo.
Esito Date::su_attesa_domanda(const Evento& e, Traccia* t) {
    switch (e.tipo) {
        case TipoEvento::MostraDomanda: return apri_domanda(e.tipo, t);
        case TipoEvento::ScegliCategoria:
            if (e.arg == corrente_) {
                return Esito::rifiuto("round già scelto");
            }
            return apri_round(e, t);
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
    return non_ammesso(e.tipo, stato_);
}

// DomandaInGioco: l'anno sbagliato resta rosso e si riprova; si va avanti solo a domanda conclusa
// (anno giusto o soluzione rivelata).
Esito Date::su_domanda_in_gioco(const Evento& e, Traccia* t) {
    switch (e.tipo) {
        case TipoEvento::Seleziona:
        case TipoEvento::Conferma:
        case TipoEvento::Rivela: return domanda_->gestisci(e, t);
        case TipoEvento::ProssimaDomanda:
            if (!domanda_->conclusa()) {
                return Esito::rifiuto("la domanda corrente non ha ancora la risposta giusta");
            }
            domanda_.reset();
            vai(ha_domande(corrente_) ? Stato::AttesaDomanda : Stato::RoundFinito, e.tipo, t);
            return Esito::ok();
        case TipoEvento::ScegliCategoria:
            if (!domanda_->conclusa()) {
                return Esito::rifiuto("la domanda corrente non ha ancora la risposta giusta");
            }
            return apri_round(e, t);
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
    return non_ammesso(e.tipo, stato_);
}

Esito Date::su_round_finito(const Evento& e, Traccia* t) {
    switch (e.tipo) {
        case TipoEvento::ScegliCategoria: return apri_round(e, t);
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
    return non_ammesso(e.tipo, stato_);
}

}  // namespace lascossa
