#include <doctest/doctest.h>

#include "lascossa/estas.hpp"

using namespace lascossa;
using S = Estas::Stato;

namespace {
std::vector<CategoriaEstas> categorie() {
    return {
        {"Piatti tipici regionali", {{"Arancini", true}, {"Sushi", false}}},
        {"Fiumi italiani", {{"Po", true}}},
    };
}
Evento ev(TipoEvento t, int arg = -1) { return {t, arg}; }
}  // namespace

TEST_CASE("partita base: categoria, attesa, oggetto, risposta giusta, subito l'oggetto successivo") {
    Estas m(categorie());
    CHECK(m.stato() == S::SceltaCategoria);
    CHECK(m.gestisci(ev(TipoEvento::ScegliCategoria, 0), nullptr));
    CHECK(m.stato() == S::AttesaOggetto);
    CHECK(m.oggetto_corrente() == nullptr);  // il pubblico vede solo la categoria
    REQUIRE(m.prossimo_oggetto() != nullptr);
    CHECK(m.prossimo_oggetto()->nome == "Arancini");
    CHECK(m.giocati(0) == 0);

    CHECK(m.gestisci(ev(TipoEvento::MostraDomanda), nullptr));
    CHECK(m.stato() == S::OggettoInGioco);
    CHECK(m.oggetto_corrente()->nome == "Arancini");
    REQUIRE(m.prossimo_oggetto() != nullptr);  // la plancia vede già quello dopo
    CHECK(m.prossimo_oggetto()->nome == "Sushi");
    CHECK(m.giocati(0) == 1);

    CHECK(m.gestisci(ev(TipoEvento::Seleziona, Estas::kEstas), nullptr));
    CHECK(m.gestisci(ev(TipoEvento::Conferma), nullptr));
    CHECK(m.domanda()->stato() == CicloDomanda::Stato::Giusta);

    // Tra un oggetto e l'altro niente attesa (15/12): il prossimo va subito in onda, neutro.
    Traccia t;
    CHECK(m.gestisci(ev(TipoEvento::ProssimaDomanda), &t));
    CHECK(m.stato() == S::OggettoInGioco);
    CHECK(m.oggetto_corrente()->nome == "Sushi");
    CHECK(m.domanda()->stato() == CicloDomanda::Stato::Mostrata);
    CHECK(m.giocati(0) == 2);
    CHECK(m.prossimo_oggetto() == nullptr);  // ultimo della categoria
    REQUIRE(t.size() == 1);
    CHECK(t.back().da == "OggettoInGioco");
    CHECK(t.back().a == "OggettoInGioco");
    CHECK_FALSE(m.gestisci(ev(TipoEvento::MostraDomanda), nullptr));  // già a schermo
}

TEST_CASE("registro di prima della 0.8.2: il MOSTRA_DOMANDA dopo PROSSIMA_DOMANDA è rifiutato, stato uguale") {
    // Nei registri vecchi dopo "Prossimo oggetto" c'era "Mostra oggetto": nel replay viene scartato
    // e l'oggetto in gioco resta lo stesso.
    Estas m(categorie());
    CHECK(m.gestisci(ev(TipoEvento::ScegliCategoria, 0), nullptr));
    CHECK(m.gestisci(ev(TipoEvento::MostraDomanda), nullptr));
    CHECK(m.gestisci(ev(TipoEvento::Rivela), nullptr));
    CHECK(m.gestisci(ev(TipoEvento::ProssimaDomanda), nullptr));
    CHECK_FALSE(m.gestisci(ev(TipoEvento::MostraDomanda), nullptr));
    CHECK(m.oggetto_corrente()->nome == "Sushi");
    CHECK(m.gestisci(ev(TipoEvento::Seleziona, Estas::kNonEstas), nullptr));
}

TEST_CASE("attesa: niente risposte prima di mostrare l'oggetto") {
    Estas m(categorie());
    CHECK(m.gestisci(ev(TipoEvento::ScegliCategoria, 0), nullptr));
    CHECK_FALSE(m.gestisci(ev(TipoEvento::Seleziona, Estas::kEstas), nullptr));
    CHECK_FALSE(m.gestisci(ev(TipoEvento::Conferma), nullptr));
    CHECK_FALSE(m.gestisci(ev(TipoEvento::Rivela), nullptr));
    CHECK_FALSE(m.gestisci(ev(TipoEvento::ProssimaDomanda), nullptr));
    CHECK(m.stato() == S::AttesaOggetto);
}

TEST_CASE("attesa: cambiare categoria non consuma l'oggetto in arrivo") {
    Estas m(categorie());
    CHECK(m.gestisci(ev(TipoEvento::ScegliCategoria, 0), nullptr));
    CHECK_FALSE(m.gestisci(ev(TipoEvento::ScegliCategoria, 0), nullptr));  // già scelta
    CHECK(m.gestisci(ev(TipoEvento::ScegliCategoria, 1), nullptr));
    CHECK(m.prossimo_oggetto()->nome == "Po");
    CHECK(m.gestisci(ev(TipoEvento::ScegliCategoria, 0), nullptr));
    CHECK(m.prossimo_oggetto()->nome == "Arancini");
    CHECK(m.giocati(0) == 0);
    CHECK(m.giocati(1) == 0);
}

TEST_CASE("risposta sbagliata: rosso, oggetto concluso") {
    Estas m(categorie());
    CHECK(m.gestisci(ev(TipoEvento::ScegliCategoria, 0), nullptr));
    CHECK(m.gestisci(ev(TipoEvento::MostraDomanda), nullptr));
    CHECK_FALSE(m.gestisci(ev(TipoEvento::ProssimaDomanda), nullptr));  // manca l'esito
    CHECK_FALSE(m.gestisci(ev(TipoEvento::MostraDomanda), nullptr));     // oggetto già a schermo
    CHECK(m.gestisci(ev(TipoEvento::Seleziona, Estas::kNonEstas), nullptr));
    CHECK(m.gestisci(ev(TipoEvento::Conferma), nullptr));
    CHECK(m.domanda()->stato() == CicloDomanda::Stato::Sbagliata);
    CHECK(m.domanda()->conclusa());  // in Estas l'errore chiude l'oggetto: niente riprova
    CHECK(m.gestisci(ev(TipoEvento::ProssimaDomanda), nullptr));
}

TEST_CASE("cambio categoria a domanda conclusa, non prima, passando dall'attesa") {
    Estas m(categorie());
    CHECK(m.gestisci(ev(TipoEvento::ScegliCategoria, 0), nullptr));
    CHECK(m.gestisci(ev(TipoEvento::MostraDomanda), nullptr));
    CHECK_FALSE(m.gestisci(ev(TipoEvento::ScegliCategoria, 1), nullptr));
    CHECK(m.gestisci(ev(TipoEvento::Seleziona, Estas::kEstas), nullptr));
    CHECK(m.gestisci(ev(TipoEvento::Conferma), nullptr));
    CHECK(m.gestisci(ev(TipoEvento::ScegliCategoria, 1), nullptr));
    CHECK(m.stato() == S::AttesaOggetto);
    CHECK(m.gestisci(ev(TipoEvento::MostraDomanda), nullptr));
    CHECK(m.oggetto_corrente()->nome == "Po");
}

TEST_CASE("fine oggetti: CategoriaFinita, poi si riprende un'altra categoria dal punto lasciato") {
    Estas m(categorie());
    CHECK(m.gestisci(ev(TipoEvento::ScegliCategoria, 1), nullptr));
    CHECK(m.gestisci(ev(TipoEvento::MostraDomanda), nullptr));
    CHECK(m.gestisci(ev(TipoEvento::Seleziona, Estas::kEstas), nullptr));
    CHECK(m.gestisci(ev(TipoEvento::Conferma), nullptr));
    CHECK(m.gestisci(ev(TipoEvento::ProssimaDomanda), nullptr));
    CHECK(m.stato() == S::CategoriaFinita);
    CHECK_FALSE(m.gestisci(ev(TipoEvento::ScegliCategoria, 1), nullptr));  // esaurita
    CHECK(m.gestisci(ev(TipoEvento::ScegliCategoria, 0), nullptr));
    CHECK(m.gestisci(ev(TipoEvento::MostraDomanda), nullptr));
    CHECK(m.oggetto_corrente()->nome == "Arancini");
}

TEST_CASE("niente turni: chi risponde lo decidono i conduttori") {
    Estas m(categorie());
    CHECK_FALSE(m.gestisci(ev(TipoEvento::PassaTurno), nullptr));
    CHECK(m.gestisci(ev(TipoEvento::ScegliCategoria, 0), nullptr));
    CHECK_FALSE(m.gestisci(ev(TipoEvento::PassaTurno), nullptr));
    CHECK(m.gestisci(ev(TipoEvento::MostraDomanda), nullptr));
    CHECK_FALSE(m.gestisci(ev(TipoEvento::PassaTurno), nullptr));
    CHECK(m.gestisci(ev(TipoEvento::Seleziona, Estas::kNonEstas), nullptr));
    CHECK(m.gestisci(ev(TipoEvento::Conferma), nullptr));
    CHECK_FALSE(m.gestisci(ev(TipoEvento::PassaTurno), nullptr));
}
