#include <doctest/doctest.h>

#include "lascossa/lascossa.hpp"
#include "lascossa/partita.hpp"
#include "lascossa/viste.hpp"

using namespace lascossa;
using S = LaScossa::Stato;
using C = CicloScossa::Stato;

namespace {
// Round 0: la scossa è Barcellona (indice 7); round 1: Plutone (indice 3).
std::vector<RoundScossa> round_di_prova() {
    return {
        {"Quali sono capitali europee?",
         {"Roma", "Parigi", "Madrid", "Berlino", "Lisbona", "Vienna", "Atene", "Barcellona", "Dublino"},
         7},
        {"Quali sono pianeti del Sistema solare?",
         {"Mercurio", "Venere", "Terra", "Plutone", "Marte", "Giove", "Saturno", "Urano", "Nettuno"},
         3},
    };
}
Evento ev(TipoEvento t, int arg = -1, std::int64_t ora = 0) { return {t, arg, ora}; }

// Sceglie e conferma l'alternativa i.
void scegli(LaScossa& m, int i) {
    REQUIRE(m.gestisci(ev(TipoEvento::Seleziona, i), nullptr));
    REQUIRE(m.gestisci(ev(TipoEvento::Conferma), nullptr));
}

Partita in_gioco_scossa() {
    Configurazione cfg;
    cfg.lascossa = {1800, 250};
    Contenuti c;
    c.estas = {{"Fiumi italiani", {{"Po", true}}}};
    c.lascossa = round_di_prova();
    Partita p(cfg, c);
    REQUIRE(p.applica(ev(TipoEvento::AvviaSerata)));
    REQUIRE(p.applica(ev(TipoEvento::ScegliModalita, static_cast<int>(IdModalita::LaScossa))));
    return p;
}
}  // namespace

TEST_CASE("CicloScossa: le giuste restano verdi e il round continua, la scossa lo chiude") {
    CicloScossa c(7);
    Traccia t;
    CHECK_FALSE(c.gestisci(ev(TipoEvento::Conferma), nullptr));  // niente da confermare
    REQUIRE(c.gestisci(ev(TipoEvento::Seleziona, 0), &t));
    CHECK(c.stato() == C::Selezionata);
    REQUIRE(c.gestisci(ev(TipoEvento::Seleziona, 1), &t));  // correzione di un clic
    CHECK(c.selezionata() == 1);
    REQUIRE(c.gestisci(ev(TipoEvento::Conferma), &t));
    CHECK(c.stato() == C::Aperto);
    CHECK(c.presa(1));
    CHECK_FALSE(c.presa(0));
    CHECK(c.prese() == 1);
    CHECK_FALSE(c.concluso());
    CHECK_FALSE(c.gestisci(ev(TipoEvento::Seleziona, 1), nullptr));  // già verde
    CHECK_FALSE(c.gestisci(ev(TipoEvento::Seleziona, 9), nullptr));  // inesistente

    REQUIRE(c.gestisci(ev(TipoEvento::Seleziona, 7), &t));
    REQUIRE(c.gestisci(ev(TipoEvento::Conferma), &t));
    CHECK(c.stato() == C::Scossa);
    CHECK(c.concluso());
    CHECK(c.prese() == 1);
    CHECK_FALSE(c.gestisci(ev(TipoEvento::Seleziona, 2), nullptr));
    CHECK_FALSE(c.gestisci(ev(TipoEvento::Rivela), nullptr));
    CHECK(t.back().macchina == "RoundScossa");
    CHECK(t.back().da == "Selezionata");
    CHECK(t.back().a == "Scossa");
}

TEST_CASE("CicloScossa: 8 giuste su 8 chiudono il round; Rivela da Aperto o da Selezionata") {
    CicloScossa c(4);
    for (int i : {0, 1, 2, 3, 5, 6, 7}) {
        REQUIRE(c.gestisci(ev(TipoEvento::Seleziona, i), nullptr));
        REQUIRE(c.gestisci(ev(TipoEvento::Conferma), nullptr));
    }
    CHECK(c.stato() == C::Aperto);  // 7 giuste su 8: si continua (la scossa è la 4)
    CHECK(c.prese() == 7);
    REQUIRE(c.gestisci(ev(TipoEvento::Seleziona, 8), nullptr));
    REQUIRE(c.gestisci(ev(TipoEvento::Conferma), nullptr));
    CHECK(c.stato() == C::Superato);
    CHECK(c.prese() == 8);
    CHECK(c.concluso());

    CicloScossa r(0);
    REQUIRE(r.gestisci(ev(TipoEvento::Rivela), nullptr));
    CHECK(r.stato() == C::Rivelato);
    CicloScossa q(0);
    REQUIRE(q.gestisci(ev(TipoEvento::Seleziona, 2), nullptr));
    REQUIRE(q.gestisci(ev(TipoEvento::Rivela), nullptr));  // il concorrente ci ripensa e si ferma
    CHECK(q.stato() == C::Rivelato);
}

TEST_CASE("LaScossa: attesa con la sola domanda, alternative in onda, cambio round a round concluso") {
    LaScossa m(round_di_prova());
    CHECK(m.stato() == S::SceltaRound);
    CHECK_FALSE(m.gestisci(ev(TipoEvento::MostraDomanda), nullptr));
    CHECK_FALSE(m.gestisci(ev(TipoEvento::ScegliCategoria, 5), nullptr));

    Traccia t;
    REQUIRE(m.gestisci(ev(TipoEvento::ScegliCategoria, 1), &t));
    CHECK(m.stato() == S::AttesaRound);
    REQUIRE(m.round_aperto() != nullptr);
    CHECK(m.round_aperto()->scossa == 3);
    CHECK(m.ciclo() == nullptr);
    CHECK_FALSE(m.giocato(1));  // in attesa il round non è ancora bruciato
    CHECK_FALSE(m.gestisci(ev(TipoEvento::ScegliCategoria, 1), nullptr));  // già scelto
    CHECK_FALSE(m.gestisci(ev(TipoEvento::Seleziona, 0), nullptr));
    CHECK_FALSE(m.gestisci(ev(TipoEvento::ProssimaDomanda), nullptr));
    REQUIRE(m.gestisci(ev(TipoEvento::ScegliCategoria, 0), &t));  // in attesa: cambio libero

    REQUIRE(m.gestisci(ev(TipoEvento::MostraDomanda, -1, 8000), &t));
    CHECK(m.stato() == S::RoundInGioco);
    CHECK(m.giocato(0));
    CHECK(m.apertura_ms() == 8000);
    REQUIRE(m.ciclo() != nullptr);

    scegli(m, 0);
    CHECK(m.ciclo()->stato() == C::Aperto);
    CHECK_FALSE(m.gestisci(ev(TipoEvento::ProssimaDomanda), nullptr));  // round aperto
    CHECK_FALSE(m.gestisci(ev(TipoEvento::ScegliCategoria, 1), nullptr));
    scegli(m, 7);  // Barcellona: scossa
    CHECK(m.ciclo()->stato() == C::Scossa);
    CHECK_FALSE(m.gestisci(ev(TipoEvento::ScegliCategoria, 0), nullptr));  // già giocato

    REQUIRE(m.gestisci(ev(TipoEvento::ProssimaDomanda), &t));  // primo non giocato: il round 1
    CHECK(m.stato() == S::AttesaRound);
    CHECK(m.round_corrente() == 1);
    CHECK(m.ciclo() == nullptr);
    REQUIRE(m.gestisci(ev(TipoEvento::MostraDomanda), &t));
    REQUIRE(m.gestisci(ev(TipoEvento::Rivela), &t));
    REQUIRE(m.gestisci(ev(TipoEvento::ProssimaDomanda), &t));
    CHECK(m.stato() == S::Finita);
    CHECK(m.round_aperto() == nullptr);
    CHECK_FALSE(m.gestisci(ev(TipoEvento::ProssimaDomanda), nullptr));
    CHECK_FALSE(m.gestisci(ev(TipoEvento::ScegliCategoria, 0), nullptr));
    CHECK(t.back().macchina == "LaScossa");
    CHECK(t.back().da == "RoundInGioco");
    CHECK(t.back().a == "Finita");
}

TEST_CASE("LaScossa: \"Prossimo round\" anche all'inizio; senza round non si parte") {
    LaScossa m(round_di_prova());
    REQUIRE(m.gestisci(ev(TipoEvento::ProssimaDomanda), nullptr));
    CHECK(m.round_corrente() == 0);
    LaScossa vuota({});
    CHECK_FALSE(vuota.gestisci(ev(TipoEvento::ProssimaDomanda), nullptr));
    CHECK_FALSE(vuota.gestisci(ev(TipoEvento::ScegliCategoria, 0), nullptr));
}

TEST_CASE("LaScossa: niente turni né giudizio del conduttore") {
    LaScossa m(round_di_prova());
    REQUIRE(m.gestisci(ev(TipoEvento::ScegliCategoria, 0), nullptr));
    CHECK_FALSE(m.gestisci(ev(TipoEvento::PassaTurno), nullptr));
    REQUIRE(m.gestisci(ev(TipoEvento::MostraDomanda), nullptr));
    CHECK_FALSE(m.gestisci(ev(TipoEvento::PassaTurno), nullptr));
    CHECK_FALSE(m.gestisci(ev(TipoEvento::ConfermaGiusta), nullptr));
    CHECK_FALSE(m.gestisci(ev(TipoEvento::ConfermaSbagliata), nullptr));
    CHECK_FALSE(m.gestisci(ev(TipoEvento::TimerScaduto), nullptr));
}

TEST_CASE("LaScossa: viste ed eventi ammessi; il pubblico non vede mai la scossa prima del giudizio") {
    Partita p = in_gioco_scossa();
    const auto ammesso = [&](const VistaPlancia& pl, TipoEvento t, int arg) {
        for (const EventoAmmesso& a : pl.ammessi)
            if (a.tipo == t && a.arg == arg) return true;
        return false;
    };
    VistaPubblico pub = vista_pubblico(p);
    REQUIRE(pub.lascossa.has_value());
    CHECK(pub.lascossa->stato == "SceltaRound");
    CHECK(pub.lascossa->domanda.empty());
    CHECK(pub.lascossa->alternative.empty());

    VistaPlancia pl = vista_plancia(p);
    REQUIRE(pl.lascossa.has_value());
    REQUIRE(pl.lascossa->round.size() == 2);
    CHECK(pl.lascossa->round[0].nome == "Quali sono capitali europee?");
    CHECK(pl.contenuti.lascossa_round == 2);
    CHECK(ammesso(pl, TipoEvento::ScegliCategoria, 1));
    CHECK(ammesso(pl, TipoEvento::ProssimaDomanda, -1));

    // Attesa: il pubblico vede la domanda e nient'altro; la plancia già alternative e scossa.
    REQUIRE(p.applica(ev(TipoEvento::ScegliCategoria, 0)));
    pub = vista_pubblico(p);
    CHECK(pub.lascossa->stato == "AttesaRound");
    CHECK(pub.lascossa->domanda == "Quali sono capitali europee?");
    CHECK(pub.lascossa->alternative.empty());
    pl = vista_plancia(p);
    CHECK(pl.lascossa->scossa == 7);
    REQUIRE(pl.lascossa->alternative.size() == 9);
    CHECK_FALSE(pl.lascossa->alternative[7].corretta);
    CHECK(pl.lascossa->alternative[0].corretta);
    CHECK(pl.lascossa->stato_round.empty());

    REQUIRE(p.applica(ev(TipoEvento::MostraDomanda, -1, 6000)));
    pub = vista_pubblico(p);
    REQUIRE(pub.lascossa->alternative.size() == 9);
    CHECK(pub.lascossa->alternative[7].etichetta == "Barcellona");
    for (const OpzionePubblico& o : pub.lascossa->alternative) CHECK(o.stato == StatoOpzione::Neutra);
    CHECK(pub.lascossa->apertura_ms == 6000);
    CHECK(pub.lascossa->comparsa_alternativa_ms == 250);
    CHECK(pub.lascossa->attesa_esito_ms == 1800);
    CHECK(pub.lascossa->stato_round == "Aperto");
    pl = vista_plancia(p);
    CHECK(ammesso(pl, TipoEvento::Seleziona, 8));
    CHECK_FALSE(ammesso(pl, TipoEvento::Conferma, -1));
    CHECK_FALSE(ammesso(pl, TipoEvento::ProssimaDomanda, -1));

    // Una giusta: verde, la scossa ancora invisibile.
    REQUIRE(p.applica(ev(TipoEvento::Seleziona, 2)));
    pub = vista_pubblico(p);
    CHECK(pub.lascossa->alternative[2].stato == StatoOpzione::Selezionata);
    REQUIRE(p.applica(ev(TipoEvento::Conferma)));
    pub = vista_pubblico(p);
    CHECK(pub.lascossa->alternative[2].stato == StatoOpzione::Giusta);
    CHECK(pub.lascossa->alternative[7].stato == StatoOpzione::Neutra);
    pl = vista_plancia(p);
    CHECK(pl.lascossa->prese == 1);
    CHECK_FALSE(pl.lascossa->round_concluso);
    CHECK_FALSE(ammesso(pl, TipoEvento::Seleziona, 2));

    // La scossa: rossa, le giuste non scelte restano neutre (decisione 3a).
    REQUIRE(p.applica(ev(TipoEvento::Seleziona, 7)));
    REQUIRE(p.applica(ev(TipoEvento::Conferma)));
    pub = vista_pubblico(p);
    CHECK(pub.lascossa->stato_round == "Scossa");
    CHECK(pub.lascossa->alternative[7].stato == StatoOpzione::Sbagliata);
    CHECK(pub.lascossa->alternative[2].stato == StatoOpzione::Giusta);
    CHECK(pub.lascossa->alternative[0].stato == StatoOpzione::Neutra);
    pl = vista_plancia(p);
    CHECK(pl.lascossa->round_concluso);
    CHECK(ammesso(pl, TipoEvento::ProssimaDomanda, -1));
    CHECK(ammesso(pl, TipoEvento::ScegliCategoria, 1));
    CHECK_FALSE(ammesso(pl, TipoEvento::ScegliCategoria, 0));

    // Annulla: torna la scossa gialla, il verde resta.
    REQUIRE(p.applica(ev(TipoEvento::Annulla)));
    pub = vista_pubblico(p);
    CHECK(pub.lascossa->alternative[7].stato == StatoOpzione::Selezionata);
    CHECK(pub.lascossa->alternative[2].stato == StatoOpzione::Giusta);
    CHECK(pub.lascossa->apertura_ms == 6000);  // il replay non fa ricomparire le alternative

    // Rivela: la scossa compare come soluzione.
    REQUIRE(p.applica(ev(TipoEvento::Rivela)));
    pub = vista_pubblico(p);
    CHECK(pub.lascossa->stato_round == "Rivelato");
    CHECK(pub.lascossa->alternative[7].stato == StatoOpzione::Soluzione);
    CHECK(pub.lascossa->alternative[0].stato == StatoOpzione::Neutra);
}
