#include <doctest/doctest.h>

#include "lascossa/date.hpp"
#include "lascossa/partita.hpp"
#include "lascossa/viste.hpp"

using namespace lascossa;
using S = Date::Stato;
using D = CicloDomanda::Stato;

namespace {
// Round 0: 1914, 1939, 1945, 1968 con due domande; round 1: 1492, 1789, 1861, 1946 con una.
std::vector<RoundDate> round_di_prova() {
    return {
        {{"1914", "1939", "1945", "1968"},
         {{"Inizio della Prima guerra mondiale", 0}, {"Fine della Seconda guerra mondiale", 2}}},
        {{"1492", "1789", "1861", "1946"}, {{"Proclamazione del Regno d'Italia", 2}}},
    };
}
Evento ev(TipoEvento t, int arg = -1, std::int64_t ora = 0) { return {t, arg, ora}; }

Partita in_gioco_date() {
    Configurazione cfg;
    cfg.date = {1500, 800};
    Contenuti c;
    c.estas = {{"Fiumi italiani", {{"Po", true}}}};
    c.date = round_di_prova();
    Partita p(cfg, c);
    REQUIRE(p.applica(ev(TipoEvento::AvviaSerata)));
    REQUIRE(p.applica(ev(TipoEvento::ScegliModalita, static_cast<int>(IdModalita::Date))));
    return p;
}
}  // namespace

TEST_CASE("Date: round, attesa, anno sbagliato che resta rosso, giusta, domanda successiva") {
    Date m(round_di_prova());
    CHECK(m.stato() == S::SceltaRound);
    CHECK_FALSE(m.gestisci(ev(TipoEvento::MostraDomanda), nullptr));
    CHECK_FALSE(m.gestisci(ev(TipoEvento::ScegliCategoria, 5), nullptr));

    Traccia t;
    REQUIRE(m.gestisci(ev(TipoEvento::ScegliCategoria, 0, 7000), &t));
    CHECK(m.stato() == S::AttesaDomanda);
    CHECK(m.apertura_round_ms() == 7000);
    CHECK(m.domanda_corrente() == nullptr);
    REQUIRE(m.prossima_domanda() != nullptr);
    CHECK(m.prossima_domanda()->testo == "Inizio della Prima guerra mondiale");
    CHECK(m.giocate(0) == 0);  // la domanda si consuma solo quando va in gioco
    CHECK_FALSE(m.gestisci(ev(TipoEvento::ScegliCategoria, 0), nullptr));  // già scelto
    CHECK_FALSE(m.gestisci(ev(TipoEvento::Seleziona, 0), nullptr));

    REQUIRE(m.gestisci(ev(TipoEvento::MostraDomanda), &t));
    CHECK(m.stato() == S::DomandaInGioco);
    CHECK(m.giocate(0) == 1);
    REQUIRE(m.domanda() != nullptr);

    // 1939 sbagliato: rosso, la domanda resta aperta e non si può andare avanti
    REQUIRE(m.gestisci(ev(TipoEvento::Seleziona, 1), &t));
    REQUIRE(m.gestisci(ev(TipoEvento::Conferma), &t));
    CHECK(m.domanda()->stato() == D::Sbagliata);
    CHECK(m.domanda()->bruciata(1));
    CHECK_FALSE(m.domanda()->conclusa());
    CHECK_FALSE(m.gestisci(ev(TipoEvento::ProssimaDomanda), nullptr));
    CHECK_FALSE(m.gestisci(ev(TipoEvento::ScegliCategoria, 1), nullptr));
    CHECK_FALSE(m.gestisci(ev(TipoEvento::Seleziona, 1), nullptr));  // l'anno rosso non si sceglie più

    // un altro concorrente: 1914, giusto
    REQUIRE(m.gestisci(ev(TipoEvento::Seleziona, 0), &t));
    REQUIRE(m.gestisci(ev(TipoEvento::Conferma), &t));
    CHECK(m.domanda()->stato() == D::Giusta);
    CHECK(m.domanda()->bruciata(1));  // il rosso resta fino alla domanda successiva

    REQUIRE(m.gestisci(ev(TipoEvento::ProssimaDomanda), &t));
    CHECK(m.stato() == S::AttesaDomanda);
    CHECK(m.domanda() == nullptr);  // la domanda nuova riparte con gli anni neutri
    CHECK(m.apertura_round_ms() == 7000);  // stesso round: gli anni non ricompaiono
    REQUIRE(m.gestisci(ev(TipoEvento::MostraDomanda), &t));
    CHECK(m.domanda_corrente()->testo == "Fine della Seconda guerra mondiale");
    CHECK_FALSE(m.domanda()->bruciata(1));

    REQUIRE(m.gestisci(ev(TipoEvento::Rivela), &t));
    CHECK(m.domanda()->stato() == D::Rivelata);
    REQUIRE(m.gestisci(ev(TipoEvento::ProssimaDomanda), &t));
    CHECK(m.stato() == S::RoundFinito);
    CHECK_FALSE(m.gestisci(ev(TipoEvento::ScegliCategoria, 0), nullptr));  // round esaurito

    REQUIRE(m.gestisci(ev(TipoEvento::ScegliCategoria, 1, 9000), &t));
    CHECK(m.apertura_round_ms() == 9000);
    CHECK(t.back().macchina == "Date");
    CHECK(t.back().da == "RoundFinito");
    CHECK(t.back().a == "AttesaDomanda");
}

TEST_CASE("Date: niente turni, solo eventi delle modalità a scelta") {
    Date m(round_di_prova());
    REQUIRE(m.gestisci(ev(TipoEvento::ScegliCategoria, 0), nullptr));
    CHECK_FALSE(m.gestisci(ev(TipoEvento::PassaTurno), nullptr));
    REQUIRE(m.gestisci(ev(TipoEvento::MostraDomanda), nullptr));
    CHECK_FALSE(m.gestisci(ev(TipoEvento::PassaTurno), nullptr));
    CHECK_FALSE(m.gestisci(ev(TipoEvento::ConfermaGiusta), nullptr));
    CHECK_FALSE(m.gestisci(ev(TipoEvento::ConfermaSbagliata), nullptr));
    CHECK_FALSE(m.gestisci(ev(TipoEvento::TimerScaduto), nullptr));
}

TEST_CASE("Date: un round ripreso continua dalla domanda successiva") {
    Date m(round_di_prova());
    REQUIRE(m.gestisci(ev(TipoEvento::ScegliCategoria, 0), nullptr));
    REQUIRE(m.gestisci(ev(TipoEvento::MostraDomanda), nullptr));
    REQUIRE(m.gestisci(ev(TipoEvento::Seleziona, 0), nullptr));
    REQUIRE(m.gestisci(ev(TipoEvento::Conferma), nullptr));
    REQUIRE(m.gestisci(ev(TipoEvento::ScegliCategoria, 1), nullptr));  // cambio round a domanda conclusa
    REQUIRE(m.gestisci(ev(TipoEvento::ScegliCategoria, 0), nullptr));  // in attesa: cambio libero
    REQUIRE(m.prossima_domanda() != nullptr);
    CHECK(m.prossima_domanda()->testo == "Fine della Seconda guerra mondiale");
    CHECK(m.giocate(1) == 0);  // il round 1 è stato solo aperto
}

TEST_CASE("Date: viste ed eventi ammessi; il pubblico non vede mai l'anno giusto prima del giudizio") {
    Partita p = in_gioco_date();
    VistaPubblico pub = vista_pubblico(p);
    REQUIRE(pub.date.has_value());
    CHECK(pub.date->stato == "SceltaRound");
    CHECK(pub.date->anni.empty());

    VistaPlancia pl = vista_plancia(p);
    REQUIRE(pl.date.has_value());
    REQUIRE(pl.date->round.size() == 2);
    CHECK(pl.date->round[0].nome == "1914 \xC2\xB7 1939 \xC2\xB7 1945 \xC2\xB7 1968");
    CHECK(pl.contenuti.date_round == 2);
    CHECK(pl.contenuti.date_domande == 3);
    const auto ammesso = [&](TipoEvento t, int arg) {
        for (const EventoAmmesso& a : pl.ammessi)
            if (a.tipo == t && a.arg == arg) return true;
        return false;
    };
    CHECK(ammesso(TipoEvento::ScegliCategoria, 0));
    CHECK(ammesso(TipoEvento::ScegliCategoria, 1));

    REQUIRE(p.applica(ev(TipoEvento::ScegliCategoria, 0, 5000)));
    pub = vista_pubblico(p);
    CHECK(pub.date->stato == "AttesaDomanda");
    REQUIRE(pub.date->anni.size() == 4);
    CHECK(pub.date->anni[3].etichetta == "1968");
    CHECK(pub.date->domanda.empty());  // la domanda in arrivo resta in plancia
    CHECK(pub.date->apertura_round_ms == 5000);
    CHECK(pub.date->comparsa_anno_ms == 800);
    CHECK(pub.date->attesa_esito_ms == 1500);
    pl = vista_plancia(p);
    REQUIRE(pl.date->anteprima.has_value());
    CHECK(pl.date->anteprima->anno_corretto == "1914");
    CHECK(pl.date->anni[0].corretta);

    REQUIRE(p.applica(ev(TipoEvento::MostraDomanda)));
    pub = vista_pubblico(p);
    CHECK(pub.date->domanda == "Inizio della Prima guerra mondiale");
    for (const OpzionePubblico& o : pub.date->anni) CHECK(o.stato == StatoOpzione::Neutra);
    pl = vista_plancia(p);
    CHECK(ammesso(TipoEvento::Seleziona, 3));
    CHECK_FALSE(ammesso(TipoEvento::PassaTurno, -1));

    REQUIRE(p.applica(ev(TipoEvento::Seleziona, 2)));
    REQUIRE(p.applica(ev(TipoEvento::Conferma)));
    pub = vista_pubblico(p);
    CHECK(pub.date->anni[2].stato == StatoOpzione::Sbagliata);
    CHECK(pub.date->anni[0].stato == StatoOpzione::Neutra);  // il giusto non si vede ancora
    pl = vista_plancia(p);
    CHECK(pl.date->stato_domanda == "Sbagliata");
    CHECK_FALSE(pl.date->domanda_conclusa);
    CHECK_FALSE(ammesso(TipoEvento::Seleziona, 2));
    CHECK(ammesso(TipoEvento::Seleziona, 0));
    CHECK_FALSE(ammesso(TipoEvento::ProssimaDomanda, -1));

    REQUIRE(p.applica(ev(TipoEvento::Seleziona, 0)));
    REQUIRE(p.applica(ev(TipoEvento::Conferma)));
    pub = vista_pubblico(p);
    CHECK(pub.date->anni[0].stato == StatoOpzione::Giusta);
    CHECK(pub.date->anni[2].stato == StatoOpzione::Sbagliata);

    // Annulla: si torna all'anno selezionato, il rosso di prima resta
    REQUIRE(p.applica(ev(TipoEvento::Annulla)));
    pub = vista_pubblico(p);
    CHECK(pub.date->anni[0].stato == StatoOpzione::Selezionata);
    CHECK(pub.date->anni[2].stato == StatoOpzione::Sbagliata);
    CHECK(pub.date->apertura_round_ms == 5000);  // il replay non fa ricomparire gli anni
}
