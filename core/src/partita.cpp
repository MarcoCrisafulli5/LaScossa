#include "lascossa/partita.hpp"

#include <utility>

#include "lascossa/duello.hpp"

namespace lascossa {

bool evento_automatico(const Evento& e) {
    return e.tipo == TipoEvento::TimerScaduto || (e.tipo == TipoEvento::PausaGenerale && e.arg == kPausaAutomatica);
}

bool evento_di_presentazione(const Evento& e) {
    return e.tipo == TipoEvento::BlackoutOn || e.tipo == TipoEvento::BlackoutOff ||
           e.tipo == TipoEvento::MostraRiquadro || e.tipo == TipoEvento::NascondiRiquadro ||
           e.tipo == TipoEvento::AggiornaRiquadro || e.tipo == TipoEvento::ImpostaMontepremi;
}

template <class Radice>
PartitaDi<Radice>::PartitaDi(Configurazione cfg, Contenuti contenuti)
    : cfg_(cfg), contenuti_(std::move(contenuti)), radice_(std::make_unique<Radice>(cfg_, contenuti_)) {}

template <class Radice>
Esito PartitaDi<Radice>::applica(const Evento& e) {
    if (e.tipo == TipoEvento::Annulla) {
        // Le scadenze e le pause automatiche non contano: si toglie l'ultimo comando di gioco del
        // conduttore e, con lui, tutto ciò che è successo da solo dopo (es. le lettere scoperte dei Duelli).
        // Blackout e riquadro venuti dopo restano: non sono mosse di gioco (20/12).
        auto fine = registro_.end();
        while (fine != registro_.begin() &&
               (evento_automatico(*(fine - 1)) || evento_di_presentazione(*(fine - 1)))) {
            --fine;
        }
        if (fine == registro_.begin()) {
            rifiutati_.push_back({e, "niente da annullare"});
            return Esito::rifiuto("niente da annullare");
        }
        const Evento annullato = *(fine - 1);
        std::vector<Evento> restano(registro_.begin(), fine - 1);
        for (auto it = fine; it != registro_.end(); ++it) {
            if (evento_di_presentazione(*it)) restano.push_back(*it);
        }
        rigioca(restano);
        if (radice_->prossima_scadenza()) {
            const Evento pausa{TipoEvento::PausaGenerale, kPausaAutomatica, annullato.t_ms};
            if (radice_->gestisci(pausa, &traccia_)) registro_.push_back(pausa);
        }
        return Esito::ok();
    }

    Esito r = radice_->gestisci(e, &traccia_);
    if (r) {
        registro_.push_back(e);
    } else {
        rifiutati_.push_back({e, r.motivo});
    }
    return r;
}

template <class Radice>
void PartitaDi<Radice>::rigioca(const std::vector<Evento>& eventi) {
    radice_ = std::make_unique<Radice>(cfg_, contenuti_);
    registro_.clear();
    traccia_.clear();
    for (const Evento& e : eventi) {
        if (radice_->gestisci(e, &traccia_)) {
            registro_.push_back(e);
        }
        // Un evento del registro che ora viene rifiutato indica un registro incoerente:
        // lo scartiamo e lo segnaliamo tra i rifiutati.
        else {
            rifiutati_.push_back({e, "rifiutato durante il replay"});
        }
    }
}

template class PartitaDi<Serata>;
template class PartitaDi<Duello>;

}  // namespace lascossa
