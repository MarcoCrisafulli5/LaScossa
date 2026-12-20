// La Partita è il punto d'ingresso: riceve gli eventi, li passa alla macchina principale,
// tiene il registro degli eventi accettati e realizza "Annulla" rigiocando il registro.
//
// Le partite sono due (deciso il 15/12): la serata (Partita, macchina Serata) e i duelli
// (PartitaDuello, macchina Duello, in duello.hpp). Ognuna ha il suo registro e il suo Annulla.
// PartitaDi è il codice comune: la macchina principale deve offrire un costruttore
// (Configurazione, Contenuti), la copia, gestisci() e prossima_scadenza().
#pragma once

#include <memory>
#include <vector>

#include "lascossa/esito.hpp"
#include "lascossa/serata.hpp"

namespace lascossa {

// Argomento di una PAUSA_GENERALE messa dal sistema (dopo un Annulla o la ripresa da un crash con un
// timer che correva), non dal conduttore: un Annulla successivo la salta.
inline constexpr int kPausaAutomatica = 1;

struct EventoRifiutato {
    Evento evento;
    std::string motivo;
};

// Vero per gli eventi che non vengono da un clic del conduttore: le scadenze dei timer (le genera il
// server) e le pause automatiche. Annulla li salta e toglie l'ultimo comando del conduttore.
bool evento_automatico(const Evento& e);

// Vero per gli eventi che cambiano solo ciò che si vede, non il gioco: blackout e riquadro punteggio
// (deciso il 20/12). Annulla li salta e li lascia dove sono: annullando una mossa di gioco il blackout
// o il punteggio appena scritto non spariscono.
bool evento_di_presentazione(const Evento& e);

template <class Radice>
class PartitaDi {
public:
    PartitaDi(Configurazione cfg, Contenuti contenuti);

    // Applica un evento. Annulla (deciso il 15/12) toglie l'ultimo comando di gioco del conduttore insieme
    // agli eventi automatici venuti dopo (scadenze, pause automatiche), rigiocando il registro senza di loro.
    // Gli eventi di presentazione venuti dopo restano (20/12).
    // Se dopo il replay un timer di gioco corre, si va in pausa generale con il timer fermo al valore
    // che aveva nel momento del comando annullato (altrimenti potrebbe scadere subito per il tempo passato).
    Esito applica(const Evento& e);

    const Radice& radice() const { return *radice_; }
    const std::vector<Evento>& registro() const { return registro_; }
    const Traccia& traccia() const { return traccia_; }
    const std::vector<EventoRifiutato>& rifiutati() const { return rifiutati_; }

    // Ricostruisce lo stato da zero rigiocando gli eventi dati (ripresa dopo un crash).
    void rigioca(const std::vector<Evento>& eventi);

private:
    Configurazione cfg_;
    Contenuti contenuti_;
    std::unique_ptr<Radice> radice_;
    std::vector<Evento> registro_;
    Traccia traccia_;
    std::vector<EventoRifiutato> rifiutati_;
};

extern template class PartitaDi<Serata>;

// La partita della serata: tutte le modalità tranne i Duelli.
class Partita : public PartitaDi<Serata> {
public:
    using PartitaDi<Serata>::PartitaDi;
    const Serata& serata() const { return radice(); }
};

}  // namespace lascossa
