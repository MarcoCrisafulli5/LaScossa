// Modalità 6 - Centos (deciso il 07/12).
// Una manche dura 100 s: le domande vanno in onda una dopo l'altra, quando i conduttori premono
// "Prossima domanda". Il concorrente ha 5 s per rispondere: il timer dei 5 s lo avviano i conduttori
// e si può avviare al massimo due volte per domanda (secondo concorrente). La sua scadenza non cambia
// la domanda: serve a sala e conduttori per vedere che il tempo è finito. Chi risponde e se la
// risposta è giusta lo decidono i conduttori a voce: l'app non tiene turni né giudizi.
//
// Pronta -> (MOSTRA_DOMANDA) InCorso -> (TIMER_SCADUTO della manche) TempoScaduto
//                                    -> (PROSSIMA_DOMANDA sull'ultima) Finita
// TempoScaduto -> (MOSTRA_DOMANDA) InCorso: nuova manche con le domande non giocate.
//
// I due timer sono indipendenti: i 100 s non si fermano da soli (li congelano la Pausa generale e la
// pausa dei timer), i 5 s ripartono da capo con AVVIA_TIMER e tornano pieni e fermi con ogni domanda nuova.
// I 100 s partono ritardo_ms dopo che la domanda è in onda (20/12): la sala la legge prima che il tempo corra.
// Pausa dei timer (20/12): PAUSA_TIMER congela i due timer ma lascia cambiare domanda (PROSSIMA_DOMANDA);
// RIPRENDI_TIMER li fa ripartire. È indipendente dalla Pausa generale: i timer corrono solo se nessuna
// delle due è attiva.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "lascossa/modalita.hpp"
#include "lascossa/timer.hpp"

namespace lascossa {

struct DomandaCentos {
    std::string testo;
    std::string risposta;  // facoltativa (può essere vuota): la vede solo la plancia
};

class Centos final : public Modalita {
public:
    enum class Stato { Pronta, InCorso, TempoScaduto, Finita };

    Centos(std::vector<DomandaCentos> domande, std::int64_t manche_ms, std::int64_t tentativo_ms,
           int avvii_per_domanda, std::int64_t ritardo_ms = 0);

    IdModalita id() const override { return IdModalita::Centos; }
    Esito gestisci(const Evento& e, Traccia* t) override;
    std::string_view nome_stato() const override { return nome(stato_); }
    std::unique_ptr<Modalita> clona() const override { return std::make_unique<Centos>(*this); }

    void pausa_timer(std::int64_t ora) override;
    void riprendi_timer(std::int64_t ora) override;
    // La più vicina tra la scadenza della manche e quella dei 5 s.
    std::optional<std::int64_t> prossima_scadenza() const override;

    Stato stato() const { return stato_; }
    // La domanda in onda; nullptr fuori da InCorso.
    const DomandaCentos* domanda_in_onda() const;
    // La domanda che andrà in onda dopo (anteprima per la plancia); nullptr se non ce ne sono più.
    const DomandaCentos* prossima_domanda() const;
    std::size_t giocate() const { return prossima_; }  // domande già andate in onda
    std::size_t totale() const { return domande_.size(); }
    int manche() const { return manche_; }  // numero della manche in corso o appena finita, da 1 (0 in Pronta)
    int avvii() const { return avvii_; }    // avvii dei 5 s per la domanda in onda
    int avvii_per_domanda() const { return avvii_per_domanda_; }
    bool timer_in_pausa() const { return pausa_propria_; }  // pausa dei timer di Centos (non la generale)
    std::int64_t tentativo_ms() const { return tentativo_ms_; }
    const TimerGioco& timer_manche() const { return timer_manche_; }
    const TimerGioco& timer_tentativo() const { return timer_tentativo_; }

    static std::string_view nome(Stato s);

private:
    Esito su_pronta(const Evento& e, Traccia* t);
    Esito su_in_corso(const Evento& e, Traccia* t);
    Esito su_tempo_scaduto(const Evento& e, Traccia* t);
    Esito su_finita(const Evento& e);
    void nuova_manche(const Evento& e, Traccia* t);
    void metti_in_onda();
    void vai(Stato nuovo, TipoEvento ev, Traccia* t);

    std::vector<DomandaCentos> domande_;
    std::int64_t manche_ms_;
    std::int64_t tentativo_ms_;
    int avvii_per_domanda_;
    std::int64_t ritardo_ms_;
    Stato stato_ = Stato::Pronta;
    bool pausa_propria_ = false;   // PAUSA_TIMER
    bool pausa_generale_ = false;  // la serata è in pausa generale
    std::size_t prossima_ = 0;  // indice della prossima domanda da mandare in onda
    std::size_t corrente_ = 0;  // valido in InCorso
    int manche_ = 0;
    int avvii_ = 0;
    TimerGioco timer_manche_;
    TimerGioco timer_tentativo_;
};

}  // namespace lascossa
