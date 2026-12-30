#include "lascossa/triello.hpp"

#include <string>
#include <utility>

namespace lascossa {

namespace {
constexpr std::string_view kMacchina = "Triello";

Esito non_ammesso(TipoEvento ev, Triello::Stato s) {
    return Esito::rifiuto(std::string(nome(ev)) + " non ammesso in " + std::string(Triello::nome(s)));
}
}  // namespace

Triello::Triello(std::vector<MateriaTriello> materie)
    : materie_(std::move(materie)), prossima_(materie_.size(), 0), chiuse_(materie_.size(), false),
      vinte_(materie_.size(), false) {
    // Una materia senza domande non si può giocare: la si tratta come già chiusa.
    for (std::size_t i = 0; i < materie_.size(); ++i) chiuse_[i] = materie_[i].domande.empty();
}

std::string_view Triello::nome(Stato s) {
    switch (s) {
        case Stato::SceltaMateria: return "SceltaMateria";
        case Stato::AttesaDomanda: return "AttesaDomanda";
        case Stato::DomandaInGioco: return "DomandaInGioco";
        case Stato::MateriaChiusa: return "MateriaChiusa";
        case Stato::Finita: return "Finita";
    }
    return "?";
}

const MateriaTriello* Triello::materia_aperta() const {
    if (stato_ != Stato::AttesaDomanda && stato_ != Stato::DomandaInGioco && stato_ != Stato::MateriaChiusa) {
        return nullptr;
    }
    if (!materia_valida(corrente_)) return nullptr;
    return &materie_[static_cast<std::size_t>(corrente_)];
}

const DomandaTriello* Triello::domanda_in_onda() const {
    if (stato_ != Stato::DomandaInGioco && stato_ != Stato::MateriaChiusa) return nullptr;
    if (!domanda_ || !materia_valida(corrente_)) return nullptr;
    return &materie_[static_cast<std::size_t>(corrente_)].domande[domanda_idx_];
}

const DomandaTriello* Triello::prossima_domanda() const {
    if (stato_ != Stato::AttesaDomanda || !materia_valida(corrente_) || !ha_domande(corrente_)) return nullptr;
    const auto m = static_cast<std::size_t>(corrente_);
    return &materie_[m].domande[prossima_[m]];
}

bool Triello::ha_domande(int m) const {
    const auto i = static_cast<std::size_t>(m);
    return prossima_[i] < materie_[i].domande.size();
}

std::optional<int> Triello::prima_aperta() const {
    for (std::size_t i = 0; i < chiuse_.size(); ++i) {
        if (!chiuse_[i]) return static_cast<int>(i);
    }
    return std::nullopt;
}

void Triello::vai(Stato nuovo, TipoEvento ev, Traccia* t) {
    traccia(t, kMacchina, nome(stato_), ev, nome(nuovo));
    stato_ = nuovo;
}

// Il pubblico vede il nome della materia e il valore (29/12); nessuna domanda è ancora bruciata.
// Una materia lasciata a metà riprende dalla domanda successiva all'ultima andata in onda.
Esito Triello::apri_materia(int m, TipoEvento ev, Traccia* t) {
    if (!materia_valida(m)) {
        return Esito::rifiuto("materia " + std::to_string(m) + " inesistente");
    }
    if (chiuse_[static_cast<std::size_t>(m)]) {
        return Esito::rifiuto("materia \"" + materie_[static_cast<std::size_t>(m)].nome + "\" già giocata");
    }
    corrente_ = m;
    domanda_.reset();
    vai(Stato::AttesaDomanda, ev, t);
    return Esito::ok();
}

// La prima materia non ancora chiusa, nell'ordine del CSV; se non ce ne sono la modalità è finita.
Esito Triello::prossima_materia(TipoEvento ev, Traccia* t) {
    const std::optional<int> m = prima_aperta();
    if (m) return apri_materia(*m, ev, t);
    if (stato_ == Stato::SceltaMateria) {
        return Esito::rifiuto("nessuna materia da giocare");
    }
    domanda_.reset();
    vai(Stato::Finita, ev, t);
    return Esito::ok();
}

// Il pubblico torna all'elenco delle materie (20/12), per far scegliere la prossima al concorrente.
// La materia lasciata non è bruciata: se non è chiusa riprende dalla domanda successiva.
Esito Triello::torna_elenco(TipoEvento ev, Traccia* t) {
    domanda_.reset();
    corrente_ = -1;
    vai(Stato::SceltaMateria, ev, t);
    return Esito::ok();
}

// La domanda va in onda con le sue alternative e il suo valore: da qui è bruciata (RC-13).
Esito Triello::mostra_domanda(const Evento& e, Traccia* t) {
    const auto m = static_cast<std::size_t>(corrente_);
    domanda_idx_ = prossima_[m]++;
    apertura_ms_ = e.t_ms;
    domanda_.emplace(static_cast<int>(kAlternativeTriello), materie_[m].domande[domanda_idx_].corretta,
                     /*riprova_dopo_errore=*/true);
    vai(Stato::DomandaInGioco, e.tipo, t);
    return Esito::ok();
}

void Triello::chiudi_materia(bool vinta, TipoEvento ev, Traccia* t) {
    const auto m = static_cast<std::size_t>(corrente_);
    chiuse_[m] = true;
    vinte_[m] = vinta;
    vai(Stato::MateriaChiusa, ev, t);
}

// Scelte, conferme e "Rivela" vanno al ciclo della domanda. La risposta giusta chiude la materia;
// "Rivela" la chiude solo se era l'ultima domanda.
Esito Triello::gioca(const Evento& e, Traccia* t) {
    Esito r = domanda_->gestisci(e, t);
    if (!r) return r;
    if (domanda_->stato() == CicloDomanda::Stato::Giusta) {
        chiudi_materia(true, e.tipo, t);
    } else if (domanda_->stato() == CicloDomanda::Stato::Rivelata && !ha_domande(corrente_)) {
        chiudi_materia(false, e.tipo, t);
    }
    return r;
}

Esito Triello::gestisci(const Evento& e, Traccia* t) {
    switch (stato_) {
        case Stato::SceltaMateria: return su_scelta_materia(e, t);
        case Stato::AttesaDomanda: return su_attesa_domanda(e, t);
        case Stato::DomandaInGioco: return su_domanda_in_gioco(e, t);
        case Stato::MateriaChiusa: return su_materia_chiusa(e, t);
        case Stato::Finita: return su_finita(e);
    }
    return Esito::rifiuto("stato sconosciuto");
}

Esito Triello::su_scelta_materia(const Evento& e, Traccia* t) {
    switch (e.tipo) {
        case TipoEvento::ScegliCategoria: return apri_materia(e.arg, e.tipo, t);
        case TipoEvento::ProssimaDomanda: return prossima_materia(e.tipo, t);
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
    return non_ammesso(e.tipo, stato_);
}

// AttesaDomanda: il pubblico vede la materia e il valore; i conduttori possono presentarla o cambiarla.
Esito Triello::su_attesa_domanda(const Evento& e, Traccia* t) {
    switch (e.tipo) {
        case TipoEvento::MostraElenco: return torna_elenco(e.tipo, t);
        case TipoEvento::MostraDomanda: return mostra_domanda(e, t);
        case TipoEvento::ScegliCategoria:
            if (e.arg == corrente_) {
                return Esito::rifiuto("materia già scelta");
            }
            return apri_materia(e.arg, e.tipo, t);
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
        case TipoEvento::Annulla: break;
    }
    return non_ammesso(e.tipo, stato_);
}

// DomandaInGioco: l'alternativa sbagliata resta rossa e si riprova; dopo "Rivela" (con altre domande
// nella materia) si va alla domanda successiva o si cambia materia.
Esito Triello::su_domanda_in_gioco(const Evento& e, Traccia* t) {
    switch (e.tipo) {
        case TipoEvento::MostraElenco:
            if (!domanda_->conclusa()) {
                return Esito::rifiuto("la domanda non ha ancora la risposta giusta: prima \"Rivela\"");
            }
            return torna_elenco(e.tipo, t);
        case TipoEvento::Seleziona:
        case TipoEvento::Conferma:
        case TipoEvento::Rivela: return gioca(e, t);
        case TipoEvento::ProssimaDomanda:
            if (!domanda_->conclusa()) {
                return Esito::rifiuto("la domanda non ha ancora la risposta giusta: prima \"Rivela\"");
            }
            domanda_.reset();
            vai(Stato::AttesaDomanda, e.tipo, t);
            return Esito::ok();
        case TipoEvento::ScegliCategoria:
            if (!domanda_->conclusa()) {
                return Esito::rifiuto("la domanda non ha ancora la risposta giusta: prima \"Rivela\"");
            }
            return apri_materia(e.arg, e.tipo, t);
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
        case TipoEvento::Annulla: break;
    }
    return non_ammesso(e.tipo, stato_);
}

// MateriaChiusa: il pubblico vede ancora la domanda con l'esito; si passa a un'altra materia.
Esito Triello::su_materia_chiusa(const Evento& e, Traccia* t) {
    switch (e.tipo) {
        case TipoEvento::MostraElenco: return torna_elenco(e.tipo, t);
        case TipoEvento::ScegliCategoria: return apri_materia(e.arg, e.tipo, t);
        case TipoEvento::ProssimaDomanda: return prossima_materia(e.tipo, t);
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
        case TipoEvento::Annulla: break;
    }
    return non_ammesso(e.tipo, stato_);
}

// Finita: tutte le materie sono chiuse; resta solo "Fine modalità" (gestito dalla serata).
Esito Triello::su_finita(const Evento& e) {
    return Esito::rifiuto(non_ammesso(e.tipo, stato_).motivo + ": tutte le materie sono state giocate");
}

}  // namespace lascossa
