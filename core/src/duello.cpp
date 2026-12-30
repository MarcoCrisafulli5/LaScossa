#include "lascossa/duello.hpp"

#include <array>
#include <string>
#include <utility>

namespace lascossa {

namespace {
constexpr std::string_view kMacchina = "Duello";

Esito non_ammesso(TipoEvento ev, Duello::Stato s) {
    return Esito::rifiuto(std::string(nome(ev)) + " non ammesso in " + std::string(Duello::nome(s)));
}

Esito non_si_usa(TipoEvento ev) { return Esito::rifiuto(std::string(nome(ev)) + " non si usa nei Duelli"); }

// Punteggiatura e spazi non ASCII che restano visibili come quelli ASCII (apostrofo tipografico, trattini…).
constexpr std::array<std::string_view, 10> kSegniVisibili = {
    "’", "‘", "–", "—", "«", "»", "“", "”", " ", "…",
};

// Generatore pseudocasuale scritto in casa (splitmix64): lo stesso seme dà lo stesso ordine delle
// lettere su ogni piattaforma, quindi il replay del registro è identico.
std::uint64_t splitmix(std::uint64_t& stato) {
    stato += 0x9E3779B97F4A7C15ULL;
    std::uint64_t z = stato;
    z = (z ^ (z >> 30U)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27U)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31U);
}
}  // namespace

std::string_view nome(EsitoParola e) {
    switch (e) {
        case EsitoParola::Giusta: return "giusta";
        case EsitoParola::Sbagliata: return "sbagliata";
        case EsitoParola::Rivelata: return "rivelata";
    }
    return "?";
}

std::vector<std::string> caratteri_utf8(std::string_view testo) {
    std::vector<std::string> r;
    std::size_t i = 0;
    while (i < testo.size()) {
        const auto c = static_cast<unsigned char>(testo[i]);
        std::size_t n = 1;
        if ((c >> 5U) == 0x6U) n = 2;
        else if ((c >> 4U) == 0xEU) n = 3;
        else if ((c >> 3U) == 0x1EU) n = 4;
        n = std::min(n, testo.size() - i);
        r.emplace_back(testo.substr(i, n));
        i += n;
    }
    return r;
}

bool da_indovinare(std::string_view carattere) {
    if (carattere.size() == 1) {
        const char c = carattere[0];
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
    }
    return std::find(kSegniVisibili.begin(), kSegniVisibili.end(), carattere) == kSegniVisibili.end();
}

Duello::Duello(const Configurazione& cfg, const Contenuti& contenuti)
    : cfg_(cfg.duelli),
      parole_(contenuti.duelli),
      concorrenti_(contenuti.concorrenti),
      orologi_{OrologioDuello(cfg_.orologio_ms), OrologioDuello(cfg_.orologio_ms)},
      lettera_(cfg_.lettera_ms) {}

std::string_view Duello::nome(Stato s) {
    switch (s) {
        case Stato::SceltaDuellanti: return "SceltaDuellanti";
        case Stato::Pronti: return "Pronti";
        case Stato::ParolaInGioco: return "ParolaInGioco";
        case Stato::Finito: return "Finito";
        case Stato::ParoleFinite: return "ParoleFinite";
    }
    return "?";
}

bool Duello::visibile(std::size_t i) const {
    if (i >= caratteri_.size()) return false;
    if (rivelata_ || !da_indovinare(caratteri_[i])) return true;
    const auto fine = ordine_.begin() + static_cast<std::ptrdiff_t>(scoperte_);
    return std::find(ordine_.begin(), fine, i) != fine;
}

int Duello::prossima_lettera() const {
    if (stato_ != Stato::ParolaInGioco || scoperte_ >= ordine_.size()) return -1;
    return static_cast<int>(ordine_[scoperte_]);
}

std::string Duello::parola_disponibile() const {
    for (const ParolaDuello& p : parole_) {
        if (std::find(giocate_.begin(), giocate_.end(), p.parola) == giocate_.end()) return p.parola;
    }
    return {};
}

std::optional<std::int64_t> Duello::prossima_scadenza() const {
    if (pausa_ || stato_ != Stato::ParolaInGioco || palla_ < 0) return std::nullopt;
    const auto a = orologio(palla_).scadenza();
    const auto b = lettera_.scadenza();
    if (a && b) return std::min(*a, *b);
    return a ? a : b;
}

void Duello::vai(Stato nuovo, TipoEvento ev, Traccia* t) {
    traccia(t, kMacchina, nome(stato_), ev, nome(nuovo));
    stato_ = nuovo;
}

void Duello::ricomincia() {
    duellanti_ = {-1, -1};
    palla_ = -1;
    orologi_ = {OrologioDuello(cfg_.orologio_ms), OrologioDuello(cfg_.orologio_ms)};
    lettera_ = OrologioDuello(cfg_.lettera_ms);
    riprendi_orologio_ = false;
    riprendi_lettera_ = false;
    corrente_ = -1;
    caratteri_.clear();
    ordine_.clear();
    scoperte_ = 0;
    rivelata_ = false;
    ultimo_esito_.reset();
    vincitore_ = -1;
}

int Duello::indice_parola(const Evento& e, std::string& motivo) const {
    if (e.testo.empty()) {
        motivo = "manca la parola: la sceglie il server";
        return -1;
    }
    for (std::size_t i = 0; i < parole_.size(); ++i) {
        if (parole_[i].parola != e.testo) continue;
        if (std::find(giocate_.begin(), giocate_.end(), e.testo) != giocate_.end()) {
            motivo = "la parola \"" + e.testo + "\" è già andata in onda";
            return -1;
        }
        return static_cast<int>(i);
    }
    motivo = "la parola \"" + e.testo + "\" non è in mod8_duelli.csv";
    return -1;
}

void Duello::metti_in_onda(int indice, int seme, std::int64_t ora, std::int64_t ritardo_ms) {
    corrente_ = indice;
    caratteri_ = caratteri_utf8(parole_[static_cast<std::size_t>(indice)].parola);
    ordine_.clear();
    for (std::size_t i = 0; i < caratteri_.size(); ++i) {
        if (da_indovinare(caratteri_[i])) ordine_.push_back(i);
    }
    // L'iniziale resta prima (si vede da subito); le altre in ordine casuale (Fisher-Yates) con il seme
    // scritto nell'evento.
    std::uint64_t stato = static_cast<std::uint32_t>(seme);
    for (std::size_t i = ordine_.size(); i > 2; --i) {
        const auto j = 1 + static_cast<std::size_t>(splitmix(stato) % (i - 1));
        std::swap(ordine_[i - 1], ordine_[j]);
    }
    // Mai l'ultima lettera da sola: con una parola di una lettera nemmeno l'iniziale.
    scoperte_ = ordine_.size() > 1 ? 1 : 0;
    rivelata_ = false;
    giocate_.push_back(parole_[static_cast<std::size_t>(indice)].parola);
    lettera_.ricarica(cfg_.seconda_lettera_ms);
    if (scoperte_ + 1 < ordine_.size()) lettera_.avvia(ora, ritardo_ms);
}

Esito Duello::chiudi_parola(const Evento& e, EsitoParola esito, Traccia* t) {
    int indice = -1;
    if (!e.testo.empty()) {  // testo vuoto: il server non ha più parole da dare
        std::string motivo;
        indice = indice_parola(e, motivo);
        if (indice < 0) return Esito::rifiuto(motivo);
    }
    const int chi = palla_;
    orologi_[static_cast<std::size_t>(chi)].ferma(e.t_ms);
    lettera_.ferma(e.t_ms);
    ultimo_esito_ = UltimoEsito{esito, chi, e.t_ms, parola()->parola};
    rivelata_ = true;
    palla_ = 1 - chi;
    if (indice < 0) {
        vai(Stato::ParoleFinite, e.tipo, t);
        return Esito::ok();
    }
    // La parola chiusa resta a schermo per il cambio: l'orologio dell'altro e le lettere partono dopo,
    // e dopo il cambio la definizione nuova resta ferma ancora ritardo_ms (20/12).
    const std::int64_t ritardo = cfg_.cambio_parola_ms + cfg_.ritardo_ms;
    metti_in_onda(indice, e.arg, e.t_ms, ritardo);
    orologi_[static_cast<std::size_t>(palla_)].avvia(e.t_ms, ritardo);
    traccia(t, kMacchina, nome(stato_), e.tipo, nome(stato_));
    return Esito::ok();
}

Esito Duello::gestisci(const Evento& e, Traccia* t) {
    switch (e.tipo) {
        case TipoEvento::PausaGenerale:
        case TipoEvento::RiprendiGenerale: return pausa(e, t);
        case TipoEvento::FineModalita: break;  // chiudere il duello si può anche in pausa
        case TipoEvento::ScegliCategoria:
        case TipoEvento::MostraDomanda:
        case TipoEvento::ConfermaGiusta:
        case TipoEvento::ConfermaSbagliata:
        case TipoEvento::Rivela:
        case TipoEvento::TimerScaduto:
            if (pausa_) return Esito::rifiuto("duello in pausa generale");
            break;
        case TipoEvento::PassaTurno:
            return Esito::rifiuto("nei Duelli la palla passa da sola a ogni risposta");
        case TipoEvento::AvviaSerata:
        case TipoEvento::ScegliModalita:
        case TipoEvento::ChiudiSerata:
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
        case TipoEvento::AvviaTimer:
        case TipoEvento::PausaTimer:
        case TipoEvento::RiprendiTimer:
        case TipoEvento::MostraElenco:
        case TipoEvento::Annulla: return non_si_usa(e.tipo);
    }
    switch (stato_) {
        case Stato::SceltaDuellanti: return su_scelta_duellanti(e, t);
        case Stato::Pronti: return su_pronti(e, t);
        case Stato::ParolaInGioco: return su_parola_in_gioco(e, t);
        case Stato::Finito:
        case Stato::ParoleFinite: return su_concluso(e, t);
    }
    return Esito::rifiuto("stato sconosciuto");
}

// Pausa generale del duello: congela l'orologio di chi ha la palla e il conto delle lettere.
Esito Duello::pausa(const Evento& e, Traccia* t) {
    if (e.tipo == TipoEvento::PausaGenerale) {
        if (pausa_) return Esito::rifiuto("già in pausa");
        pausa_ = true;
        riprendi_orologio_ = palla_ >= 0 && orologio(palla_).corre();
        riprendi_lettera_ = lettera_.corre();
        if (palla_ >= 0) orologi_[static_cast<std::size_t>(palla_)].ferma(e.t_ms);
        lettera_.ferma(e.t_ms);
    } else {
        if (!pausa_) return Esito::rifiuto("non in pausa");
        pausa_ = false;
        if (riprendi_orologio_) orologi_[static_cast<std::size_t>(palla_)].avvia(e.t_ms);
        if (riprendi_lettera_) lettera_.avvia(e.t_ms);
        riprendi_orologio_ = false;
        riprendi_lettera_ = false;
    }
    traccia(t, kMacchina, nome(stato_), e.tipo, nome(stato_));
    return Esito::ok();
}

// SceltaDuellanti: il primo concorrente scelto va a sinistra, il secondo a destra.
Esito Duello::su_scelta_duellanti(const Evento& e, Traccia* t) {
    switch (e.tipo) {
        case TipoEvento::ScegliCategoria:
            if (e.arg < 0 || e.arg >= static_cast<int>(concorrenti_.size())) {
                return Esito::rifiuto("concorrente " + std::to_string(e.arg) + " inesistente");
            }
            if (duellanti_[0] < 0) {
                duellanti_[0] = e.arg;
                traccia(t, kMacchina, nome(stato_), e.tipo, nome(stato_));
                return Esito::ok();
            }
            if (e.arg == duellanti_[0]) {
                return Esito::rifiuto(concorrenti_[static_cast<std::size_t>(e.arg)].nome + " è già a sinistra");
            }
            duellanti_[1] = e.arg;
            vai(Stato::Pronti, e.tipo, t);
            return Esito::ok();
        case TipoEvento::FineModalita:
            if (duellanti_[0] < 0) return Esito::rifiuto("nessun duello da chiudere");
            ricomincia();
            traccia(t, kMacchina, nome(stato_), e.tipo, nome(stato_));
            return Esito::ok();
        case TipoEvento::MostraDomanda:
        case TipoEvento::ConfermaGiusta:
        case TipoEvento::ConfermaSbagliata:
        case TipoEvento::Rivela:
        case TipoEvento::TimerScaduto:
        case TipoEvento::AvviaSerata:
        case TipoEvento::ScegliModalita:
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
        case TipoEvento::PassaTurno:
        case TipoEvento::AvviaTimer:
        case TipoEvento::PausaTimer:
        case TipoEvento::RiprendiTimer:
        case TipoEvento::MostraElenco:
        case TipoEvento::Annulla: break;
    }
    return non_ammesso(e.tipo, stato_);
}

// Pronti: il pubblico vede i due duellanti con gli orologi pieni. "Via" mette in onda la prima parola
// e fa partire l'orologio della sinistra.
Esito Duello::su_pronti(const Evento& e, Traccia* t) {
    switch (e.tipo) {
        case TipoEvento::MostraDomanda: {
            std::string motivo;
            const int indice = indice_parola(e, motivo);
            if (indice < 0) return Esito::rifiuto(motivo);
            palla_ = 0;
            // La definizione compare subito; orologio e lettere partono ritardo_ms dopo (20/12).
            orologi_[0].avvia(e.t_ms, cfg_.ritardo_ms);
            metti_in_onda(indice, e.arg, e.t_ms, cfg_.ritardo_ms);
            vai(Stato::ParolaInGioco, e.tipo, t);
            return Esito::ok();
        }
        case TipoEvento::FineModalita:
            ricomincia();
            vai(Stato::SceltaDuellanti, e.tipo, t);
            return Esito::ok();
        case TipoEvento::ScegliCategoria:
        case TipoEvento::ConfermaGiusta:
        case TipoEvento::ConfermaSbagliata:
        case TipoEvento::Rivela:
        case TipoEvento::TimerScaduto:
        case TipoEvento::AvviaSerata:
        case TipoEvento::ScegliModalita:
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
        case TipoEvento::PassaTurno:
        case TipoEvento::AvviaTimer:
        case TipoEvento::PausaTimer:
        case TipoEvento::RiprendiTimer:
        case TipoEvento::MostraElenco:
        case TipoEvento::Annulla: break;
    }
    return non_ammesso(e.tipo, stato_);
}

Esito Duello::su_parola_in_gioco(const Evento& e, Traccia* t) {
    switch (e.tipo) {
        case TipoEvento::ConfermaSbagliata:
            // Deciso il 20/12: una risposta sbagliata non si segna. Chi ha la palla continua a provare con il
            // suo orologio che corre; la palla passa solo con la risposta giusta o "Rivela la parola".
            return Esito::rifiuto("nei Duelli una risposta sbagliata non si segna: chi ha la palla continua a provare");
        case TipoEvento::ConfermaGiusta: return chiudi_parola(e, EsitoParola::Giusta, t);
        case TipoEvento::Rivela: return chiudi_parola(e, EsitoParola::Rivelata, t);
        case TipoEvento::TimerScaduto:
            // Se scadono insieme vince l'orologio: il duello è finito.
            if (orologio(palla_).scaduto(e.t_ms)) {
                orologi_[static_cast<std::size_t>(palla_)].ferma(e.t_ms);
                lettera_.ferma(e.t_ms);
                vincitore_ = 1 - palla_;
                rivelata_ = true;
                vai(Stato::Finito, e.tipo, t);
                return Esito::ok();
            }
            if (lettera_.scaduto(e.t_ms)) {
                ++scoperte_;
                lettera_.ricarica(cfg_.lettera_ms);
                if (scoperte_ + 1 < ordine_.size()) lettera_.avvia(e.t_ms);  // mai l'ultima da sola
                traccia(t, kMacchina, nome(stato_), e.tipo, nome(stato_));
                return Esito::ok();
            }
            return Esito::rifiuto("nessun timer è ancora scaduto");
        case TipoEvento::FineModalita:
            ricomincia();
            vai(Stato::SceltaDuellanti, e.tipo, t);
            return Esito::ok();
        case TipoEvento::ScegliCategoria:
        case TipoEvento::MostraDomanda:
        case TipoEvento::AvviaSerata:
        case TipoEvento::ScegliModalita:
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
        case TipoEvento::PassaTurno:
        case TipoEvento::AvviaTimer:
        case TipoEvento::PausaTimer:
        case TipoEvento::RiprendiTimer:
        case TipoEvento::MostraElenco:
        case TipoEvento::Annulla: break;
    }
    return non_ammesso(e.tipo, stato_);
}

// Finito (un orologio a zero) e ParoleFinite: si torna alla scelta per il prossimo duello.
Esito Duello::su_concluso(const Evento& e, Traccia* t) {
    switch (e.tipo) {
        case TipoEvento::FineModalita:
            ricomincia();
            vai(Stato::SceltaDuellanti, e.tipo, t);
            return Esito::ok();
        case TipoEvento::ScegliCategoria:
        case TipoEvento::MostraDomanda:
        case TipoEvento::ConfermaGiusta:
        case TipoEvento::ConfermaSbagliata:
        case TipoEvento::Rivela:
        case TipoEvento::TimerScaduto:
        case TipoEvento::AvviaSerata:
        case TipoEvento::ScegliModalita:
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
        case TipoEvento::PassaTurno:
        case TipoEvento::AvviaTimer:
        case TipoEvento::PausaTimer:
        case TipoEvento::RiprendiTimer:
        case TipoEvento::MostraElenco:
        case TipoEvento::Annulla: break;
    }
    return non_ammesso(e.tipo, stato_);
}

}  // namespace lascossa
