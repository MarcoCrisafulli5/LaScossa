#include <doctest/doctest.h>

#include <chrono>
#include <string>

#include "lascossa/partita.hpp"

using namespace lascossa;
using S = Serata::Stato;

namespace {
Contenuti contenuti() {
    Contenuti c;
    c.estas = {{"Piatti tipici regionali", {{"Arancini", true}, {"Sushi", false}}}};
    return c;
}
// Configurazione con i default, cambiando solo il numero di concorrenti.
Configurazione config(int concorrenti) {
    Configurazione c;
    c.numero_concorrenti = concorrenti;
    return c;
}
Evento ev(TipoEvento t, int arg = -1) { return {t, arg}; }
const int kEstas = static_cast<int>(IdModalita::Estas);
}  // namespace

TEST_CASE("serata: lobby, scelta modalità, gioco, fine modalità, chiusura") {
    Partita p(config(3), contenuti());
    CHECK(p.serata().stato() == S::Lobby);
    CHECK(p.applica(ev(TipoEvento::AvviaSerata)));
    CHECK(p.applica(ev(TipoEvento::ScegliModalita, kEstas)));
    CHECK(p.serata().stato() == S::InGioco);
    CHECK(p.serata().modalita()->id() == IdModalita::Estas);
    CHECK(p.applica(ev(TipoEvento::FineModalita)));
    CHECK(p.serata().stato() == S::SceltaModalita);
    CHECK(p.applica(ev(TipoEvento::ChiudiSerata)));
    CHECK(p.serata().stato() == S::Chiusa);
    CHECK(p.registro().size() == 4);
}

TEST_CASE("modalità non ancora implementata: rifiuto con motivo") {
    Partita p(config(3), contenuti());
    CHECK(p.applica(ev(TipoEvento::AvviaSerata)));
    const Esito r = p.applica(ev(TipoEvento::ScegliModalita, static_cast<int>(IdModalita::Duelli)));
    CHECK_FALSE(r);
    CHECK(p.rifiutati().size() == 1);
    CHECK(p.registro().size() == 1);  // i rifiutati non entrano nel registro
}

TEST_CASE("pausa generale: blocca gli eventi di gioco, non la fine modalità") {
    Partita p(config(3), contenuti());
    CHECK(p.applica(ev(TipoEvento::AvviaSerata)));
    CHECK(p.applica(ev(TipoEvento::ScegliModalita, kEstas)));
    CHECK(p.applica(ev(TipoEvento::PausaGenerale)));
    CHECK_FALSE(p.applica(ev(TipoEvento::PausaGenerale)));  // già in pausa
    CHECK_FALSE(p.applica(ev(TipoEvento::ScegliCategoria, 0)));
    CHECK(p.applica(ev(TipoEvento::RiprendiGenerale)));
    CHECK(p.applica(ev(TipoEvento::ScegliCategoria, 0)));
}

TEST_CASE("annulla: torna allo stato precedente rigiocando il registro") {
    Partita p(config(3), contenuti());
    CHECK(p.applica(ev(TipoEvento::AvviaSerata)));
    CHECK(p.applica(ev(TipoEvento::ScegliModalita, kEstas)));
    CHECK(p.applica(ev(TipoEvento::ScegliCategoria, 0)));
    CHECK(p.applica(ev(TipoEvento::MostraDomanda)));
    CHECK(p.applica(ev(TipoEvento::Seleziona, Estas::kNonEstas)));  // clic sbagliato del conduttore
    CHECK(p.applica(ev(TipoEvento::Conferma)));

    const auto* estas = dynamic_cast<const Estas*>(p.serata().modalita());
    REQUIRE(estas != nullptr);
    CHECK(estas->domanda()->stato() == CicloDomanda::Stato::Sbagliata);

    CHECK(p.applica(ev(TipoEvento::Annulla)));  // annulla la conferma
    CHECK(p.applica(ev(TipoEvento::Annulla)));  // annulla la selezione
    estas = dynamic_cast<const Estas*>(p.serata().modalita());
    REQUIRE(estas != nullptr);
    CHECK(estas->domanda()->stato() == CicloDomanda::Stato::Mostrata);
    CHECK(p.registro().size() == 4);

    CHECK(p.applica(ev(TipoEvento::Annulla)));  // annulla "mostra oggetto": torna l'attesa
    estas = dynamic_cast<const Estas*>(p.serata().modalita());
    REQUIRE(estas != nullptr);
    CHECK(estas->stato() == Estas::Stato::AttesaOggetto);
    CHECK(estas->giocati(0) == 0);
}

TEST_CASE("annulla salta blackout e riquadro e li lascia dove sono (20/12)") {
    Partita p(config(3), contenuti());
    CHECK(p.applica(ev(TipoEvento::AvviaSerata)));
    CHECK(p.applica(ev(TipoEvento::ScegliModalita, kEstas)));
    CHECK(p.applica(ev(TipoEvento::ScegliCategoria, 0)));
    CHECK(p.applica(ev(TipoEvento::MostraDomanda)));
    CHECK(p.applica(ev(TipoEvento::Seleziona, Estas::kNonEstas)));  // clic sbagliato del conduttore
    CHECK(p.applica(ev(TipoEvento::BlackoutOn)));
    Evento punteggio{TipoEvento::AggiornaRiquadro};
    punteggio.testo = "Anna 1000";
    CHECK(p.applica(punteggio));
    CHECK(p.applica(ev(TipoEvento::MostraRiquadro)));

    CHECK(p.applica(ev(TipoEvento::Annulla)));  // toglie la selezione, non il riquadro né il blackout
    const auto* estas = dynamic_cast<const Estas*>(p.serata().modalita());
    REQUIRE(estas != nullptr);
    CHECK(estas->domanda()->stato() == CicloDomanda::Stato::Mostrata);
    CHECK(p.serata().blackout());
    CHECK(p.serata().riquadro_visibile());
    CHECK(p.serata().riquadro_testo() == "Anna 1000");
    // il registro resta rigiocabile: blackout e riquadro dopo l'ultimo comando di gioco rimasto
    REQUIRE(p.registro().size() == 7);
    CHECK(p.registro()[3].tipo == TipoEvento::MostraDomanda);
    CHECK(p.registro()[4].tipo == TipoEvento::BlackoutOn);
    CHECK(p.registro()[6].tipo == TipoEvento::MostraRiquadro);

    // senza mosse di gioco da togliere, nemmeno il blackout si annulla
    Partita q(config(3), contenuti());
    CHECK(q.applica(ev(TipoEvento::BlackoutOn)));
    CHECK_FALSE(q.applica(ev(TipoEvento::Annulla)));
    CHECK(q.serata().blackout());
}

TEST_CASE("annulla con registro vuoto è rifiutato") {
    Partita p(config(3), contenuti());
    CHECK_FALSE(p.applica(ev(TipoEvento::Annulla)));
}

TEST_CASE("la traccia registra ogni transizione con macchina, stati ed evento") {
    Partita p(config(3), contenuti());
    CHECK(p.applica(ev(TipoEvento::AvviaSerata)));
    CHECK(p.applica(ev(TipoEvento::ScegliModalita, kEstas)));
    CHECK(p.applica(ev(TipoEvento::ScegliCategoria, 0)));
    CHECK(p.applica(ev(TipoEvento::MostraDomanda)));
    CHECK(p.applica(ev(TipoEvento::Seleziona, Estas::kEstas)));
    REQUIRE(p.traccia().size() == 5);
    CHECK(p.traccia()[0].macchina == "Serata");
    CHECK(p.traccia()[2].macchina == "Estas");
    CHECK(p.traccia()[2].a == "AttesaOggetto");
    CHECK(p.traccia()[3].a == "OggettoInGioco");
    CHECK(p.traccia()[4].macchina == "Domanda");
    CHECK(p.traccia()[4].a == "Selezionata");
}

TEST_CASE("replay di 10.000 eventi: misura per decidere sulle istantanee") {
    Contenuti c;
    CategoriaEstas cat{"Grande", {}};
    for (int i = 0; i < 5000; ++i) cat.oggetti.push_back({"o" + std::to_string(i), i % 2 == 0});
    c.estas = {cat};

    std::vector<Evento> eventi = {ev(TipoEvento::AvviaSerata), ev(TipoEvento::ScegliModalita, kEstas),
                                  ev(TipoEvento::ScegliCategoria, 0), ev(TipoEvento::MostraDomanda)};
    while (eventi.size() < 10'000) {  // dalla 0.8.2 PROSSIMA_DOMANDA porta già in gioco l'oggetto
        eventi.push_back(ev(TipoEvento::Seleziona, Estas::kEstas));
        eventi.push_back(ev(TipoEvento::Conferma));
        eventi.push_back(ev(TipoEvento::ProssimaDomanda));
    }
    Partita p(config(4), c);
    const auto inizio = std::chrono::steady_clock::now();
    p.rigioca(eventi);
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - inizio).count();
    MESSAGE("replay di " << eventi.size() << " eventi: " << ms << " ms");
    CHECK(ms < 100);
    CHECK(p.rifiutati().empty());  // la sequenza è valida: il replay misura eventi veri
    CHECK(p.registro().size() == eventi.size());
}

TEST_CASE("riquadro punteggio: aggiorna, mostra, nascondi in ogni stato aperto") {
    Partita p(config(3), contenuti());
    Evento agg{TipoEvento::AggiornaRiquadro};
    agg.testo = "Anna 1000 - Bruno 500";
    CHECK(p.applica(agg));
    CHECK(p.serata().riquadro_testo() == "Anna 1000 - Bruno 500");
    CHECK(p.applica(ev(TipoEvento::MostraRiquadro)));
    CHECK(p.serata().riquadro_visibile());
    CHECK_FALSE(p.applica(ev(TipoEvento::MostraRiquadro)));
    CHECK(p.applica(ev(TipoEvento::AvviaSerata)));
    CHECK(p.applica(ev(TipoEvento::NascondiRiquadro)));
    CHECK_FALSE(p.serata().riquadro_visibile());
}

TEST_CASE("ricarica contenuti solo fuori dal gioco") {
    Partita p(config(3), contenuti());
    CHECK(p.applica(ev(TipoEvento::RicaricaContenuti)));
    CHECK(p.applica(ev(TipoEvento::AvviaSerata)));
    CHECK(p.applica(ev(TipoEvento::RicaricaContenuti)));
    CHECK(p.applica(ev(TipoEvento::ScegliModalita, kEstas)));
    CHECK_FALSE(p.applica(ev(TipoEvento::RicaricaContenuti)));
}

TEST_CASE("rivela in Estas passa al ciclo della domanda") {
    Partita p(config(3), contenuti());
    CHECK(p.applica(ev(TipoEvento::AvviaSerata)));
    CHECK(p.applica(ev(TipoEvento::ScegliModalita, kEstas)));
    CHECK(p.applica(ev(TipoEvento::ScegliCategoria, 0)));
    CHECK(p.applica(ev(TipoEvento::MostraDomanda)));
    CHECK(p.applica(ev(TipoEvento::Rivela)));
    const auto* estas = dynamic_cast<const Estas*>(p.serata().modalita());
    REQUIRE(estas != nullptr);
    CHECK(estas->domanda()->stato() == CicloDomanda::Stato::Rivelata);
    CHECK(p.applica(ev(TipoEvento::ProssimaDomanda)));
}
