// Modalità 7 - Ghigliottina (deciso il 14/12).
// Un round = alcune coppie di parole (di solito 5) e una parola finale. Per ogni coppia il concorrente
// sceglie una parola: se è quella giusta diventa verde, se è sbagliata diventa rossa e la giusta si
// rivela. In ogni caso la parola giusta va nella colonna a destra: alla fine ci sono tutte, e sono gli
// indizi della parola finale. Poi parte il timer (2 minuti) e alla fine i conduttori rivelano la parola
// finale. Se la risposta è giusta lo dicono loro: l'app non giudica, non tiene turni né montepremi.
//
// SceltaRound -> (SCEGLI_CATEGORIA / PROSSIMA_DOMANDA) AttesaRound -> (MOSTRA_DOMANDA) CoppiaInGioco
// CoppiaInGioco -> (PROSSIMA_DOMANDA, a coppia conclusa) CoppiaInGioco successiva | ParoleComplete
// ParoleComplete -> (AVVIA_TIMER) Riflessione -> (TIMER_SCADUTO) TempoScaduto
// Riflessione | TempoScaduto -> (RIVELA) Rivelata
// Rivelata -> (SCEGLI_CATEGORIA / PROSSIMA_DOMANDA) AttesaRound | Finita
//
// Il round è bruciato quando va in onda la prima coppia (RC-13). Il Rivela della parola finale è lo
// stesso evento RIVELA di una coppia: i due non sono mai ammessi insieme, cambiano solo pulsante e grafica.
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "lascossa/ciclo_domanda.hpp"
#include "lascossa/modalita.hpp"
#include "lascossa/timer.hpp"

namespace lascossa {

struct CoppiaGhigliottina {
    std::array<std::string, 2> parole;  // a sinistra parola_a, a destra parola_b, come nel CSV
    int corretta = 0;                   // 0 = parola_a, 1 = parola_b
};

struct RoundGhigliottina {
    std::string nome;  // dal CSV: lo vede solo la plancia
    std::vector<CoppiaGhigliottina> coppie;
    std::string parola_finale;
};

class Ghigliottina final : public Modalita {
public:
    enum class Stato { SceltaRound, AttesaRound, CoppiaInGioco, ParoleComplete, Riflessione, TempoScaduto, Rivelata, Finita };

    Ghigliottina(std::vector<RoundGhigliottina> round, std::int64_t timer_ms);

    IdModalita id() const override { return IdModalita::Ghigliottina; }
    Esito gestisci(const Evento& e, Traccia* t) override;
    std::string_view nome_stato() const override { return nome(stato_); }
    std::unique_ptr<Modalita> clona() const override { return std::make_unique<Ghigliottina>(*this); }

    void pausa_timer(std::int64_t ora) override { timer_.pausa(ora); }
    void riprendi_timer(std::int64_t ora) override { timer_.riprendi(ora); }
    std::optional<std::int64_t> prossima_scadenza() const override { return timer_.prossima_scadenza(); }

    Stato stato() const { return stato_; }
    const std::vector<RoundGhigliottina>& round() const { return round_; }
    int round_corrente() const { return corrente_; }
    // Il round scelto (dall'attesa alla parola finale rivelata), nullptr altrimenti.
    const RoundGhigliottina* round_aperto() const;
    bool giocato(int r) const { return round_valido(r) && giocati_[static_cast<std::size_t>(r)]; }
    // Le coppie andate in onda nel round aperto, nell'ordine: l'ultima è quella in gioco in CoppiaInGioco.
    const std::vector<CicloDomanda>& coppie_giocate() const { return cicli_; }
    // Il ciclo della coppia in gioco; nullptr fuori da CoppiaInGioco.
    const CicloDomanda* coppia() const;
    // Parole già nella colonna: una per coppia conclusa.
    std::size_t parole_trovate() const;
    const TimerGioco& timer() const { return timer_; }
    std::int64_t timer_ms() const { return timer_ms_; }
    bool parola_finale_rivelata() const { return stato_ == Stato::Rivelata; }
    // Ora del server in cui è andata in onda la coppia in gioco: da lì il pubblico fa entrare le due parole (30/12).
    std::int64_t apertura_coppia_ms() const { return apertura_coppia_ms_; }

    static std::string_view nome(Stato s);

private:
    Esito su_scelta_round(const Evento& e, Traccia* t);
    Esito su_attesa_round(const Evento& e, Traccia* t);
    Esito su_coppia_in_gioco(const Evento& e, Traccia* t);
    Esito su_parole_complete(const Evento& e, Traccia* t);
    Esito su_riflessione(const Evento& e, Traccia* t);
    Esito su_tempo_scaduto(const Evento& e, Traccia* t);
    Esito su_rivelata(const Evento& e, Traccia* t);
    Esito su_finita(const Evento& e);

    Esito apri_round(int r, TipoEvento ev, Traccia* t);
    Esito prossimo_round(TipoEvento ev, Traccia* t);
    Esito prossima_coppia(const Evento& e, Traccia* t);
    void metti_in_onda_coppia(std::int64_t ora);
    std::optional<int> primo_non_giocato() const;
    bool round_valido(int i) const { return i >= 0 && i < static_cast<int>(round_.size()); }
    void vai(Stato nuovo, TipoEvento ev, Traccia* t);

    std::vector<RoundGhigliottina> round_;
    std::vector<bool> giocati_;
    std::int64_t timer_ms_;
    Stato stato_ = Stato::SceltaRound;
    int corrente_ = -1;
    std::vector<CicloDomanda> cicli_;
    std::int64_t apertura_coppia_ms_ = 0;
    TimerGioco timer_;
};

}  // namespace lascossa
