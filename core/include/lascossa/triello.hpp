// Modalità 5 - Triello.
// Un round è una materia (di solito 6 materie, una domanda ciascuna). Ogni domanda ha 4 alternative,
// una sola giusta, e un valore: dei punti oppure la scossa. Scelta la materia, il pubblico ne vede il valore
// prima della domanda (29/12; fino ad allora a scatola chiusa). Una risposta sbagliata resta rossa e non chiude la
// domanda (il turno passa a un altro concorrente, lo decidono i conduttori); la risposta giusta
// chiude la materia. "Rivela" chiude la domanda: se la materia ha altre domande si continua con la
// successiva, altrimenti la materia è chiusa senza vincitore.
//
// SceltaMateria -> (SCEGLI_CATEGORIA / PROSSIMA_DOMANDA) AttesaDomanda -> (MOSTRA_DOMANDA) DomandaInGioco
//   DomandaInGioco -> (CONFERMA giusta / RIVELA sull'ultima domanda) MateriaChiusa
//   DomandaInGioco (rivelata) -> (PROSSIMA_DOMANDA) AttesaDomanda   (domanda dopo, stessa materia)
//   MateriaChiusa -> (SCEGLI_CATEGORIA / PROSSIMA_DOMANDA) AttesaDomanda ... -> Finita
//   AttesaDomanda / DomandaInGioco conclusa / MateriaChiusa -> (MOSTRA_ELENCO) SceltaMateria (20/12): il
//   pubblico rivede l'elenco delle materie e il concorrente sceglie la prossima
//
// In AttesaDomanda il pubblico vede la materia e il valore; la plancia vede la domanda in arrivo con la
// soluzione e il valore. Niente turni: chi risponde lo decidono i conduttori. Decisioni del 06/12.
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "lascossa/ciclo_domanda.hpp"
#include "lascossa/modalita.hpp"

namespace lascossa {

inline constexpr std::size_t kAlternativeTriello = 4;

// Valore della domanda: dei punti oppure la scossa. L'app lo mostra soltanto, i punti li tengono i
// conduttori.
struct ValoreTriello {
    bool scossa = false;
    int punti = 0;  // valido se !scossa
    bool operator==(const ValoreTriello&) const = default;
};

struct DomandaTriello {
    std::string testo;
    std::array<std::string, kAlternativeTriello> alternative;  // A, B, C, D nell'ordine del CSV
    int corretta = 0;                                          // indice (0..3) dell'alternativa giusta
    ValoreTriello valore;
};

struct MateriaTriello {
    std::string nome;
    std::vector<DomandaTriello> domande;  // nell'ordine del CSV
};

class Triello final : public Modalita {
public:
    enum class Stato { SceltaMateria, AttesaDomanda, DomandaInGioco, MateriaChiusa, Finita };

    explicit Triello(std::vector<MateriaTriello> materie);

    IdModalita id() const override { return IdModalita::Triello; }
    Esito gestisci(const Evento& e, Traccia* t) override;
    std::string_view nome_stato() const override { return nome(stato_); }
    std::unique_ptr<Modalita> clona() const override { return std::make_unique<Triello>(*this); }

    Stato stato() const { return stato_; }
    const std::vector<MateriaTriello>& materie() const { return materie_; }
    int materia_corrente() const { return corrente_; }
    // La materia scelta (in attesa, in gioco o appena chiusa), nullptr altrimenti.
    const MateriaTriello* materia_aperta() const;
    // La domanda andata in onda (DomandaInGioco o MateriaChiusa), nullptr altrimenti.
    const DomandaTriello* domanda_in_onda() const;
    // In AttesaDomanda: la domanda che MOSTRA_DOMANDA porterà in gioco (anteprima per la plancia).
    const DomandaTriello* prossima_domanda() const;
    const CicloDomanda* domanda() const { return domanda_ ? &*domanda_ : nullptr; }
    // Materia chiusa: vinta (risposta giusta) o senza più domande. Non torna.
    bool chiusa(int m) const { return materia_valida(m) && chiuse_[static_cast<std::size_t>(m)]; }
    bool vinta(int m) const { return materia_valida(m) && vinte_[static_cast<std::size_t>(m)]; }
    // Domande della materia già andate in onda (compresa quella corrente).
    std::size_t giocate(int m) const { return materia_valida(m) ? prossima_[static_cast<std::size_t>(m)] : 0; }
    // Ora dell'evento MOSTRA_DOMANDA: da lì il browser fa comparire le alternative una alla volta.
    std::int64_t apertura_ms() const { return apertura_ms_; }

    static std::string_view nome(Stato s);

private:
    Esito su_scelta_materia(const Evento& e, Traccia* t);
    Esito su_attesa_domanda(const Evento& e, Traccia* t);
    Esito su_domanda_in_gioco(const Evento& e, Traccia* t);
    Esito su_materia_chiusa(const Evento& e, Traccia* t);
    Esito su_finita(const Evento& e);

    Esito apri_materia(int m, TipoEvento ev, Traccia* t);
    Esito prossima_materia(TipoEvento ev, Traccia* t);
    Esito torna_elenco(TipoEvento ev, Traccia* t);
    Esito mostra_domanda(const Evento& e, Traccia* t);
    Esito gioca(const Evento& e, Traccia* t);
    std::optional<int> prima_aperta() const;
    bool materia_valida(int m) const { return m >= 0 && m < static_cast<int>(materie_.size()); }
    bool ha_domande(int m) const;
    void chiudi_materia(bool vinta, TipoEvento ev, Traccia* t);
    void vai(Stato nuovo, TipoEvento ev, Traccia* t);

    std::vector<MateriaTriello> materie_;
    std::vector<std::size_t> prossima_;  // per materia: indice della prossima domanda non ancora in onda
    std::vector<bool> chiuse_;
    std::vector<bool> vinte_;
    Stato stato_ = Stato::SceltaMateria;
    int corrente_ = -1;
    std::size_t domanda_idx_ = 0;
    std::int64_t apertura_ms_ = 0;
    std::optional<CicloDomanda> domanda_;
};

}  // namespace lascossa
