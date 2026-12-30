#include <doctest/doctest.h>

#include "lascossa/ghigliottina.hpp"
#include "lascossa/partita.hpp"
#include "lascossa/viste.hpp"

using namespace lascossa;
using S = Ghigliottina::Stato;
using T = TimerGioco::Stato;

namespace {
constexpr std::int64_t kTimer = 120000;

// Round 0: parola finale Luna, 5 coppie; round 1: Treno, 2 coppie.
std::vector<RoundGhigliottina> round_di_prova() {
    return {
        {"Primo round",
         {{{"Miele", "Sale"}, 0}, {{"Vuota", "Piena"}, 1}, {{"Storta", "Dritta"}, 0}, {{"Park", "Square"}, 0},
          {{"Squalo", "Pesce"}, 1}},
         "Luna"},
        {"Secondo round", {{{"Merci", "Lettere"}, 0}, {{"Vela", "Binario"}, 1}}, "Treno"},
    };
}
Evento ev(TipoEvento t, std::int64_t ora = 0, int arg = -1) { return {t, arg, ora}; }
Ghigliottina nuova() { return Ghigliottina(round_di_prova(), kTimer); }

// Sceglie e conferma la parola i della coppia in gioco.
void scegli(Ghigliottina& m, int i) {
    REQUIRE(m.gestisci(ev(TipoEvento::Seleziona, 0, i), nullptr));
    REQUIRE(m.gestisci(ev(TipoEvento::Conferma), nullptr));
}

// Porta il round 0 fino alle parole complete: giuste, una sbagliata (la terza) e una rivelata (la quarta).
void gioca_coppie(Ghigliottina& m) {
    REQUIRE(m.gestisci(ev(TipoEvento::ScegliCategoria, 0, 0), nullptr));
    REQUIRE(m.gestisci(ev(TipoEvento::MostraDomanda), nullptr));
    scegli(m, 0);
    REQUIRE(m.gestisci(ev(TipoEvento::ProssimaDomanda), nullptr));
    scegli(m, 1);
    REQUIRE(m.gestisci(ev(TipoEvento::ProssimaDomanda), nullptr));
    scegli(m, 1);  // sbagliata: Dritta
    REQUIRE(m.gestisci(ev(TipoEvento::ProssimaDomanda), nullptr));
    REQUIRE(m.gestisci(ev(TipoEvento::Rivela), nullptr));
    REQUIRE(m.gestisci(ev(TipoEvento::ProssimaDomanda), nullptr));
    scegli(m, 1);
    REQUIRE(m.gestisci(ev(TipoEvento::ProssimaDomanda), nullptr));
}

Partita in_gioco_ghigliottina() {
    Configurazione cfg;
    cfg.ghigliottina = {static_cast<int>(kTimer), 1500};
    Contenuti c;
    c.estas = {{"Fiumi italiani", {{"Po", true}}}};
    c.ghigliottina = round_di_prova();
    Partita p(cfg, c);
    REQUIRE(p.applica(ev(TipoEvento::AvviaSerata)));
    REQUIRE(p.applica(ev(TipoEvento::ScegliModalita, 0, static_cast<int>(IdModalita::Ghigliottina))));
    return p;
}
const Ghigliottina& ghigliottina(const Partita& p) {
    return dynamic_cast<const Ghigliottina&>(*p.serata().modalita());
}

bool ammesso(const VistaPlancia& v, TipoEvento t) {
    for (const EventoAmmesso& a : v.ammessi) {
        if (a.tipo == t) return true;
    }
    return false;
}
}  // namespace

TEST_CASE("Ghigliottina: attesa, cinque coppie una alla volta, timer e parola finale") {
    Ghigliottina m = nuova();
    Traccia t;
    CHECK(m.stato() == S::SceltaRound);
    CHECK(m.round_aperto() == nullptr);
    CHECK_FALSE(m.gestisci(ev(TipoEvento::MostraDomanda), nullptr));
    CHECK_FALSE(m.gestisci(ev(TipoEvento::ScegliCategoria, 0, 2), nullptr));  // inesistente

    REQUIRE(m.gestisci(ev(TipoEvento::ScegliCategoria, 0, 0), &t));
    CHECK(m.stato() == S::AttesaRound);
    CHECK(m.round_aperto()->parola_finale == "Luna");
    CHECK_FALSE(m.giocato(0));  // non è ancora andato in onda
    CHECK(m.coppia() == nullptr);
    CHECK_FALSE(m.gestisci(ev(TipoEvento::ScegliCategoria, 0, 0), nullptr));  // già scelto
    CHECK_FALSE(m.gestisci(ev(TipoEvento::Seleziona, 0, 0), nullptr));

    REQUIRE(m.gestisci(ev(TipoEvento::MostraDomanda), &t));
    CHECK(m.stato() == S::CoppiaInGioco);
    CHECK(m.giocato(0));
    REQUIRE(m.coppia() != nullptr);
    CHECK(m.coppie_giocate().size() == 1);
    CHECK(m.parole_trovate() == 0);
    CHECK_FALSE(m.gestisci(ev(TipoEvento::ProssimaDomanda), nullptr));  // coppia non conclusa
    CHECK_FALSE(m.gestisci(ev(TipoEvento::ScegliCategoria, 0, 1), nullptr));  // il round è in onda
    CHECK_FALSE(m.gestisci(ev(TipoEvento::AvviaTimer), nullptr));
    CHECK_FALSE(m.gestisci(ev(TipoEvento::Seleziona, 0, 2), nullptr));  // solo 0 e 1

    scegli(m, 0);  // Miele: giusta
    CHECK(m.coppia()->stato() == CicloDomanda::Stato::Giusta);
    CHECK(m.parole_trovate() == 1);
    CHECK_FALSE(m.gestisci(ev(TipoEvento::Seleziona, 0, 1), nullptr));  // una sola scelta per coppia

    REQUIRE(m.gestisci(ev(TipoEvento::ProssimaDomanda), &t));
    CHECK(m.stato() == S::CoppiaInGioco);
    CHECK(t.back().da == "CoppiaInGioco");
    CHECK(t.back().a == "CoppiaInGioco");
    CHECK(m.coppie_giocate().size() == 2);
    CHECK(m.parole_trovate() == 1);
    scegli(m, 0);  // Vuota: sbagliata, la coppia si chiude lo stesso
    CHECK(m.coppia()->stato() == CicloDomanda::Stato::Sbagliata);
    CHECK(m.parole_trovate() == 2);

    for (int i = 0; i < 3; ++i) {
        REQUIRE(m.gestisci(ev(TipoEvento::ProssimaDomanda), nullptr));
        REQUIRE(m.gestisci(ev(TipoEvento::Rivela), nullptr));  // Rivela di una coppia
        CHECK(m.coppia()->stato() == CicloDomanda::Stato::Rivelata);
    }
    CHECK(m.parole_trovate() == 5);
    REQUIRE(m.gestisci(ev(TipoEvento::ProssimaDomanda), &t));
    CHECK(m.stato() == S::ParoleComplete);
    CHECK(m.coppia() == nullptr);
    CHECK(m.parole_trovate() == 5);
    CHECK(m.timer().stato() == T::Spento);
    CHECK_FALSE(m.gestisci(ev(TipoEvento::Rivela), nullptr));  // prima il timer
    CHECK_FALSE(m.gestisci(ev(TipoEvento::ProssimaDomanda), nullptr));

    REQUIRE(m.gestisci(ev(TipoEvento::AvviaTimer, 10000), &t));
    CHECK(m.stato() == S::Riflessione);
    CHECK(*m.prossima_scadenza() == 130000);
    CHECK_FALSE(m.gestisci(ev(TipoEvento::AvviaTimer, 20000), nullptr));  // una volta sola
    CHECK_FALSE(m.gestisci(ev(TipoEvento::TimerScaduto, 129999), nullptr));
    REQUIRE(m.gestisci(ev(TipoEvento::TimerScaduto, 130000), &t));
    CHECK(m.stato() == S::TempoScaduto);
    CHECK_FALSE(m.prossima_scadenza().has_value());
    CHECK_FALSE(m.gestisci(ev(TipoEvento::AvviaTimer, 131000), nullptr));
    CHECK_FALSE(m.parola_finale_rivelata());

    REQUIRE(m.gestisci(ev(TipoEvento::Rivela, 140000), &t));  // Rivela della parola finale
    CHECK(m.stato() == S::Rivelata);
    CHECK(m.parola_finale_rivelata());
    CHECK(t.back().macchina == "Ghigliottina");
    CHECK(t.back().da == "TempoScaduto");
    CHECK(t.back().a == "Rivelata");
    CHECK_FALSE(m.gestisci(ev(TipoEvento::ScegliCategoria, 0, 0), nullptr));  // già giocato

    REQUIRE(m.gestisci(ev(TipoEvento::ProssimaDomanda), nullptr));  // primo non giocato
    CHECK(m.stato() == S::AttesaRound);
    CHECK(m.round_corrente() == 1);
    CHECK(m.coppie_giocate().empty());
    CHECK(m.timer().stato() == T::Spento);
}

TEST_CASE("Ghigliottina: Rivela durante il timer lo ferma; finiti i round la modalità finisce") {
    Ghigliottina m = nuova();
    REQUIRE(m.gestisci(ev(TipoEvento::ScegliCategoria, 0, 1), nullptr));
    REQUIRE(m.gestisci(ev(TipoEvento::MostraDomanda), nullptr));
    scegli(m, 0);
    REQUIRE(m.gestisci(ev(TipoEvento::ProssimaDomanda), nullptr));
    scegli(m, 1);
    REQUIRE(m.gestisci(ev(TipoEvento::ProssimaDomanda), nullptr));
    CHECK(m.stato() == S::ParoleComplete);
    REQUIRE(m.gestisci(ev(TipoEvento::AvviaTimer, 0), nullptr));
    REQUIRE(m.gestisci(ev(TipoEvento::Rivela, 45000), nullptr));
    CHECK(m.stato() == S::Rivelata);
    CHECK(m.timer().stato() == T::Fermo);
    CHECK(m.timer().residuo_ms() == 75000);
    CHECK_FALSE(m.prossima_scadenza().has_value());

    gioca_coppie(m);  // dalla Rivelata si sceglie il round 0
    REQUIRE(m.gestisci(ev(TipoEvento::AvviaTimer, 0), nullptr));
    REQUIRE(m.gestisci(ev(TipoEvento::Rivela, 1000), nullptr));
    REQUIRE(m.gestisci(ev(TipoEvento::ProssimaDomanda), nullptr));
    CHECK(m.stato() == S::Finita);
    CHECK(m.round_aperto() == nullptr);
    CHECK_FALSE(m.gestisci(ev(TipoEvento::ProssimaDomanda), nullptr));

    Ghigliottina vuota({}, kTimer);
    CHECK_FALSE(vuota.gestisci(ev(TipoEvento::ProssimaDomanda), nullptr));  // nessun round da giocare
}

TEST_CASE("Ghigliottina: niente turni né giudizio del conduttore; cambio round solo in attesa") {
    Ghigliottina m = nuova();
    CHECK_FALSE(m.gestisci(ev(TipoEvento::PassaTurno), nullptr));
    REQUIRE(m.gestisci(ev(TipoEvento::ScegliCategoria, 0, 0), nullptr));
    REQUIRE(m.gestisci(ev(TipoEvento::ScegliCategoria, 0, 1), nullptr));  // ripensamento prima della messa in onda
    CHECK(m.round_corrente() == 1);
    CHECK_FALSE(m.giocato(0));
    REQUIRE(m.gestisci(ev(TipoEvento::MostraDomanda), nullptr));
    CHECK_FALSE(m.gestisci(ev(TipoEvento::ConfermaGiusta), nullptr));
    CHECK_FALSE(m.gestisci(ev(TipoEvento::ConfermaSbagliata), nullptr));
    CHECK_FALSE(m.gestisci(ev(TipoEvento::PassaTurno), nullptr));
    REQUIRE(m.gestisci(ev(TipoEvento::Rivela), nullptr));
    REQUIRE(m.gestisci(ev(TipoEvento::ProssimaDomanda), nullptr));
    REQUIRE(m.gestisci(ev(TipoEvento::Rivela), nullptr));
    REQUIRE(m.gestisci(ev(TipoEvento::ProssimaDomanda), nullptr));
    REQUIRE(m.gestisci(ev(TipoEvento::AvviaTimer), nullptr));
    CHECK_FALSE(m.gestisci(ev(TipoEvento::ConfermaGiusta), nullptr));
    CHECK_FALSE(m.gestisci(ev(TipoEvento::ConfermaSbagliata), nullptr));
}

TEST_CASE("Ghigliottina: pausa generale e annulla con il timer che corre") {
    Partita p = in_gioco_ghigliottina();
    REQUIRE(p.applica(ev(TipoEvento::ScegliCategoria, 0, 1)));
    REQUIRE(p.applica(ev(TipoEvento::MostraDomanda)));
    REQUIRE(p.applica(ev(TipoEvento::Rivela)));
    REQUIRE(p.applica(ev(TipoEvento::ProssimaDomanda)));
    REQUIRE(p.applica(ev(TipoEvento::Rivela)));
    REQUIRE(p.applica(ev(TipoEvento::ProssimaDomanda)));
    REQUIRE(p.applica(ev(TipoEvento::AvviaTimer, 10000)));
    CHECK(*p.serata().prossima_scadenza() == 130000);

    REQUIRE(p.applica(ev(TipoEvento::PausaGenerale, 30000)));
    CHECK_FALSE(p.serata().prossima_scadenza().has_value());
    CHECK(ghigliottina(p).timer().residuo_ms() == 100000);
    CHECK_FALSE(p.applica(ev(TipoEvento::Rivela, 31000)));  // in pausa niente eventi di gioco
    REQUIRE(p.applica(ev(TipoEvento::RiprendiGenerale, 40000)));
    CHECK(*p.serata().prossima_scadenza() == 140000);

    REQUIRE(p.applica(ev(TipoEvento::Rivela, 50000)));
    CHECK(ghigliottina(p).stato() == S::Rivelata);
    REQUIRE(p.applica(ev(TipoEvento::Annulla, 51000)));
    CHECK(ghigliottina(p).stato() == S::Riflessione);
    CHECK(p.serata().in_pausa());  // il timer correva: pausa automatica
    CHECK(ghigliottina(p).timer().residuo_ms() == 90000);  // fermo all'ora del clic annullato
}

TEST_CASE("Ghigliottina: montepremi solo grafico, dimezzato a ogni parola sbagliata; Annulla lo lascia dov'è") {
    Partita p = in_gioco_ghigliottina();
    VistaPlancia pl = vista_plancia(p);
    bool montepremi_ammesso = false;
    for (const EventoAmmesso& a : pl.ammessi) montepremi_ammesso |= a.tipo == TipoEvento::ImpostaMontepremi && a.arg == 0;
    CHECK(montepremi_ammesso);
    CHECK_FALSE(p.applica(ev(TipoEvento::ImpostaMontepremi, 0, -5)));
    REQUIRE(p.applica(ev(TipoEvento::ImpostaMontepremi, 0, 25001)));
    CHECK(evento_di_presentazione(ev(TipoEvento::ImpostaMontepremi, 0, 25001)));
    CHECK_FALSE(vista_pubblico(p).ghigliottina->montepremi.has_value());  // nessun round aperto

    REQUIRE(p.applica(ev(TipoEvento::ScegliCategoria, 0, 0)));
    VistaPubblico pub = vista_pubblico(p);
    REQUIRE(pub.ghigliottina->montepremi.has_value());
    CHECK(*pub.ghigliottina->montepremi == 25001);
    CHECK(pub.ghigliottina->montepremi_prima == 25001);

    REQUIRE(p.applica(ev(TipoEvento::MostraDomanda, 7000)));
    CHECK(vista_pubblico(p).ghigliottina->apertura_coppia_ms == 7000);
    REQUIRE(p.applica(ev(TipoEvento::Seleziona, 7500, 1)));  // sbagliata: la giusta è Miele
    REQUIRE(p.applica(ev(TipoEvento::Conferma, 8000)));
    pub = vista_pubblico(p);
    pl = vista_plancia(p);
    CHECK(*pub.ghigliottina->montepremi == 12500);       // metà, per difetto all'euro
    CHECK(pub.ghigliottina->montepremi_prima == 25001);  // a schermo fino al taglio
    CHECK(pl.ghigliottina->montepremi == 25001);
    CHECK(pl.ghigliottina->montepremi_attuale == 12500);

    REQUIRE(p.applica(ev(TipoEvento::ProssimaDomanda, 9000)));
    pub = vista_pubblico(p);
    CHECK(pub.ghigliottina->apertura_coppia_ms == 9000);
    CHECK(pub.ghigliottina->montepremi_prima == 12500);
    REQUIRE(p.applica(ev(TipoEvento::Rivela, 9500)));  // rivelata: il montepremi non cambia
    CHECK(*vista_pubblico(p).ghigliottina->montepremi == 12500);

    // Come il riquadro: Annulla toglie l'ultimo comando di gioco e lascia il montepremi impostato dopo.
    REQUIRE(p.applica(ev(TipoEvento::ImpostaMontepremi, 10000, 40000)));
    REQUIRE(p.applica(ev(TipoEvento::Annulla, 11000)));
    pub = vista_pubblico(p);
    CHECK(pub.ghigliottina->stato_coppia == "Mostrata");
    CHECK(*pub.ghigliottina->montepremi == 20000);
    REQUIRE(p.applica(ev(TipoEvento::Annulla, 12000)));  // via anche la seconda coppia: in onda la sbagliata
    pub = vista_pubblico(p);
    CHECK(pub.ghigliottina->numero_coppia == 1);
    CHECK(*pub.ghigliottina->montepremi == 20000);
    CHECK(pub.ghigliottina->montepremi_prima == 40000);
}

TEST_CASE("Ghigliottina: viste; il pubblico non vede la parola giusta prima della conferma né la parola finale") {
    Partita p = in_gioco_ghigliottina();
    VistaPlancia pl = vista_plancia(p);
    REQUIRE(pl.ghigliottina.has_value());
    CHECK(pl.contenuti.ghigliottina_round == 2);
    CHECK(pl.modalita[static_cast<std::size_t>(IdModalita::Ghigliottina)].disponibile);
    CHECK(pl.ghigliottina->round.size() == 2);
    CHECK(pl.ghigliottina->round[0].nome == "Primo round");
    CHECK(pl.ghigliottina->round[0].totale == 5);
    CHECK(pl.ghigliottina->timer_ms == kTimer);
    CHECK(ammesso(pl, TipoEvento::ScegliCategoria));
    CHECK(ammesso(pl, TipoEvento::ProssimaDomanda));

    REQUIRE(p.applica(ev(TipoEvento::ScegliCategoria, 0, 0)));
    VistaPubblico pub = vista_pubblico(p);
    pl = vista_plancia(p);
    REQUIRE(pub.ghigliottina.has_value());
    CHECK(pub.ghigliottina->stato == "AttesaRound");
    CHECK(pub.ghigliottina->numero_coppie == 5);
    CHECK(pub.ghigliottina->coppia.empty());
    CHECK(pub.ghigliottina->parole.empty());
    CHECK_FALSE(pub.ghigliottina->parola_finale.has_value());
    CHECK(pub.ghigliottina->attesa_esito_ms == 1500);
    CHECK(pl.ghigliottina->parola_finale == "Luna");  // la plancia vede tutto già in attesa
    REQUIRE(pl.ghigliottina->coppie.size() == 5);
    CHECK(pl.ghigliottina->coppie[1].parole[1].corretta);
    CHECK(pl.ghigliottina->coppie[1].stato.empty());
    CHECK(ammesso(pl, TipoEvento::MostraDomanda));

    REQUIRE(p.applica(ev(TipoEvento::MostraDomanda)));
    REQUIRE(p.applica(ev(TipoEvento::Seleziona, 0, 1)));
    pub = vista_pubblico(p);
    pl = vista_plancia(p);
    CHECK(pub.ghigliottina->numero_coppia == 1);
    CHECK(pub.ghigliottina->stato_coppia == "Selezionata");
    REQUIRE(pub.ghigliottina->coppia.size() == 2);
    CHECK(pub.ghigliottina->coppia[0].etichetta == "Miele");
    CHECK(pub.ghigliottina->coppia[0].stato == StatoOpzione::Neutra);
    CHECK(pub.ghigliottina->coppia[1].stato == StatoOpzione::Selezionata);
    CHECK(pl.ghigliottina->coppia_corrente == 0);
    CHECK_FALSE(pl.ghigliottina->coppia_conclusa);
    CHECK(ammesso(pl, TipoEvento::Conferma));
    CHECK(ammesso(pl, TipoEvento::Rivela));
    CHECK_FALSE(ammesso(pl, TipoEvento::ProssimaDomanda));
    CHECK_FALSE(ammesso(pl, TipoEvento::ConfermaGiusta));
    CHECK_FALSE(ammesso(pl, TipoEvento::PassaTurno));

    // Sbagliata: rossa, e la giusta si rivela subito ("soluzione") ed entra nella colonna.
    REQUIRE(p.applica(ev(TipoEvento::Conferma)));
    pub = vista_pubblico(p);
    pl = vista_plancia(p);
    CHECK(pub.ghigliottina->coppia[1].stato == StatoOpzione::Sbagliata);
    CHECK(pub.ghigliottina->coppia[0].stato == StatoOpzione::Soluzione);
    REQUIRE(pub.ghigliottina->parole.size() == 1);
    CHECK(pub.ghigliottina->parole[0].etichetta == "Miele");
    CHECK(pub.ghigliottina->parole[0].stato == StatoOpzione::Soluzione);
    CHECK(pl.ghigliottina->coppia_conclusa);
    CHECK(pl.ghigliottina->coppie[0].stato == "Sbagliata");
    CHECK(pl.ghigliottina->parole_trovate == 1);
    CHECK(ammesso(pl, TipoEvento::ProssimaDomanda));
    CHECK_FALSE(ammesso(pl, TipoEvento::Rivela));

    // Giusta: verde, nella colonna come "giusta". La coppia nuova non mostra quale parola è giusta.
    REQUIRE(p.applica(ev(TipoEvento::ProssimaDomanda)));
    pub = vista_pubblico(p);
    for (const OpzionePubblico& o : pub.ghigliottina->coppia) CHECK(o.stato == StatoOpzione::Neutra);
    REQUIRE(p.applica(ev(TipoEvento::Seleziona, 0, 1)));
    REQUIRE(p.applica(ev(TipoEvento::Conferma)));
    pub = vista_pubblico(p);
    CHECK(pub.ghigliottina->coppia[1].stato == StatoOpzione::Giusta);
    CHECK(pub.ghigliottina->coppia[0].stato == StatoOpzione::Neutra);
    REQUIRE(pub.ghigliottina->parole.size() == 2);
    CHECK(pub.ghigliottina->parole[1].etichetta == "Piena");
    CHECK(pub.ghigliottina->parole[1].stato == StatoOpzione::Giusta);

    for (int i = 0; i < 3; ++i) {
        REQUIRE(p.applica(ev(TipoEvento::ProssimaDomanda)));
        REQUIRE(p.applica(ev(TipoEvento::Rivela)));
    }
    REQUIRE(p.applica(ev(TipoEvento::ProssimaDomanda)));
    pub = vista_pubblico(p);
    pl = vista_plancia(p);
    CHECK(pub.ghigliottina->stato == "ParoleComplete");
    CHECK(pub.ghigliottina->coppia.empty());
    CHECK(pub.ghigliottina->parole.size() == 5);
    CHECK(pub.ghigliottina->timer.stato == "spento");
    CHECK(pub.ghigliottina->timer_ms == kTimer);
    CHECK_FALSE(pub.ghigliottina->parola_finale.has_value());
    CHECK(ammesso(pl, TipoEvento::AvviaTimer));
    CHECK_FALSE(ammesso(pl, TipoEvento::Rivela));

    REQUIRE(p.applica(ev(TipoEvento::AvviaTimer, 5000)));
    pub = vista_pubblico(p);
    pl = vista_plancia(p);
    CHECK(pub.ghigliottina->timer.stato == "corre");
    CHECK(pub.ghigliottina->timer.scadenza_ms == 125000);
    CHECK_FALSE(pub.ghigliottina->parola_finale.has_value());
    CHECK(ammesso(pl, TipoEvento::Rivela));
    CHECK_FALSE(ammesso(pl, TipoEvento::AvviaTimer));
    CHECK_FALSE(ammesso(pl, TipoEvento::TimerScaduto));  // lo genera solo il server

    REQUIRE(p.applica(ev(TipoEvento::Rivela, 60000)));
    pub = vista_pubblico(p);
    REQUIRE(pub.ghigliottina->parola_finale.has_value());
    CHECK(*pub.ghigliottina->parola_finale == "Luna");
    CHECK(pub.ghigliottina->timer.stato == "fermo");
    pl = vista_plancia(p);
    CHECK(pl.ghigliottina->round[0].giocati == 5);
}
