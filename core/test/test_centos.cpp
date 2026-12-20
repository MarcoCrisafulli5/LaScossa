#include <doctest/doctest.h>

#include "lascossa/centos.hpp"
#include "lascossa/partita.hpp"
#include "lascossa/viste.hpp"

using namespace lascossa;
using S = Centos::Stato;
using T = TimerGioco::Stato;

namespace {
constexpr std::int64_t kManche = 100000;
constexpr std::int64_t kTentativo = 5000;

std::vector<DomandaCentos> domande() {
    return {
        {"Qual è la capitale del Portogallo?", "Lisbona"},
        {"Quante zampe ha un ragno?", "Otto"},
        {"Chi ha scritto I promessi sposi?", ""},  // senza risposta nel CSV
    };
}
Evento ev(TipoEvento t, std::int64_t ora = 0, int arg = -1) { return {t, arg, ora}; }
Centos nuova() { return Centos(domande(), kManche, kTentativo, 2); }

Partita in_gioco_centos() {
    Configurazione cfg;
    cfg.centos = {static_cast<int>(kManche), static_cast<int>(kTentativo), 2, 0};  // ritardo: test a parte
    Contenuti c;
    c.estas = {{"Fiumi italiani", {{"Po", true}}}};
    c.centos = domande();
    Partita p(cfg, c);
    REQUIRE(p.applica(ev(TipoEvento::AvviaSerata)));
    REQUIRE(p.applica(ev(TipoEvento::ScegliModalita, 0, static_cast<int>(IdModalita::Centos))));
    return p;
}
const Centos& centos(const Partita& p) { return dynamic_cast<const Centos&>(*p.serata().modalita()); }
}  // namespace

TEST_CASE("Centos: avvio della manche, 5 s comandati dalla plancia, prossima domanda") {
    Centos m = nuova();
    CHECK(m.stato() == S::Pronta);
    CHECK(m.domanda_in_onda() == nullptr);
    REQUIRE(m.prossima_domanda() != nullptr);
    CHECK(m.prossima_domanda()->testo == "Qual è la capitale del Portogallo?");
    CHECK_FALSE(m.prossima_scadenza().has_value());
    CHECK_FALSE(m.gestisci(ev(TipoEvento::AvviaTimer), nullptr));      // prima si avvia la manche
    CHECK_FALSE(m.gestisci(ev(TipoEvento::ProssimaDomanda), nullptr));

    Traccia t;
    REQUIRE(m.gestisci(ev(TipoEvento::MostraDomanda, 1000), &t));
    CHECK(m.stato() == S::InCorso);
    CHECK(m.manche() == 1);
    CHECK(m.giocate() == 1);
    REQUIRE(m.domanda_in_onda() != nullptr);
    CHECK(m.domanda_in_onda()->risposta == "Lisbona");
    CHECK(m.timer_manche().stato() == T::Corre);
    CHECK(m.timer_tentativo().stato() == T::Spento);  // pieni e fermi: li avviano i conduttori
    CHECK(*m.prossima_scadenza() == 101000);
    REQUIRE(t.size() == 1);
    CHECK(t[0].macchina == "Centos");
    CHECK(t[0].da == "Pronta");
    CHECK(t[0].a == "InCorso");

    // Primo concorrente: 5 s. La loro scadenza non cambia la domanda.
    REQUIRE(m.gestisci(ev(TipoEvento::AvviaTimer, 2000), &t));
    CHECK(m.avvii() == 1);
    CHECK(*m.prossima_scadenza() == 7000);  // la più vicina tra le due
    CHECK(t.back().evento == TipoEvento::AvviaTimer);
    CHECK(t.back().da == "InCorso");
    CHECK(t.back().a == "InCorso");
    CHECK_FALSE(m.gestisci(ev(TipoEvento::TimerScaduto, 6999), nullptr));  // troppo presto
    REQUIRE(m.gestisci(ev(TipoEvento::TimerScaduto, 7000), nullptr));
    CHECK(m.stato() == S::InCorso);
    CHECK(m.timer_tentativo().stato() == T::Scaduto);
    CHECK(m.domanda_in_onda()->testo == "Qual è la capitale del Portogallo?");
    CHECK(*m.prossima_scadenza() == 101000);  // resta la manche

    // Secondo concorrente: i 5 s ripartono da capo; un terzo avvio è rifiutato.
    REQUIRE(m.gestisci(ev(TipoEvento::AvviaTimer, 8000), nullptr));
    CHECK(m.avvii() == 2);
    CHECK(*m.prossima_scadenza() == 13000);
    CHECK_FALSE(m.gestisci(ev(TipoEvento::AvviaTimer, 9000), nullptr));

    // Prossima domanda: 5 s di nuovo pieni e fermi, la manche continua senza fermarsi.
    REQUIRE(m.gestisci(ev(TipoEvento::ProssimaDomanda, 10000), nullptr));
    CHECK(m.stato() == S::InCorso);
    CHECK(m.giocate() == 2);
    CHECK(m.domanda_in_onda()->testo == "Quante zampe ha un ragno?");
    CHECK(m.avvii() == 0);
    CHECK(m.timer_tentativo().stato() == T::Spento);
    CHECK(m.timer_manche().stato() == T::Corre);
    CHECK(*m.prossima_scadenza() == 101000);
    // si può passare alla prossima anche con i 5 s che corrono
    REQUIRE(m.gestisci(ev(TipoEvento::AvviaTimer, 11000), nullptr));
    REQUIRE(m.gestisci(ev(TipoEvento::ProssimaDomanda, 12000), nullptr));
    CHECK(m.timer_tentativo().stato() == T::Spento);
}

TEST_CASE("Centos: niente giudizio né turni nell'app") {
    Centos m = nuova();
    REQUIRE(m.gestisci(ev(TipoEvento::MostraDomanda, 0), nullptr));
    for (TipoEvento e : {TipoEvento::ConfermaGiusta, TipoEvento::ConfermaSbagliata, TipoEvento::Rivela,
                         TipoEvento::PassaTurno, TipoEvento::Seleziona, TipoEvento::Conferma,
                         TipoEvento::ScegliCategoria, TipoEvento::MostraDomanda}) {
        const Esito r = m.gestisci(ev(e, 100, 0), nullptr);
        CHECK_FALSE(r);
        CHECK_FALSE(r.motivo.empty());
    }
    CHECK(m.stato() == S::InCorso);
}

TEST_CASE("Centos: la manche scade anche con i 5 s che corrono; nuova manche con le domande rimaste") {
    Centos m = nuova();
    REQUIRE(m.gestisci(ev(TipoEvento::MostraDomanda, 0), nullptr));
    REQUIRE(m.gestisci(ev(TipoEvento::AvviaTimer, 98000), nullptr));  // scadrebbe a 103000
    CHECK(*m.prossima_scadenza() == 100000);
    REQUIRE(m.gestisci(ev(TipoEvento::TimerScaduto, 100000), nullptr));
    CHECK(m.stato() == S::TempoScaduto);
    CHECK(m.domanda_in_onda() == nullptr);
    CHECK(m.timer_tentativo().stato() == T::Fermo);
    CHECK_FALSE(m.prossima_scadenza().has_value());
    CHECK_FALSE(m.gestisci(ev(TipoEvento::AvviaTimer, 100500), nullptr));
    CHECK_FALSE(m.gestisci(ev(TipoEvento::ProssimaDomanda, 100500), nullptr));

    REQUIRE(m.gestisci(ev(TipoEvento::MostraDomanda, 200000), nullptr));
    CHECK(m.stato() == S::InCorso);
    CHECK(m.manche() == 2);
    CHECK(m.domanda_in_onda()->testo == "Quante zampe ha un ragno?");  // la prima è bruciata
    CHECK(*m.prossima_scadenza() == 300000);
}

TEST_CASE("Centos: se scadono insieme vince la manche") {
    Centos m = nuova();
    REQUIRE(m.gestisci(ev(TipoEvento::MostraDomanda, 0), nullptr));
    REQUIRE(m.gestisci(ev(TipoEvento::AvviaTimer, 95000), nullptr));  // scade a 100000 come la manche
    REQUIRE(m.gestisci(ev(TipoEvento::TimerScaduto, 100000), nullptr));
    CHECK(m.stato() == S::TempoScaduto);
}

TEST_CASE("Centos: finite le domande la modalità finisce; senza domande è già finita") {
    Centos m = nuova();
    REQUIRE(m.gestisci(ev(TipoEvento::MostraDomanda, 0), nullptr));
    REQUIRE(m.gestisci(ev(TipoEvento::ProssimaDomanda, 1000), nullptr));
    REQUIRE(m.gestisci(ev(TipoEvento::ProssimaDomanda, 2000), nullptr));
    CHECK(m.prossima_domanda() == nullptr);
    REQUIRE(m.gestisci(ev(TipoEvento::AvviaTimer, 3000), nullptr));
    REQUIRE(m.gestisci(ev(TipoEvento::ProssimaDomanda, 4000), nullptr));  // era l'ultima
    CHECK(m.stato() == S::Finita);
    CHECK(m.timer_manche().stato() == T::Fermo);
    CHECK(m.timer_tentativo().stato() == T::Fermo);
    CHECK_FALSE(m.prossima_scadenza().has_value());
    CHECK_FALSE(m.gestisci(ev(TipoEvento::MostraDomanda, 5000), nullptr));

    // Manche scaduta sull'ultima domanda: non c'è materiale per un'altra.
    Centos u = nuova();
    REQUIRE(u.gestisci(ev(TipoEvento::MostraDomanda, 0), nullptr));
    REQUIRE(u.gestisci(ev(TipoEvento::ProssimaDomanda, 1000), nullptr));
    REQUIRE(u.gestisci(ev(TipoEvento::ProssimaDomanda, 2000), nullptr));
    REQUIRE(u.gestisci(ev(TipoEvento::TimerScaduto, 100000), nullptr));
    CHECK(u.stato() == S::TempoScaduto);
    CHECK_FALSE(u.gestisci(ev(TipoEvento::MostraDomanda, 200000), nullptr));

    Centos vuota({}, kManche, kTentativo, 2);
    CHECK(vuota.stato() == S::Finita);
}

TEST_CASE("Centos: la pausa generale congela i due timer e blocca i 5 s") {
    Partita p = in_gioco_centos();
    REQUIRE(p.applica(ev(TipoEvento::MostraDomanda, 0)));
    REQUIRE(p.applica(ev(TipoEvento::AvviaTimer, 10000)));  // 5 s fino a 15000
    REQUIRE(p.applica(ev(TipoEvento::PausaGenerale, 12000)));
    CHECK_FALSE(p.serata().prossima_scadenza().has_value());
    CHECK(centos(p).timer_manche().residuo_ms() == 88000);
    CHECK(centos(p).timer_tentativo().residuo_ms() == 3000);
    CHECK_FALSE(p.applica(ev(TipoEvento::AvviaTimer, 13000)));
    CHECK_FALSE(p.applica(ev(TipoEvento::ProssimaDomanda, 13000)));

    REQUIRE(p.applica(ev(TipoEvento::RiprendiGenerale, 50000)));
    CHECK(*p.serata().prossima_scadenza() == 53000);
    CHECK(centos(p).timer_manche().scadenza_ms() == 138000);
}

TEST_CASE("Centos: la manche parte ritardo_ms dopo la prima domanda (20/12)") {
    Centos m(domande(), kManche, kTentativo, 2, 1500);
    REQUIRE(m.gestisci(ev(TipoEvento::MostraDomanda, 1000), nullptr));
    REQUIRE(m.domanda_in_onda() != nullptr);  // la domanda è subito in onda
    CHECK(m.timer_manche().totale_ms() == 1500 + kManche);
    CHECK(m.timer_manche().durata_ms() == kManche);
    CHECK(*m.prossima_scadenza() == 1000 + 1500 + kManche);
}

TEST_CASE("Centos: la pausa dei timer congela 100 s e 5 s ma lascia cambiare domanda (20/12)") {
    Partita p = in_gioco_centos();
    REQUIRE(p.applica(ev(TipoEvento::MostraDomanda, 0)));
    CHECK_FALSE(p.applica(ev(TipoEvento::RiprendiTimer, 5000)));  // non in pausa
    REQUIRE(p.applica(ev(TipoEvento::AvviaTimer, 10000)));     // 5 s fino a 15000
    REQUIRE(p.applica(ev(TipoEvento::PausaTimer, 12000)));
    CHECK(centos(p).timer_in_pausa());
    CHECK_FALSE(p.serata().in_pausa());
    CHECK_FALSE(p.serata().prossima_scadenza().has_value());
    CHECK(centos(p).timer_manche().residuo_ms() == 88000);
    CHECK(centos(p).timer_tentativo().residuo_ms() == 3000);
    CHECK_FALSE(p.applica(ev(TipoEvento::PausaTimer, 12500)));  // già in pausa
    CHECK_FALSE(p.applica(ev(TipoEvento::AvviaTimer, 13000)));

    // in pausa si cambia domanda: va in onda con i 5 s pieni e fermi
    REQUIRE(p.applica(ev(TipoEvento::ProssimaDomanda, 14000)));
    CHECK(centos(p).domanda_in_onda()->testo == "Quante zampe ha un ragno?");
    CHECK(centos(p).timer_tentativo().stato() == T::Spento);
    CHECK(centos(p).timer_manche().stato() == T::InPausa);

    // la pausa generale sopra la pausa dei timer: alla sua ripresa i timer restano fermi
    REQUIRE(p.applica(ev(TipoEvento::PausaGenerale, 20000)));
    REQUIRE(p.applica(ev(TipoEvento::RiprendiGenerale, 30000)));
    CHECK(centos(p).timer_manche().stato() == T::InPausa);
    CHECK_FALSE(p.serata().prossima_scadenza().has_value());

    REQUIRE(p.applica(ev(TipoEvento::RiprendiTimer, 40000)));
    CHECK_FALSE(centos(p).timer_in_pausa());
    CHECK(centos(p).timer_manche().scadenza_ms() == 40000 + 88000);
}

TEST_CASE("Centos: annulla di un avvio dei 5 s; la manche torna in pausa al tempo del clic annullato") {
    Partita p = in_gioco_centos();
    REQUIRE(p.applica(ev(TipoEvento::MostraDomanda, 0)));
    REQUIRE(p.applica(ev(TipoEvento::AvviaTimer, 20000)));
    REQUIRE(p.applica(ev(TipoEvento::Annulla, 21000)));
    CHECK(centos(p).avvii() == 0);
    CHECK(centos(p).timer_tentativo().stato() == T::Spento);
    CHECK(p.serata().in_pausa());  // la manche correva: pausa automatica
    CHECK(centos(p).timer_manche().residuo_ms() == 80000);
}

TEST_CASE("Centos: viste; risposta e domanda successiva non arrivano al pubblico") {
    Partita p = in_gioco_centos();
    VistaPubblico pub = vista_pubblico(p);
    VistaPlancia pl = vista_plancia(p);
    REQUIRE(pub.centos.has_value());
    CHECK(pub.centos->stato == "Pronta");
    CHECK_FALSE(pub.centos->domanda.has_value());
    REQUIRE(pl.centos.has_value());
    REQUIRE(pl.centos->anteprima.has_value());
    CHECK(pl.centos->anteprima->risposta == "Lisbona");
    CHECK(pl.centos->anteprima->numero == 1);
    CHECK(pl.contenuti.centos_domande == 3);
    CHECK(pl.modalita[static_cast<std::size_t>(IdModalita::Centos)].disponibile);

    REQUIRE(p.applica(ev(TipoEvento::MostraDomanda, 1000)));
    REQUIRE(p.applica(ev(TipoEvento::AvviaTimer, 2000)));
    pub = vista_pubblico(p);
    pl = vista_plancia(p);
    REQUIRE(pub.centos->domanda.has_value());
    CHECK(*pub.centos->domanda == "Qual è la capitale del Portogallo?");
    CHECK(pub.centos->manche == 1);
    CHECK(pub.centos->timer_manche.stato == "corre");
    CHECK(pub.centos->timer_manche.scadenza_ms == 101000);
    CHECK(pub.centos->timer_tentativo.stato == "corre");
    CHECK(pub.centos->timer_tentativo.scadenza_ms == 7000);
    CHECK(pub.centos->tentativo_ms == kTentativo);
    CHECK(pub.centos->avvii == 1);
    CHECK(pub.centos->avvii_per_domanda == 2);
    REQUIRE(pl.centos->domanda.has_value());
    CHECK(pl.centos->domanda->risposta == "Lisbona");
    CHECK(pl.centos->domanda->numero == 1);
    REQUIRE(pl.centos->anteprima.has_value());
    CHECK(pl.centos->anteprima->testo == "Quante zampe ha un ragno?");
    CHECK(pl.centos->giocate == 1);
    CHECK(pl.centos->totale == 3);

    // Eventi ammessi: avvio dei 5 s e prossima domanda; né giudizio né turni.
    const auto ammesso = [&](TipoEvento t) {
        for (const EventoAmmesso& a : pl.ammessi) {
            if (a.tipo == t) return true;
        }
        return false;
    };
    CHECK(ammesso(TipoEvento::AvviaTimer));
    CHECK(ammesso(TipoEvento::ProssimaDomanda));
    CHECK_FALSE(ammesso(TipoEvento::ConfermaGiusta));
    CHECK_FALSE(ammesso(TipoEvento::PassaTurno));
    CHECK_FALSE(ammesso(TipoEvento::TimerScaduto));

    REQUIRE(p.applica(ev(TipoEvento::TimerScaduto, 101000)));
    pub = vista_pubblico(p);
    CHECK(pub.centos->stato == "TempoScaduto");
    CHECK_FALSE(pub.centos->domanda.has_value());
}
