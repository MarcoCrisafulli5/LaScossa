// Modalità 3 - Date.
// Un round sono 4 anni (es. 1914, 1939, 1945, 1968) e una serie di domande la cui risposta è uno
// di quegli anni. L'anno sbagliato diventa rosso e resta rosso: si riprova sulla stessa domanda
// finché qualcuno indovina (o il conduttore rivela). Si passa alla domanda successiva solo a
// domanda conclusa; gli anni cambiano solo con il cambio round. Il nome del round sono i suoi anni.
//
// SceltaRound -> (SCEGLI_CATEGORIA) AttesaDomanda -> (MOSTRA_DOMANDA) DomandaInGioco
//             -> (PROSSIMA_DOMANDA) AttesaDomanda ... -> RoundFinito
//
// In AttesaDomanda il pubblico vede solo i 4 anni (all'apertura del round compaiono uno alla volta,
// li svela il browser); la plancia vede già la domanda in arrivo. Niente turni: chi risponde lo
// decidono i conduttori (deciso il 03/12).
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "lascossa/ciclo_domanda.hpp"
#include "lascossa/modalita.hpp"

namespace lascossa {

inline constexpr std::size_t kAnniDate = 4;

struct DomandaDate {
    std::string testo;
    int corretta = 0;  // indice (0..3) dell'anno giusto tra gli anni del round
};

struct RoundDate {
    std::array<std::string, kAnniDate> anni;  // come scritti nel CSV, nell'ordine del CSV
    std::vector<DomandaDate> domande;
};

// Nome del round per la plancia: i suoi anni, es. "1914 · 1939 · 1945 · 1968".
std::string nome_round(const RoundDate& r);

class Date final : public Modalita {
public:
    enum class Stato { SceltaRound, AttesaDomanda, DomandaInGioco, RoundFinito };

    explicit Date(std::vector<RoundDate> round);

    IdModalita id() const override { return IdModalita::Date; }
    Esito gestisci(const Evento& e, Traccia* t) override;
    std::string_view nome_stato() const override { return nome(stato_); }
    std::unique_ptr<Modalita> clona() const override { return std::make_unique<Date>(*this); }

    Stato stato() const { return stato_; }
    const std::vector<RoundDate>& round() const { return round_; }
    int round_corrente() const { return corrente_; }
    // La domanda in gioco (DomandaInGioco), nullptr altrimenti.
    const DomandaDate* domanda_corrente() const;
    // In AttesaDomanda: la domanda che MOSTRA_DOMANDA porterà in gioco (anteprima per la plancia).
    const DomandaDate* prossima_domanda() const;
    const CicloDomanda* domanda() const { return domanda_ ? &*domanda_ : nullptr; }
    // Domande del round già portate in gioco (compresa quella corrente).
    std::size_t giocate(int r) const { return round_valido(r) ? prossima_[static_cast<std::size_t>(r)] : 0; }
    // Ora dell'evento che ha aperto il round corrente: da lì il browser fa comparire gli anni.
    std::int64_t apertura_round_ms() const { return apertura_ms_; }

    static std::string_view nome(Stato s);

private:
    Esito su_scelta_round(const Evento& e, Traccia* t);
    Esito su_attesa_domanda(const Evento& e, Traccia* t);
    Esito su_domanda_in_gioco(const Evento& e, Traccia* t);
    Esito su_round_finito(const Evento& e, Traccia* t);

    Esito apri_round(const Evento& e, Traccia* t);
    Esito apri_domanda(TipoEvento ev, Traccia* t);
    bool round_valido(int i) const { return i >= 0 && i < static_cast<int>(round_.size()); }
    bool ha_domande(int i) const;
    void vai(Stato nuovo, TipoEvento ev, Traccia* t);

    std::vector<RoundDate> round_;
    std::vector<std::size_t> prossima_;  // per round: indice della prossima domanda non ancora giocata
    Stato stato_ = Stato::SceltaRound;
    int corrente_ = -1;
    std::size_t domanda_idx_ = 0;
    std::int64_t apertura_ms_ = 0;
    std::optional<CicloDomanda> domanda_;
};

}  // namespace lascossa
