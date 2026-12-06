// Modalità 4 - La Scossa.
// Un round è una domanda con 9 alternative: 8 sono giuste, una sola è sbagliata (la scossa).
// Ogni alternativa giusta scelta diventa verde e resta verde, e il round continua; il round finisce
// quando qualcuno prende la scossa, quando le 8 giuste sono state trovate tutte, oppure con "Rivela"
// (il concorrente si ferma o lo decide il conduttore).
//
// SceltaRound -> (SCEGLI_CATEGORIA / PROSSIMA_DOMANDA) AttesaRound -> (MOSTRA_DOMANDA) RoundInGioco
//             -> (SCEGLI_CATEGORIA / PROSSIMA_DOMANDA, a round concluso) AttesaRound ... -> Finita
//
// In AttesaRound il pubblico vede solo la domanda; con MOSTRA_DOMANDA compaiono le 9 alternative (una
// alla volta, le svela il browser) e il round è bruciato (RC-13). Niente turni: chi risponde lo
// decidono i conduttori. Decisioni del 06/12.
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "lascossa/modalita.hpp"

namespace lascossa {

inline constexpr std::size_t kAlternativeScossa = 9;

struct RoundScossa {
    std::string domanda;
    std::array<std::string, kAlternativeScossa> alternative;  // nell'ordine del CSV
    int scossa = 0;                                            // indice (0..8) dell'unica alternativa sbagliata
};

// Ciclo di un round, rovesciato rispetto a CicloDomanda (lì una sola giusta chiude la domanda):
//   Aperto -> (SELEZIONA) Selezionata (giallo) -> (CONFERMA) Aperto con l'alternativa verde
//                                                          | Superato (8 giuste su 8)
//                                                          | Scossa (rosso)
//   Aperto | Selezionata -> (RIVELA) Rivelato
// Superato, Scossa e Rivelato sono finali.
class CicloScossa {
public:
    enum class Stato { Aperto, Selezionata, Superato, Scossa, Rivelato };

    explicit CicloScossa(int scossa) : scossa_(scossa) {}

    Esito gestisci(const Evento& e, Traccia* t);

    Stato stato() const { return stato_; }
    int scossa() const { return scossa_; }
    int selezionata() const { return selezionata_; }
    // Alternativa giusta già confermata (verde): non si sceglie più.
    bool presa(int i) const { return valida(i) && prese_[static_cast<std::size_t>(i)]; }
    int prese() const;
    bool concluso() const { return stato_ == Stato::Superato || stato_ == Stato::Scossa || stato_ == Stato::Rivelato; }

    static std::string_view nome(Stato s);

private:
    Esito su_aperto(const Evento& e, Traccia* t);
    Esito su_selezionata(const Evento& e, Traccia* t);
    Esito su_concluso(const Evento& e);

    Esito seleziona(int i, TipoEvento ev, Traccia* t);
    Esito conferma(TipoEvento ev, Traccia* t);
    void vai(Stato nuovo, TipoEvento ev, Traccia* t);
    static bool valida(int i) { return i >= 0 && i < static_cast<int>(kAlternativeScossa); }

    Stato stato_ = Stato::Aperto;
    int scossa_;
    int selezionata_ = -1;
    std::array<bool, kAlternativeScossa> prese_{};
};

class LaScossa final : public Modalita {
public:
    enum class Stato { SceltaRound, AttesaRound, RoundInGioco, Finita };

    explicit LaScossa(std::vector<RoundScossa> round);

    IdModalita id() const override { return IdModalita::LaScossa; }
    Esito gestisci(const Evento& e, Traccia* t) override;
    std::string_view nome_stato() const override { return nome(stato_); }
    std::unique_ptr<Modalita> clona() const override { return std::make_unique<LaScossa>(*this); }

    Stato stato() const { return stato_; }
    const std::vector<RoundScossa>& round() const { return round_; }
    int round_corrente() const { return corrente_; }
    // Il round scelto (in attesa o in gioco), nullptr altrimenti.
    const RoundScossa* round_aperto() const;
    const CicloScossa* ciclo() const { return ciclo_ ? &*ciclo_ : nullptr; }
    // Round già portato in gioco (le alternative sono andate in onda).
    bool giocato(int r) const { return round_valido(r) && giocati_[static_cast<std::size_t>(r)]; }
    // Ora dell'evento MOSTRA_DOMANDA: da lì il browser fa comparire le alternative una alla volta.
    std::int64_t apertura_ms() const { return apertura_ms_; }

    static std::string_view nome(Stato s);

private:
    Esito su_scelta_round(const Evento& e, Traccia* t);
    Esito su_attesa_round(const Evento& e, Traccia* t);
    Esito su_round_in_gioco(const Evento& e, Traccia* t);
    Esito su_finita(const Evento& e);

    Esito apri_round(int r, TipoEvento ev, Traccia* t);
    Esito prossimo_round(TipoEvento ev, Traccia* t);
    Esito mostra_alternative(const Evento& e, Traccia* t);
    std::optional<int> primo_non_giocato() const;
    bool round_valido(int i) const { return i >= 0 && i < static_cast<int>(round_.size()); }
    void vai(Stato nuovo, TipoEvento ev, Traccia* t);

    std::vector<RoundScossa> round_;
    std::vector<bool> giocati_;
    Stato stato_ = Stato::SceltaRound;
    int corrente_ = -1;
    std::int64_t apertura_ms_ = 0;
    std::optional<CicloScossa> ciclo_;
};

}  // namespace lascossa
