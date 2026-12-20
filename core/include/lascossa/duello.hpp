// Duelli (deciso il 15/12): una partita a parte, con plancia, pubblico, registro e Annulla propri.
// Si prepara in background mentre la serata va avanti (anche a metà di una modalità); in sala basta
// passare alla scheda del pubblico del duello.
//
// Due concorrenti, sinistra e destra, con nome e foto. Una parola alla volta: il pubblico vede la
// definizione e le caselle della parola. Corre solo l'orologio di chi ha la palla (orologi a scalare
// come negli scacchi), a partire da ritardo_ms dopo che la definizione è comparsa (20/12). L'iniziale
// della parola si vede da subito (deciso il 15/12); dopo seconda_lettera_ms di gioco si scopre una seconda
// lettera e poi una ogni lettera_ms, in posizione casuale, fino alla penultima: l'ultima la scopre solo il
// conduttore con "Rivela la parola". Una risposta sbagliata non si segna (20/12): chi ha la palla continua
// a provare finché indovina, rivela o finisce il tempo.
//
//   SceltaDuellanti -(SCEGLI_CATEGORIA i: prima la sinistra, poi la destra)-> Pronti
//   Pronti -(MOSTRA_DOMANDA "Via")-> ParolaInGioco, palla alla sinistra
//   ParolaInGioco:
//     CONFERMA_GIUSTA / RIVELA -> la palla passa all'altro con una parola nuova; la parola appena chiusa
//                                 resta a schermo cambio_parola_ms con gli orologi fermi, poi la definizione
//                                 nuova ritardo_ms prima che l'orologio parta (senza parole nuove -> ParoleFinite)
//     (CONFERMA_SBAGLIATA rifiutato dal 20/12)
//     TIMER_SCADUTO -> una lettera, oppure (orologio a zero) Finito: vince l'altro
//   Finito / ParoleFinite / Pronti / ParolaInGioco -(FINE_MODALITA)-> SceltaDuellanti
//
// La parola la sceglie a caso la Regia (server) tra quelle mai usate e la scrive nell'evento (testo),
// con il seme che decide l'ordine delle lettere (arg): il replay del registro è identico.
// Pausa generale propria: congela l'orologio di chi ha la palla e il conto delle lettere.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "lascossa/esito.hpp"
#include "lascossa/eventi.hpp"
#include "lascossa/partita.hpp"
#include "lascossa/serata.hpp"

namespace lascossa {

// Orologio a scalare: conserva il tempo che resta e, quando corre, scala a partire da `partenza`
// (che può essere nel futuro: dopo una giusta l'orologio dell'altro parte dopo il cambio parola).
// Non legge l'orologio: l'ora arriva dagli eventi.
class OrologioDuello {
public:
    OrologioDuello() = default;
    explicit OrologioDuello(std::int64_t durata_ms) : residuo_(durata_ms) {}

    void avvia(std::int64_t ora, std::int64_t ritardo_ms = 0) {
        if (corre_) return;
        corre_ = true;
        partenza_ = ora + ritardo_ms;
    }
    void ferma(std::int64_t ora) {
        if (!corre_) return;
        residuo_ = std::max<std::int64_t>(0, residuo_ - std::max<std::int64_t>(0, ora - partenza_));
        corre_ = false;
    }
    void ricarica(std::int64_t ms) {
        residuo_ = ms;
        corre_ = false;
    }

    bool corre() const { return corre_; }
    // Tempo che resta; se corre, quello che restava alla partenza (i browser scalano da partenza_ms).
    std::int64_t residuo_ms() const { return residuo_; }
    std::int64_t partenza_ms() const { return partenza_; }
    std::optional<std::int64_t> scadenza() const {
        return corre_ ? std::optional<std::int64_t>(partenza_ + residuo_) : std::nullopt;
    }
    bool scaduto(std::int64_t ora) const { return corre_ && ora >= partenza_ + residuo_; }

private:
    std::int64_t residuo_ = 0;
    bool corre_ = false;
    std::int64_t partenza_ = 0;
};

enum class EsitoParola { Giusta, Sbagliata, Rivelata };
std::string_view nome(EsitoParola e);

// Divide un testo UTF-8 in caratteri (un carattere = un punto di codice, anche accentato).
std::vector<std::string> caratteri_utf8(std::string_view testo);
// Vero per una lettera o una cifra da nascondere; falso per spazi, apostrofi, trattini e punteggiatura,
// che restano visibili fin dall'inizio.
bool da_indovinare(std::string_view carattere);

class Duello {
public:
    enum class Stato { SceltaDuellanti, Pronti, ParolaInGioco, Finito, ParoleFinite };

    // L'ultima risposta o rivela, per il pubblico (lampo rosso, parola verde durante il cambio).
    struct UltimoEsito {
        EsitoParola tipo = EsitoParola::Sbagliata;
        int lato = -1;  // chi aveva la palla: 0 sinistra, 1 destra
        std::int64_t t_ms = 0;
        std::string parola;  // la parola chiusa (giusta o rivelata); vuota per una sbagliata
    };

    Duello(const Configurazione& cfg, const Contenuti& contenuti);

    Esito gestisci(const Evento& e, Traccia* t);
    // La più vicina tra la scadenza dell'orologio che corre e la prossima lettera (nullopt in pausa).
    std::optional<std::int64_t> prossima_scadenza() const;

    Stato stato() const { return stato_; }
    std::string_view nome_stato() const { return nome(stato_); }
    bool in_pausa() const { return pausa_; }
    const ConfigDuelli& configurazione() const { return cfg_; }
    const std::vector<Concorrente>& concorrenti() const { return concorrenti_; }
    const std::vector<ParolaDuello>& parole() const { return parole_; }
    // Indice in concorrenti() del duellante di quel lato (0 sinistra, 1 destra), -1 se non scelto.
    int duellante(int lato) const { return duellanti_[static_cast<std::size_t>(lato)]; }
    int palla() const { return palla_; }  // -1 prima del "Via"
    const OrologioDuello& orologio(int lato) const { return orologi_[static_cast<std::size_t>(lato)]; }
    const OrologioDuello& timer_lettera() const { return lettera_; }
    // La parola in gioco (o l'ultima, a duello finito); nullptr se nessuna.
    const ParolaDuello* parola() const { return corrente_ < 0 ? nullptr : &parole_[static_cast<std::size_t>(corrente_)]; }
    const std::vector<std::string>& caratteri() const { return caratteri_; }
    // Vero se il carattere i è visibile al pubblico (non da indovinare, scoperto o parola rivelata).
    bool visibile(std::size_t i) const;
    // Indice del carattere che si scoprirà come prossima lettera; -1 se nessuno.
    int prossima_lettera() const;
    std::size_t lettere() const { return ordine_.size(); }  // lettere da indovinare della parola
    std::size_t scoperte() const { return scoperte_; }
    const std::optional<UltimoEsito>& ultimo_esito() const { return ultimo_esito_; }
    int vincitore() const { return vincitore_; }  // lato del vincitore in Finito, altrimenti -1
    const std::vector<std::string>& giocate() const { return giocate_; }  // parole andate in onda
    // Una parola dei contenuti non ancora andata in onda (per provare gli eventi ammessi); vuota se finite.
    std::string parola_disponibile() const;

    static std::string_view nome(Stato s);

private:
    Esito su_scelta_duellanti(const Evento& e, Traccia* t);
    Esito su_pronti(const Evento& e, Traccia* t);
    Esito su_parola_in_gioco(const Evento& e, Traccia* t);
    Esito su_concluso(const Evento& e, Traccia* t);
    Esito pausa(const Evento& e, Traccia* t);
    // Controlla la parola scritta dalla Regia nell'evento; -1 e motivo se non va bene.
    int indice_parola(const Evento& e, std::string& motivo) const;
    // Mette in onda la parola `indice` (già controllata): lettere coperte, ordine dal seme, conto delle
    // lettere che parte dopo `ritardo_ms`.
    void metti_in_onda(int indice, int seme, std::int64_t ora, std::int64_t ritardo_ms);
    // Giusta o rivela: chiude la parola e passa la palla all'altro con una parola nuova.
    Esito chiudi_parola(const Evento& e, EsitoParola esito, Traccia* t);
    void ricomincia();  // torna a SceltaDuellanti (le parole giocate restano bruciate)
    void vai(Stato nuovo, TipoEvento ev, Traccia* t);

    ConfigDuelli cfg_;
    std::vector<ParolaDuello> parole_;
    std::vector<Concorrente> concorrenti_;
    Stato stato_ = Stato::SceltaDuellanti;
    bool pausa_ = false;
    bool riprendi_orologio_ = false;  // cosa correva quando è arrivata la pausa generale
    bool riprendi_lettera_ = false;
    std::array<int, 2> duellanti_{-1, -1};
    int palla_ = -1;
    std::array<OrologioDuello, 2> orologi_{};
    OrologioDuello lettera_;
    int corrente_ = -1;
    std::vector<std::string> caratteri_;
    std::vector<std::size_t> ordine_;  // indici dei caratteri da indovinare, nell'ordine in cui si scoprono
    std::size_t scoperte_ = 0;
    bool rivelata_ = false;
    std::optional<UltimoEsito> ultimo_esito_;
    int vincitore_ = -1;
    std::vector<std::string> giocate_;
};

extern template class PartitaDi<Duello>;

// La partita dei duelli: registro e Annulla separati da quelli della serata.
class PartitaDuello : public PartitaDi<Duello> {
public:
    using PartitaDi<Duello>::PartitaDi;
    const Duello& duello() const { return radice(); }
};

}  // namespace lascossa
