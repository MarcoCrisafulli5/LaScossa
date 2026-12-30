// Macchina a stati della serata: livello più alto.
// Lobby -> SceltaModalita -> InGioco(modalità) -> SceltaModalita -> ... -> Chiusa
// Pausa generale, blackout, riquadro punteggio e montepremi della Ghigliottina valgono in ogni stato tranne Chiusa.
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "lascossa/centos.hpp"
#include "lascossa/date.hpp"
#include "lascossa/esa.hpp"
#include "lascossa/esito.hpp"
#include "lascossa/estas.hpp"
#include "lascossa/ghigliottina.hpp"
#include "lascossa/lascossa.hpp"
#include "lascossa/modalita.hpp"
#include "lascossa/triello.hpp"

namespace lascossa {

// Parametri della modalità 1. Le altre modalità avranno la loro struct.
struct ConfigEstas {
    // RC-06: dopo la conferma il pubblico tiene la selezione gialla per questo tempo, poi mostra
    // verde o rosso. Solo presentazione: la macchina a stati non lo usa, viaggia nelle viste.
    int attesa_esito_ms = 2000;
};

// Parametri della modalità 2 (config.json: esa.letturaIndizioMs, esa.timerRispostaSec; dal 29/12 in millisecondi,
// prima esa.tempoLetturaIndizioSec in secondi).
struct ConfigEsa {
    int lettura_indizio_ms = 1500;  // ogni quanto compare un indizio (29/12: 3000 -> 1500)
    int timer_risposta_ms = 30000;  // conto alla rovescia dopo il terzo indizio
};

// Parametri della modalità 3 (config.json: date.attesaEsitoMs, date.comparsaAnnoMs). Solo presentazione:
// la macchina a stati non li usa, viaggiano nelle viste.
struct ConfigDate {
    int attesa_esito_ms = 2000;   // suspense come in Estas (RC-06)
    int comparsa_anno_ms = 1000;  // all'apertura del round gli anni compaiono uno ogni comparsa_anno_ms
};

// Parametri della modalità 4 (config.json: lascossa.attesaEsitoMs, lascossa.comparsaAlternativaMs).
// Solo presentazione: la macchina a stati non li usa, viaggiano nelle viste.
struct ConfigLaScossa {
    int attesa_esito_ms = 2500;          // suspense più lunga: è la modalità che dà il nome al gioco
    int comparsa_alternativa_ms = 800;   // con "Mostra alternative" compaiono una ogni comparsa_alternativa_ms (20/12: 300 -> 800)
};

// Parametri della modalità 5 (config.json: triello.attesaEsitoMs, triello.comparsaAlternativaMs).
// Solo presentazione: la macchina a stati non li usa, viaggiano nelle viste.
struct ConfigTriello {
    int attesa_esito_ms = 2000;         // suspense come in Estas e Date (RC-06)
    int comparsa_alternativa_ms = 1000;  // con "Mostra domanda" le 4 alternative compaiono una alla volta, la prima
                                         // un intervallo dopo la domanda (29/12: 400 -> 1000)
};

// Parametri della modalità 6 (config.json: centos.durataSec, centos.tentativoSec, centos.avviiPerDomanda,
// centos.ritardoAvvioMs).
struct ConfigCentos {
    int manche_ms = 100000;     // durata di una manche: la congelano solo la pausa generale e la pausa dei timer
    int tentativo_ms = 5000;    // tempo del concorrente, avviato dalla plancia
    int avvii_per_domanda = 2;  // quante volte si possono avviare i 5 s sulla stessa domanda
    int ritardo_ms = 1500;      // la manche parte questo tempo dopo che la prima domanda è in onda (20/12)
};

// Parametri della modalità 7 (config.json: ghigliottina.timerSec, ghigliottina.attesaEsitoMs,
// ghigliottina.comparsaParolaMs).
struct ConfigGhigliottina {
    int timer_ms = 120000;      // tempo per trovare la parola finale, avviato dalla plancia
    int attesa_esito_ms = 2000;  // suspense dopo la scelta di una parola (RC-06); solo presentazione
    int comparsa_parola_ms = 800;  // la seconda parola della coppia entra questo tempo dopo la prima (30/12)
};

// Parametri dei Duelli (config.json: duelli.timerSec, duelli.secondaLetteraSec, duelli.lettereOgniSec,
// duelli.cambioParolaMs, duelli.ritardoTimerMs).
// Li usa la partita del duello (duello.hpp), non la serata.
struct ConfigDuelli {
    int orologio_ms = 60000;      // tempo di ciascun orologio a scalare
    int seconda_lettera_ms = 3000;  // l'iniziale si vede subito, la seconda lettera dopo seconda_lettera_ms
    int lettera_ms = 2000;          // poi una lettera ogni lettera_ms di gioco sulla parola
    int cambio_parola_ms = 1500;  // dopo una giusta o un rivela: parola ferma a schermo, orologi fermi
    int ritardo_ms = 1000;        // quando compare una definizione, orologio e lettere partono dopo (20/12)
};

// Contenuti dei Duelli (contenuti/mod8_duelli.csv e contenuti/concorrenti.csv).
struct ParolaDuello {
    std::string parola;  // da indovinare: al pubblico arrivano solo le lettere scoperte
    std::string definizione;
};

struct Concorrente {
    std::string nome;
    std::string foto;  // nome del file in dati/foto/; vuoto se manca (il pubblico mostra le iniziali)
};

struct Configurazione {
    int numero_concorrenti = 4;
    ConfigEstas estas;
    ConfigEsa esa;
    ConfigDate date;
    ConfigLaScossa lascossa;
    ConfigTriello triello;
    ConfigCentos centos;
    ConfigGhigliottina ghigliottina;
    ConfigDuelli duelli;
};

struct Contenuti {
    std::vector<CategoriaEstas> estas;
    std::vector<FraseEsa> esa;
    std::vector<RoundDate> date;
    std::vector<RoundScossa> lascossa;
    std::vector<MateriaTriello> triello;
    std::vector<DomandaCentos> centos;
    std::vector<RoundGhigliottina> ghigliottina;
    std::vector<ParolaDuello> duelli;
    std::vector<Concorrente> concorrenti;
};

class Serata {
public:
    enum class Stato { Lobby, SceltaModalita, InGioco, Chiusa };

    Serata(Configurazione cfg, Contenuti contenuti);
    // Copia profonda (clona la modalità attiva): usata per provare un evento senza applicarlo.
    Serata(const Serata& altra);
    Serata& operator=(const Serata&) = delete;

    Esito gestisci(const Evento& e, Traccia* t);

    // Una modalità è disponibile quando la sua macchina a stati è implementata. I Duelli non lo sono
    // mai: si giocano in una partita a parte, dalla plancia del duello (deciso il 15/12).
    static bool disponibile(IdModalita m);

    const Configurazione& configurazione() const { return cfg_; }
    const Contenuti& contenuti() const { return contenuti_; }
    Stato stato() const { return stato_; }
    bool in_pausa() const { return pausa_; }
    bool blackout() const { return blackout_; }
    bool riquadro_visibile() const { return riquadro_visibile_; }
    const std::string& riquadro_testo() const { return riquadro_testo_; }
    // Montepremi della Ghigliottina in euro (0 = nessuno): solo grafica, lo dimezzano le viste (30/12).
    std::int64_t montepremi() const { return montepremi_; }
    const Modalita* modalita() const { return modalita_.get(); }
    const std::vector<IdModalita>& giocate() const { return giocate_; }
    // Quando scade il prossimo timer di gioco, se ne corre uno (nullopt in pausa generale).
    std::optional<std::int64_t> prossima_scadenza() const;

    static std::string_view nome(Stato s);

private:
    Esito su_lobby(const Evento& e, Traccia* t);
    Esito su_scelta_modalita(const Evento& e, Traccia* t);
    Esito su_in_gioco(const Evento& e, Traccia* t);
    Esito su_chiusa(const Evento& e);
    Esito globale(const Evento& e, Traccia* t);  // pausa e blackout

    std::unique_ptr<Modalita> crea_modalita(int id) const;
    void vai(Stato nuovo, TipoEvento ev, Traccia* t);

    Configurazione cfg_;
    Contenuti contenuti_;
    Stato stato_ = Stato::Lobby;
    bool pausa_ = false;
    bool blackout_ = false;
    bool riquadro_visibile_ = false;
    std::string riquadro_testo_;
    std::int64_t montepremi_ = 0;
    std::unique_ptr<Modalita> modalita_;
    std::vector<IdModalita> giocate_;
};

}  // namespace lascossa
