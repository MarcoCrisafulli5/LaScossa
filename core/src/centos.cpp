#include "lascossa/centos.hpp"

#include <algorithm>
#include <string>
#include <utility>

namespace lascossa {

namespace {
constexpr std::string_view kMacchina = "Centos";

Esito non_ammesso(TipoEvento ev, Centos::Stato s) {
    return Esito::rifiuto(std::string(nome(ev)) + " non ammesso in " + std::string(Centos::nome(s)));
}

Esito senza_giudizio() {
    return Esito::rifiuto("in Centos risposte e giudizio li danno i conduttori a voce");
}

Esito senza_turni() {
    return Esito::rifiuto("in Centos il turno lo decidono i conduttori: per il secondo concorrente riavvia i 5 s");
}
}  // namespace

Centos::Centos(std::vector<DomandaCentos> domande, std::int64_t manche_ms, std::int64_t tentativo_ms,
               int avvii_per_domanda, std::int64_t ritardo_ms)
    : domande_(std::move(domande)),
      manche_ms_(manche_ms),
      tentativo_ms_(tentativo_ms),
      avvii_per_domanda_(avvii_per_domanda),
      ritardo_ms_(ritardo_ms),
      stato_(domande_.empty() ? Stato::Finita : Stato::Pronta) {}

std::string_view Centos::nome(Stato s) {
    switch (s) {
        case Stato::Pronta: return "Pronta";
        case Stato::InCorso: return "InCorso";
        case Stato::TempoScaduto: return "TempoScaduto";
        case Stato::Finita: return "Finita";
    }
    return "?";
}

const DomandaCentos* Centos::domanda_in_onda() const {
    return stato_ == Stato::InCorso ? &domande_[corrente_] : nullptr;
}

const DomandaCentos* Centos::prossima_domanda() const {
    return stato_ != Stato::Finita && prossima_ < domande_.size() ? &domande_[prossima_] : nullptr;
}

// Pausa generale della serata. Alla ripresa i timer ripartono solo se non c'è anche la pausa dei timer.
void Centos::pausa_timer(std::int64_t ora) {
    pausa_generale_ = true;
    timer_manche_.pausa(ora);
    timer_tentativo_.pausa(ora);
}

void Centos::riprendi_timer(std::int64_t ora) {
    pausa_generale_ = false;
    if (pausa_propria_) return;
    timer_manche_.riprendi(ora);
    timer_tentativo_.riprendi(ora);
}

std::optional<std::int64_t> Centos::prossima_scadenza() const {
    const auto a = timer_manche_.prossima_scadenza();
    const auto b = timer_tentativo_.prossima_scadenza();
    if (a && b) return std::min(*a, *b);
    return a ? a : b;
}

void Centos::vai(Stato nuovo, TipoEvento ev, Traccia* t) {
    traccia(t, kMacchina, nome(stato_), ev, nome(nuovo));
    stato_ = nuovo;
}

// La domanda successiva va in onda (e si brucia) con i 5 s pieni e fermi.
void Centos::metti_in_onda() {
    corrente_ = prossima_++;
    avvii_ = 0;
    timer_tentativo_ = TimerGioco{};
}

void Centos::nuova_manche(const Evento& e, Traccia* t) {
    ++manche_;
    pausa_propria_ = false;
    timer_manche_.avvia(e.t_ms, manche_ms_, ritardo_ms_);
    metti_in_onda();
    vai(Stato::InCorso, e.tipo, t);
}

Esito Centos::gestisci(const Evento& e, Traccia* t) {
    switch (stato_) {
        case Stato::Pronta: return su_pronta(e, t);
        case Stato::InCorso: return su_in_corso(e, t);
        case Stato::TempoScaduto: return su_tempo_scaduto(e, t);
        case Stato::Finita: return su_finita(e);
    }
    return Esito::rifiuto("stato sconosciuto");
}

// Pronta: il pubblico vede il titolo, la plancia l'anteprima della prima domanda.
Esito Centos::su_pronta(const Evento& e, Traccia* t) {
    switch (e.tipo) {
        case TipoEvento::MostraDomanda: nuova_manche(e, t); return Esito::ok();
        case TipoEvento::ConfermaGiusta:
        case TipoEvento::ConfermaSbagliata:
        case TipoEvento::Rivela: return senza_giudizio();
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
        case TipoEvento::ProssimaDomanda:
        case TipoEvento::Seleziona:
        case TipoEvento::Conferma:
        case TipoEvento::AvviaTimer:
        case TipoEvento::TimerScaduto:
        case TipoEvento::PausaTimer:
        case TipoEvento::RiprendiTimer:
        case TipoEvento::MostraElenco:
        case TipoEvento::Annulla: break;
    }
    return non_ammesso(e.tipo, stato_);
}

// InCorso: la manche corre. I 5 s li avviano i conduttori; "Prossima domanda" cambia domanda.
Esito Centos::su_in_corso(const Evento& e, Traccia* t) {
    switch (e.tipo) {
        case TipoEvento::PausaTimer:
            if (pausa_propria_) return Esito::rifiuto("timer già in pausa");
            pausa_propria_ = true;
            timer_manche_.pausa(e.t_ms);
            timer_tentativo_.pausa(e.t_ms);
            traccia(t, kMacchina, nome(stato_), e.tipo, nome(stato_));
            return Esito::ok();
        case TipoEvento::RiprendiTimer:
            if (!pausa_propria_) return Esito::rifiuto("timer non in pausa");
            pausa_propria_ = false;
            if (!pausa_generale_) {
                timer_manche_.riprendi(e.t_ms);
                timer_tentativo_.riprendi(e.t_ms);
            }
            traccia(t, kMacchina, nome(stato_), e.tipo, nome(stato_));
            return Esito::ok();
        case TipoEvento::AvviaTimer:
            if (pausa_propria_) return Esito::rifiuto("timer in pausa: prima \"Riprendi timer\"");
            if (avvii_ >= avvii_per_domanda_) {
                return Esito::rifiuto("i " + std::to_string(tentativo_ms_ / 1000) + " s si avviano al massimo " +
                                      std::to_string(avvii_per_domanda_) + " volte per domanda");
            }
            ++avvii_;
            timer_tentativo_.avvia(e.t_ms, tentativo_ms_);
            traccia(t, kMacchina, nome(stato_), e.tipo, nome(stato_));
            return Esito::ok();
        case TipoEvento::ProssimaDomanda:
            if (prossima_ < domande_.size()) {
                metti_in_onda();
                traccia(t, kMacchina, nome(stato_), e.tipo, nome(stato_));
            } else {
                timer_manche_.ferma(e.t_ms);
                timer_tentativo_.ferma(e.t_ms);
                pausa_propria_ = false;
                vai(Stato::Finita, e.tipo, t);
            }
            return Esito::ok();
        case TipoEvento::TimerScaduto:
            // Se scadono insieme vince la manche: il tempo è finito per tutti.
            if (timer_manche_.scadi(e.t_ms)) {
                timer_tentativo_.ferma(e.t_ms);
                vai(Stato::TempoScaduto, e.tipo, t);
                return Esito::ok();
            }
            if (timer_tentativo_.scadi(e.t_ms)) {  // la domanda resta: decidono i conduttori
                traccia(t, kMacchina, nome(stato_), e.tipo, nome(stato_));
                return Esito::ok();
            }
            return Esito::rifiuto("nessun timer è ancora scaduto");
        case TipoEvento::ConfermaGiusta:
        case TipoEvento::ConfermaSbagliata:
        case TipoEvento::Rivela: return senza_giudizio();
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
        case TipoEvento::Seleziona:
        case TipoEvento::Conferma:
        case TipoEvento::MostraElenco:
        case TipoEvento::Annulla: break;
    }
    return non_ammesso(e.tipo, stato_);
}

// TempoScaduto: il pubblico vede "Tempo!". Si può giocare un'altra manche con le domande rimaste.
Esito Centos::su_tempo_scaduto(const Evento& e, Traccia* t) {
    switch (e.tipo) {
        case TipoEvento::MostraDomanda:
            if (prossima_ >= domande_.size()) {
                return Esito::rifiuto("domande finite: non c'è materiale per un'altra manche");
            }
            nuova_manche(e, t);
            return Esito::ok();
        case TipoEvento::ConfermaGiusta:
        case TipoEvento::ConfermaSbagliata:
        case TipoEvento::Rivela: return senza_giudizio();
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
        case TipoEvento::ProssimaDomanda:
        case TipoEvento::Seleziona:
        case TipoEvento::Conferma:
        case TipoEvento::AvviaTimer:
        case TipoEvento::TimerScaduto:
        case TipoEvento::PausaTimer:
        case TipoEvento::RiprendiTimer:
        case TipoEvento::MostraElenco:
        case TipoEvento::Annulla: break;
    }
    return non_ammesso(e.tipo, stato_);
}

Esito Centos::su_finita(const Evento& e) { return non_ammesso(e.tipo, stato_); }

}  // namespace lascossa
