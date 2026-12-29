#include <doctest/doctest.h>

#include "lascossa/partita.hpp"
#include "lascossa/triello.hpp"
#include "lascossa/viste.hpp"

using namespace lascossa;
using S = Triello::Stato;
using D = CicloDomanda::Stato;

namespace {
// Materia 0 con due domande (per provare "Rivela" che non chiude la materia), le altre con una sola.
std::vector<MateriaTriello> materie_di_prova() {
    return {
        {"Geografia",
         {{"Qual è il fiume più lungo d'Italia?", {"Po", "Adige", "Tevere", "Arno"}, 0, {false, 100}},
          {"Qual è la capitale dell'Australia?", {"Sydney", "Canberra", "Melbourne", "Perth"}, 1, {false, 200}}}},
        {"Storia",
         {{"In che anno è caduto il muro di Berlino?", {"1987", "1988", "1989", "1991"}, 2, {true, 0}}}},
        {"Scienze", {{"Qual è il simbolo chimico dell'oro?", {"Ag", "Au", "Fe", "Pb"}, 1, {false, 300}}}},
    };
}
Evento ev(TipoEvento t, int arg = -1, std::int64_t ora = 0) { return {t, arg, ora}; }

// Sceglie e conferma l'alternativa i.
void rispondi(Triello& m, int i) {
    REQUIRE(m.gestisci(ev(TipoEvento::Seleziona, i), nullptr));
    REQUIRE(m.gestisci(ev(TipoEvento::Conferma), nullptr));
}

Partita in_gioco_triello() {
    Configurazione cfg;
    cfg.triello = {1500, 350};
    Contenuti c;
    c.estas = {{"Fiumi italiani", {{"Po", true}}}};
    c.triello = materie_di_prova();
    Partita p(cfg, c);
    REQUIRE(p.applica(ev(TipoEvento::AvviaSerata)));
    REQUIRE(p.applica(ev(TipoEvento::ScegliModalita, static_cast<int>(IdModalita::Triello))));
    return p;
}

bool ammesso(const VistaPlancia& pl, TipoEvento t, int arg) {
    for (const EventoAmmesso& a : pl.ammessi)
        if (a.tipo == t && a.arg == arg) return true;
    return false;
}
}  // namespace

TEST_CASE("Triello: materia a scatola chiusa, l'errore non chiude la domanda, la giusta chiude la materia") {
    Triello m(materie_di_prova());
    CHECK(m.stato() == S::SceltaMateria);
    CHECK_FALSE(m.gestisci(ev(TipoEvento::MostraDomanda), nullptr));
    CHECK_FALSE(m.gestisci(ev(TipoEvento::ScegliCategoria, 3), nullptr));

    Traccia t;
    REQUIRE(m.gestisci(ev(TipoEvento::ScegliCategoria, 2), &t));
    CHECK(m.stato() == S::AttesaDomanda);
    REQUIRE(m.prossima_domanda() != nullptr);
    CHECK(m.prossima_domanda()->corretta == 1);
    CHECK(m.domanda_in_onda() == nullptr);
    CHECK(m.giocate(2) == 0);  // in attesa nulla è bruciato
    CHECK_FALSE(m.gestisci(ev(TipoEvento::ScegliCategoria, 2), nullptr));  // già scelta
    CHECK_FALSE(m.gestisci(ev(TipoEvento::Seleziona, 0), nullptr));
    CHECK_FALSE(m.gestisci(ev(TipoEvento::ProssimaDomanda), nullptr));
    REQUIRE(m.gestisci(ev(TipoEvento::ScegliCategoria, 1), &t));  // in attesa: cambio libero

    REQUIRE(m.gestisci(ev(TipoEvento::MostraDomanda, -1, 7000), &t));
    CHECK(m.stato() == S::DomandaInGioco);
    CHECK(m.giocate(1) == 1);
    CHECK(m.apertura_ms() == 7000);
    REQUIRE(m.domanda_in_onda() != nullptr);
    CHECK(m.domanda_in_onda()->valore.scossa);

    rispondi(m, 0);  // sbagliata: resta rossa, la domanda resta aperta
    CHECK(m.domanda()->stato() == D::Sbagliata);
    CHECK(m.stato() == S::DomandaInGioco);
    CHECK_FALSE(m.gestisci(ev(TipoEvento::Seleziona, 0), nullptr));  // già sbagliata
    CHECK_FALSE(m.gestisci(ev(TipoEvento::ProssimaDomanda), nullptr));
    CHECK_FALSE(m.gestisci(ev(TipoEvento::ScegliCategoria, 0), nullptr));
    rispondi(m, 3);  // un'altra sbagliata
    REQUIRE(m.gestisci(ev(TipoEvento::Seleziona, 2), &t));
    REQUIRE(m.gestisci(ev(TipoEvento::Conferma), &t));  // giusta: la materia è chiusa e vinta
    CHECK(m.stato() == S::MateriaChiusa);
    CHECK(m.chiusa(1));
    CHECK(m.vinta(1));
    REQUIRE(m.domanda_in_onda() != nullptr);  // il pubblico vede ancora la domanda con l'esito
    CHECK(m.domanda()->bruciata(0));
    CHECK(t.back().macchina == "Triello");
    CHECK(t.back().da == "DomandaInGioco");
    CHECK(t.back().a == "MateriaChiusa");
    CHECK(t[t.size() - 2].macchina == "Domanda");
    CHECK(t[t.size() - 2].a == "Giusta");
    CHECK_FALSE(m.gestisci(ev(TipoEvento::ScegliCategoria, 1), nullptr));  // già giocata
    CHECK_FALSE(m.gestisci(ev(TipoEvento::Rivela), nullptr));

    REQUIRE(m.gestisci(ev(TipoEvento::ProssimaDomanda), &t));  // prima materia aperta: Geografia
    CHECK(m.stato() == S::AttesaDomanda);
    CHECK(m.materia_corrente() == 0);
    CHECK(m.domanda() == nullptr);
}

TEST_CASE("Triello: Rivela chiude la domanda; la materia continua se ha altre domande, poi Finita") {
    Triello m(materie_di_prova());
    REQUIRE(m.gestisci(ev(TipoEvento::ScegliCategoria, 0), nullptr));
    REQUIRE(m.gestisci(ev(TipoEvento::MostraDomanda), nullptr));
    rispondi(m, 3);
    REQUIRE(m.gestisci(ev(TipoEvento::Rivela), nullptr));
    CHECK(m.domanda()->stato() == D::Rivelata);
    CHECK(m.stato() == S::DomandaInGioco);  // c'è ancora una domanda di Geografia
    CHECK_FALSE(m.chiusa(0));

    // Si può lasciare la materia a metà: ripresa, riparte dalla domanda successiva.
    REQUIRE(m.gestisci(ev(TipoEvento::ScegliCategoria, 2), nullptr));
    REQUIRE(m.gestisci(ev(TipoEvento::ScegliCategoria, 0), nullptr));
    REQUIRE(m.prossima_domanda() != nullptr);
    CHECK(m.prossima_domanda()->testo == "Qual è la capitale dell'Australia?");
    REQUIRE(m.gestisci(ev(TipoEvento::MostraDomanda), nullptr));
    CHECK(m.giocate(0) == 2);
    REQUIRE(m.gestisci(ev(TipoEvento::Rivela), nullptr));  // ultima domanda: materia chiusa senza vincitore
    CHECK(m.stato() == S::MateriaChiusa);
    CHECK(m.chiusa(0));
    CHECK_FALSE(m.vinta(0));

    REQUIRE(m.gestisci(ev(TipoEvento::ProssimaDomanda), nullptr));  // Storia
    REQUIRE(m.gestisci(ev(TipoEvento::MostraDomanda), nullptr));
    rispondi(m, 2);
    REQUIRE(m.gestisci(ev(TipoEvento::ScegliCategoria, 2), nullptr));
    REQUIRE(m.gestisci(ev(TipoEvento::MostraDomanda), nullptr));
    REQUIRE(m.gestisci(ev(TipoEvento::Seleziona, 0), nullptr));
    REQUIRE(m.gestisci(ev(TipoEvento::Rivela), nullptr));  // anche da Selezionata
    CHECK(m.stato() == S::MateriaChiusa);

    Traccia t;
    REQUIRE(m.gestisci(ev(TipoEvento::ProssimaDomanda), &t));  // nessuna materia aperta
    CHECK(m.stato() == S::Finita);
    CHECK(m.materia_aperta() == nullptr);
    CHECK(m.domanda_in_onda() == nullptr);
    CHECK(t.back().a == "Finita");
    CHECK_FALSE(m.gestisci(ev(TipoEvento::ProssimaDomanda), nullptr));
    CHECK_FALSE(m.gestisci(ev(TipoEvento::ScegliCategoria, 0), nullptr));
}

TEST_CASE("Triello: tra una materia e l'altra il pubblico rivede l'elenco (20/12)") {
    Triello m(materie_di_prova());
    CHECK_FALSE(m.gestisci(ev(TipoEvento::MostraElenco), nullptr));  // già sull'elenco

    // materia scelta ma non ancora in onda: si torna all'elenco senza bruciarla
    REQUIRE(m.gestisci(ev(TipoEvento::ScegliCategoria, 1), nullptr));
    Traccia t;
    REQUIRE(m.gestisci(ev(TipoEvento::MostraElenco), &t));
    CHECK(m.stato() == S::SceltaMateria);
    CHECK(m.materia_corrente() == -1);
    REQUIRE(t.size() == 1);
    CHECK(t[0].da == "AttesaDomanda");
    CHECK(t[0].a == "SceltaMateria");

    // domanda aperta: prima la risposta giusta o "Rivela"
    REQUIRE(m.gestisci(ev(TipoEvento::ScegliCategoria, 2), nullptr));
    REQUIRE(m.gestisci(ev(TipoEvento::MostraDomanda), nullptr));
    CHECK_FALSE(m.gestisci(ev(TipoEvento::MostraElenco), nullptr));
    rispondi(m, 1);  // giusta: materia chiusa
    CHECK(m.stato() == S::MateriaChiusa);
    REQUIRE(m.gestisci(ev(TipoEvento::MostraElenco), nullptr));
    CHECK(m.stato() == S::SceltaMateria);
    CHECK(m.chiusa(2));

    // domanda rivelata in una materia con altre domande: si può tornare all'elenco, la materia riprende dopo
    REQUIRE(m.gestisci(ev(TipoEvento::ScegliCategoria, 0), nullptr));
    REQUIRE(m.gestisci(ev(TipoEvento::MostraDomanda), nullptr));
    REQUIRE(m.gestisci(ev(TipoEvento::Rivela), nullptr));
    REQUIRE(m.gestisci(ev(TipoEvento::MostraElenco), nullptr));
    CHECK_FALSE(m.chiusa(0));
    REQUIRE(m.gestisci(ev(TipoEvento::ScegliCategoria, 0), nullptr));
    REQUIRE(m.gestisci(ev(TipoEvento::MostraDomanda), nullptr));
    REQUIRE(m.domanda_in_onda() != nullptr);
    CHECK(m.domanda_in_onda()->testo == "Qual è la capitale dell'Australia?");
}

TEST_CASE("Triello: \"Prossima\" anche all'inizio; senza materie non si parte; niente turni") {
    Triello m(materie_di_prova());
    REQUIRE(m.gestisci(ev(TipoEvento::ProssimaDomanda), nullptr));
    CHECK(m.materia_corrente() == 0);
    CHECK_FALSE(m.gestisci(ev(TipoEvento::PassaTurno), nullptr));
    REQUIRE(m.gestisci(ev(TipoEvento::MostraDomanda), nullptr));
    CHECK_FALSE(m.gestisci(ev(TipoEvento::PassaTurno), nullptr));
    CHECK_FALSE(m.gestisci(ev(TipoEvento::ConfermaGiusta), nullptr));
    CHECK_FALSE(m.gestisci(ev(TipoEvento::ConfermaSbagliata), nullptr));
    CHECK_FALSE(m.gestisci(ev(TipoEvento::TimerScaduto), nullptr));
    CHECK_FALSE(m.gestisci(ev(TipoEvento::Seleziona, 4), nullptr));  // solo A-D

    Triello vuoto({});
    CHECK_FALSE(vuoto.gestisci(ev(TipoEvento::ProssimaDomanda), nullptr));
    CHECK_FALSE(vuoto.gestisci(ev(TipoEvento::ScegliCategoria, 0), nullptr));
    Triello senza_domande({{"Vuota", {}}});
    CHECK(senza_domande.chiusa(0));
    CHECK_FALSE(senza_domande.gestisci(ev(TipoEvento::ScegliCategoria, 0), nullptr));
}

TEST_CASE("Triello: viste ed eventi ammessi; il valore con la materia, la soluzione mai in anticipo") {
    Partita p = in_gioco_triello();
    VistaPubblico pub = vista_pubblico(p);
    REQUIRE(pub.triello.has_value());
    CHECK(pub.triello->stato == "SceltaMateria");
    REQUIRE(pub.triello->materie.size() == 3);
    CHECK(pub.triello->materie[1].nome == "Storia");
    CHECK(pub.triello->materia.empty());
    CHECK_FALSE(pub.triello->valore.has_value());
    CHECK_FALSE(pub.triello->domanda.has_value());

    VistaPlancia pl = vista_plancia(p);
    REQUIRE(pl.triello.has_value());
    REQUIRE(pl.triello->materie.size() == 3);
    CHECK(pl.triello->materie[0].totale == 2);
    CHECK(pl.contenuti.triello_materie == 3);
    CHECK(pl.contenuti.triello_domande == 4);
    CHECK(ammesso(pl, TipoEvento::ScegliCategoria, 2));
    CHECK(ammesso(pl, TipoEvento::ProssimaDomanda, -1));

    // Attesa: il pubblico vede la materia e il valore (29/12), non la domanda; la plancia la domanda con
    // valore e soluzione.
    REQUIRE(p.applica(ev(TipoEvento::ScegliCategoria, 1)));
    pub = vista_pubblico(p);
    CHECK(pub.triello->stato == "AttesaDomanda");
    CHECK(pub.triello->materia == "Storia");
    REQUIRE(pub.triello->valore.has_value());
    CHECK(pub.triello->valore->scossa);
    CHECK_FALSE(pub.triello->domanda.has_value());
    CHECK(pub.triello->stato_domanda.empty());
    pl = vista_plancia(p);
    REQUIRE(pl.triello->anteprima.has_value());
    CHECK(pl.triello->anteprima->scossa);
    CHECK(pl.triello->anteprima->numero == 1);
    REQUIRE(pl.triello->anteprima->alternative.size() == 4);
    CHECK(pl.triello->anteprima->alternative[2].corretta);
    CHECK_FALSE(pl.triello->domanda.has_value());
    CHECK(ammesso(pl, TipoEvento::MostraDomanda, -1));

    // In onda: domanda, alternative neutre e valore.
    REQUIRE(p.applica(ev(TipoEvento::MostraDomanda, -1, 9000)));
    pub = vista_pubblico(p);
    REQUIRE(pub.triello->domanda.has_value());
    CHECK(pub.triello->domanda->testo == "In che anno è caduto il muro di Berlino?");
    REQUIRE(pub.triello->valore.has_value());
    CHECK(pub.triello->valore->scossa);
    REQUIRE(pub.triello->domanda->alternative.size() == 4);
    for (const OpzionePubblico& o : pub.triello->domanda->alternative) CHECK(o.stato == StatoOpzione::Neutra);
    CHECK(pub.triello->apertura_ms == 9000);
    CHECK(pub.triello->comparsa_alternativa_ms == 350);
    CHECK(pub.triello->attesa_esito_ms == 1500);
    CHECK(pub.triello->stato_domanda == "Mostrata");
    pl = vista_plancia(p);
    CHECK(pl.triello->attesa_esito_ms == 1500);
    CHECK(ammesso(pl, TipoEvento::Seleziona, 3));
    CHECK_FALSE(ammesso(pl, TipoEvento::Conferma, -1));
    CHECK_FALSE(ammesso(pl, TipoEvento::ProssimaDomanda, -1));
    CHECK(ammesso(pl, TipoEvento::Rivela, -1));

    // Sbagliata: rossa, la giusta resta neutra; si può scegliere un'altra alternativa.
    REQUIRE(p.applica(ev(TipoEvento::Seleziona, 1)));
    pub = vista_pubblico(p);
    CHECK(pub.triello->domanda->alternative[1].stato == StatoOpzione::Selezionata);
    REQUIRE(p.applica(ev(TipoEvento::Conferma)));
    pub = vista_pubblico(p);
    CHECK(pub.triello->domanda->alternative[1].stato == StatoOpzione::Sbagliata);
    CHECK(pub.triello->domanda->alternative[2].stato == StatoOpzione::Neutra);
    pl = vista_plancia(p);
    CHECK_FALSE(pl.triello->domanda_conclusa);
    CHECK_FALSE(ammesso(pl, TipoEvento::Seleziona, 1));
    CHECK(ammesso(pl, TipoEvento::Seleziona, 2));

    // Giusta: verde, materia chiusa e segnata come chiusa anche sul pubblico.
    REQUIRE(p.applica(ev(TipoEvento::Seleziona, 2)));
    REQUIRE(p.applica(ev(TipoEvento::Conferma)));
    pub = vista_pubblico(p);
    CHECK(pub.triello->stato == "MateriaChiusa");
    CHECK(pub.triello->stato_domanda == "Giusta");
    CHECK(pub.triello->domanda->alternative[2].stato == StatoOpzione::Giusta);
    CHECK(pub.triello->materie[1].chiusa);
    pl = vista_plancia(p);
    CHECK(pl.triello->materie[1].vinta);
    CHECK(pl.triello->domanda_conclusa);
    CHECK(ammesso(pl, TipoEvento::ProssimaDomanda, -1));
    CHECK(ammesso(pl, TipoEvento::ScegliCategoria, 0));
    CHECK_FALSE(ammesso(pl, TipoEvento::ScegliCategoria, 1));

    // Annulla: torna la selezione gialla e la materia riapre.
    REQUIRE(p.applica(ev(TipoEvento::Annulla)));
    pub = vista_pubblico(p);
    CHECK(pub.triello->stato == "DomandaInGioco");
    CHECK(pub.triello->domanda->alternative[2].stato == StatoOpzione::Selezionata);
    CHECK(pub.triello->domanda->alternative[1].stato == StatoOpzione::Sbagliata);
    CHECK_FALSE(pub.triello->materie[1].chiusa);

    // Rivela: la giusta compare come soluzione.
    REQUIRE(p.applica(ev(TipoEvento::Rivela)));
    pub = vista_pubblico(p);
    CHECK(pub.triello->domanda->alternative[2].stato == StatoOpzione::Soluzione);
    CHECK(pub.triello->stato == "MateriaChiusa");
}
