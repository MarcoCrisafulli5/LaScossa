#include <doctest/doctest.h>

#include <algorithm>

#include "lascossa/duello.hpp"
#include "lascossa/viste.hpp"

using namespace lascossa;
using S = Duello::Stato;

namespace {
constexpr std::int64_t kOrologio = 60000;
constexpr std::int64_t kLettera = 5000;
constexpr std::int64_t kCambio = 1500;

Configurazione config() {
    Configurazione cfg;
    cfg.duelli = {static_cast<int>(kOrologio), static_cast<int>(kLettera), static_cast<int>(kCambio)};
    return cfg;
}

Contenuti contenuti() {
    Contenuti c;
    c.duelli = {
        {"CANE", "Il migliore amico dell'uomo"},
        {"ACQUA", "Bolle a cento gradi al livello del mare"},
        {"PERCHÉ", "Congiunzione che introduce una causa"},
    };
    c.concorrenti = {{"Anna", "anna.jpg"}, {"Bruno", ""}, {"Carla", "carla.png"}};
    return c;
}

Evento ev(TipoEvento t, std::int64_t ora = 0, int arg = -1, std::string testo = {}) {
    return {t, arg, ora, std::move(testo)};
}

Duello nuovo() { return Duello(config(), contenuti()); }

// Anna a sinistra, Bruno a destra, "Via" con CANE alle 1000.
Duello in_gioco() {
    Duello d = nuovo();
    REQUIRE(d.gestisci(ev(TipoEvento::ScegliCategoria, 0, 0), nullptr));
    REQUIRE(d.gestisci(ev(TipoEvento::ScegliCategoria, 0, 1), nullptr));
    REQUIRE(d.gestisci(ev(TipoEvento::MostraDomanda, 1000, 42, "CANE"), nullptr));
    return d;
}

std::size_t visibili(const Duello& d) {
    std::size_t n = 0;
    for (std::size_t i = 0; i < d.caratteri().size(); ++i) n += d.visibile(i) ? 1 : 0;
    return n;
}
}  // namespace

TEST_CASE("Duelli: caratteri UTF-8 e lettere da indovinare") {
    const auto c = caratteri_utf8("PERCHÉ l'ape");
    REQUIRE(c.size() == 12);
    CHECK(c[5] == "É");
    CHECK(da_indovinare("É"));
    CHECK(da_indovinare("a"));
    CHECK(da_indovinare("7"));
    CHECK_FALSE(da_indovinare(" "));
    CHECK_FALSE(da_indovinare("'"));
    CHECK_FALSE(da_indovinare("’"));  // apostrofo tipografico
    CHECK_FALSE(da_indovinare("-"));
}

TEST_CASE("Duelli: scelta dei duellanti, prima la sinistra poi la destra") {
    Duello d = nuovo();
    Traccia t;
    CHECK(d.stato() == S::SceltaDuellanti);
    CHECK_FALSE(d.gestisci(ev(TipoEvento::ScegliCategoria, 0, 3), nullptr));  // inesistente
    CHECK_FALSE(d.gestisci(ev(TipoEvento::MostraDomanda, 0, 1, "CANE"), nullptr));
    REQUIRE(d.gestisci(ev(TipoEvento::ScegliCategoria, 0, 2), &t));
    CHECK(d.duellante(0) == 2);
    CHECK(d.duellante(1) == -1);
    CHECK_FALSE(d.gestisci(ev(TipoEvento::ScegliCategoria, 0, 2), nullptr));  // già a sinistra
    REQUIRE(d.gestisci(ev(TipoEvento::ScegliCategoria, 0, 0), &t));
    CHECK(d.duellante(1) == 0);
    CHECK(d.stato() == S::Pronti);
    CHECK(t.back().a == "Pronti");
    CHECK_FALSE(d.gestisci(ev(TipoEvento::PassaTurno), nullptr));
    CHECK_FALSE(d.gestisci(ev(TipoEvento::AvviaSerata), nullptr));
    CHECK_FALSE(d.prossima_scadenza().has_value());  // nessun orologio corre prima del "Via"
}

TEST_CASE("Duelli: il Via vuole una parola del CSV mai andata in onda") {
    Duello d = nuovo();
    REQUIRE(d.gestisci(ev(TipoEvento::ScegliCategoria, 0, 0), nullptr));
    REQUIRE(d.gestisci(ev(TipoEvento::ScegliCategoria, 0, 1), nullptr));
    CHECK_FALSE(d.gestisci(ev(TipoEvento::MostraDomanda, 1000), nullptr));                // senza parola
    CHECK_FALSE(d.gestisci(ev(TipoEvento::MostraDomanda, 1000, 1, "GATTO"), nullptr));    // non nel CSV
    REQUIRE(d.gestisci(ev(TipoEvento::MostraDomanda, 1000, 1, "CANE"), nullptr));
    CHECK(d.stato() == S::ParolaInGioco);
    CHECK(d.palla() == 0);
    CHECK(d.orologio(0).corre());
    CHECK_FALSE(d.orologio(1).corre());
    CHECK(d.lettere() == 4);
    CHECK(d.scoperte() == 0);
    CHECK(visibili(d) == 0);
    CHECK(*d.prossima_scadenza() == 1000 + kLettera);
    CHECK(d.giocate() == std::vector<std::string>{"CANE"});
}

TEST_CASE("Duelli: una lettera ogni 5 s, mai l'ultima da sola") {
    Duello d = in_gioco();
    CHECK_FALSE(d.gestisci(ev(TipoEvento::TimerScaduto, 1000 + kLettera - 1), nullptr));
    const int prima = d.prossima_lettera();
    REQUIRE(d.gestisci(ev(TipoEvento::TimerScaduto, 1000 + kLettera), nullptr));
    CHECK(d.scoperte() == 1);
    CHECK(d.visibile(static_cast<std::size_t>(prima)));
    REQUIRE(d.gestisci(ev(TipoEvento::TimerScaduto, 1000 + 2 * kLettera), nullptr));
    REQUIRE(d.gestisci(ev(TipoEvento::TimerScaduto, 1000 + 3 * kLettera), nullptr));
    CHECK(d.scoperte() == 3);  // CANE: 3 lettere su 4, l'ultima solo con Rivela
    CHECK_FALSE(d.timer_lettera().corre());
    CHECK(*d.prossima_scadenza() == 1000 + kOrologio);  // resta solo l'orologio
    CHECK_FALSE(d.gestisci(ev(TipoEvento::TimerScaduto, 1000 + 4 * kLettera), nullptr));
}

TEST_CASE("Duelli: risposta sbagliata, la palla passa sulla stessa parola") {
    Duello d = in_gioco();
    REQUIRE(d.gestisci(ev(TipoEvento::TimerScaduto, 1000 + kLettera), nullptr));
    Traccia t;
    REQUIRE(d.gestisci(ev(TipoEvento::ConfermaSbagliata, 9000), &t));
    CHECK(d.stato() == S::ParolaInGioco);
    CHECK(d.palla() == 1);
    CHECK(d.parola()->parola == "CANE");
    CHECK(d.scoperte() == 1);
    CHECK_FALSE(d.orologio(0).corre());
    CHECK(d.orologio(0).residuo_ms() == kOrologio - 8000);
    CHECK(d.orologio(1).corre());
    CHECK(d.orologio(1).partenza_ms() == 9000);
    CHECK(d.timer_lettera().corre());  // il conto delle lettere continua
    CHECK(*d.prossima_scadenza() == 1000 + 2 * kLettera);
    REQUIRE(d.ultimo_esito());
    CHECK(d.ultimo_esito()->tipo == EsitoParola::Sbagliata);
    CHECK(d.ultimo_esito()->lato == 0);
    CHECK(d.ultimo_esito()->parola.empty());
}

TEST_CASE("Duelli: risposta giusta, parola nuova all'altro dopo il cambio parola") {
    Duello d = in_gioco();
    REQUIRE(d.gestisci(ev(TipoEvento::TimerScaduto, 1000 + kLettera), nullptr));
    CHECK_FALSE(d.gestisci(ev(TipoEvento::ConfermaGiusta, 7000, 5, "CANE"), nullptr));  // già in onda
    REQUIRE(d.gestisci(ev(TipoEvento::ConfermaGiusta, 7000, 5, "ACQUA"), nullptr));
    CHECK(d.stato() == S::ParolaInGioco);
    CHECK(d.palla() == 1);
    CHECK(d.parola()->parola == "ACQUA");
    CHECK(d.scoperte() == 0);
    CHECK(d.orologio(0).residuo_ms() == kOrologio - 6000);
    CHECK(d.orologio(1).corre());
    CHECK(d.orologio(1).partenza_ms() == 7000 + kCambio);  // fermo finché la parola indovinata è a schermo
    CHECK(d.orologio(1).residuo_ms() == kOrologio);
    CHECK(*d.prossima_scadenza() == 7000 + kCambio + kLettera);
    REQUIRE(d.ultimo_esito());
    CHECK(d.ultimo_esito()->tipo == EsitoParola::Giusta);
    CHECK(d.ultimo_esito()->lato == 0);
    CHECK(d.ultimo_esito()->parola == "CANE");
}

TEST_CASE("Duelli: rivela la parola; senza parole nuove il duello si chiude") {
    Duello d = in_gioco();
    REQUIRE(d.gestisci(ev(TipoEvento::Rivela, 3000, 1, "ACQUA"), nullptr));
    CHECK(d.ultimo_esito()->tipo == EsitoParola::Rivelata);
    CHECK(d.palla() == 1);
    REQUIRE(d.gestisci(ev(TipoEvento::ConfermaGiusta, 10000, 2, "PERCHÉ"), nullptr));
    CHECK(d.palla() == 0);
    CHECK(d.lettere() == 6);
    REQUIRE(d.gestisci(ev(TipoEvento::ConfermaGiusta, 20000, -1, ""), nullptr));  // il server non ha più parole
    CHECK(d.stato() == S::ParoleFinite);
    CHECK_FALSE(d.prossima_scadenza().has_value());
    CHECK(d.ultimo_esito()->parola == "PERCHÉ");
    CHECK(d.vincitore() == -1);
}

TEST_CASE("Duelli: chi arriva a zero perde") {
    Duello d = in_gioco();
    for (int i = 1; i <= 3; ++i) REQUIRE(d.gestisci(ev(TipoEvento::TimerScaduto, 1000 + i * kLettera), nullptr));
    REQUIRE(d.gestisci(ev(TipoEvento::ConfermaSbagliata, 31000), nullptr));  // Anna: 30 s usati
    REQUIRE(d.gestisci(ev(TipoEvento::ConfermaSbagliata, 61000), nullptr));  // Bruno: 30 s usati
    CHECK(*d.prossima_scadenza() == 91000);  // ad Anna restano 30 s
    Traccia t;
    REQUIRE(d.gestisci(ev(TipoEvento::TimerScaduto, 91000), &t));
    CHECK(d.stato() == S::Finito);
    CHECK(d.vincitore() == 1);
    CHECK(d.orologio(0).residuo_ms() == 0);
    CHECK(visibili(d) == d.caratteri().size());  // a duello finito la parola si vede
    CHECK_FALSE(d.gestisci(ev(TipoEvento::ConfermaGiusta, 92000, 1, "ACQUA"), nullptr));

    REQUIRE(d.gestisci(ev(TipoEvento::FineModalita, 95000), nullptr));
    CHECK(d.stato() == S::SceltaDuellanti);
    CHECK(d.duellante(0) == -1);
    CHECK(d.giocate() == std::vector<std::string>{"CANE"});  // resta bruciata per i duelli successivi
    REQUIRE(d.gestisci(ev(TipoEvento::ScegliCategoria, 0, 1), nullptr));
    REQUIRE(d.gestisci(ev(TipoEvento::ScegliCategoria, 0, 2), nullptr));
    CHECK_FALSE(d.gestisci(ev(TipoEvento::MostraDomanda, 96000, 1, "CANE"), nullptr));
    CHECK(d.orologio(0).residuo_ms() == kOrologio);  // orologi di nuovo pieni
}

TEST_CASE("Duelli: la pausa generale congela orologio e lettere") {
    Duello d = in_gioco();
    REQUIRE(d.gestisci(ev(TipoEvento::PausaGenerale, 4000), nullptr));
    CHECK(d.in_pausa());
    CHECK_FALSE(d.prossima_scadenza().has_value());
    CHECK_FALSE(d.gestisci(ev(TipoEvento::ConfermaGiusta, 5000, 1, "ACQUA"), nullptr));
    CHECK_FALSE(d.gestisci(ev(TipoEvento::PausaGenerale, 5000), nullptr));
    REQUIRE(d.gestisci(ev(TipoEvento::RiprendiGenerale, 20000), nullptr));
    CHECK(d.orologio(0).residuo_ms() == kOrologio - 3000);
    CHECK(d.orologio(0).partenza_ms() == 20000);
    CHECK(*d.prossima_scadenza() == 20000 + (kLettera - 3000));
    CHECK_FALSE(d.orologio(1).corre());  // l'orologio di chi non ha la palla resta fermo
}

TEST_CASE("Duelli: lo stesso seme dà lo stesso ordine delle lettere") {
    const auto ordine = [](int seme) {
        Duello d = nuovo();
        REQUIRE(d.gestisci(ev(TipoEvento::ScegliCategoria, 0, 0), nullptr));
        REQUIRE(d.gestisci(ev(TipoEvento::ScegliCategoria, 0, 1), nullptr));
        REQUIRE(d.gestisci(ev(TipoEvento::MostraDomanda, 0, seme, "PERCHÉ"), nullptr));
        std::vector<int> r;
        for (std::int64_t ora = kLettera; d.timer_lettera().corre(); ora += kLettera) {
            r.push_back(d.prossima_lettera());
            REQUIRE(d.gestisci(ev(TipoEvento::TimerScaduto, ora), nullptr));
        }
        return r;
    };
    const auto a = ordine(7);
    CHECK(a.size() == 5);  // 6 lettere, l'ultima no
    CHECK(ordine(7) == a);
    bool diverso = false;
    for (int seme = 0; seme < 10 && !diverso; ++seme) diverso = ordine(seme) != a;
    CHECK(diverso);
}

TEST_CASE("Duelli: Annulla toglie l'ultimo comando e le lettere venute dopo, e mette in pausa") {
    PartitaDuello p(config(), contenuti());
    REQUIRE(p.applica(ev(TipoEvento::ScegliCategoria, 0, 0)));
    REQUIRE(p.applica(ev(TipoEvento::ScegliCategoria, 0, 1)));
    REQUIRE(p.applica(ev(TipoEvento::MostraDomanda, 1000, 3, "CANE")));
    REQUIRE(p.applica(ev(TipoEvento::ConfermaSbagliata, 4000)));  // clic sbagliato
    REQUIRE(p.applica(ev(TipoEvento::TimerScaduto, 1000 + kLettera)));
    REQUIRE(p.applica(ev(TipoEvento::TimerScaduto, 1000 + 2 * kLettera)));
    CHECK(p.duello().scoperte() == 2);

    REQUIRE(p.applica(ev(TipoEvento::Annulla, 12000)));
    const Duello& d = p.duello();
    CHECK(d.palla() == 0);
    CHECK(d.scoperte() == 0);
    CHECK(d.in_pausa());
    CHECK(d.orologio(0).residuo_ms() == kOrologio - 3000);  // fermo al momento del clic annullato
    CHECK(p.registro().back().tipo == TipoEvento::PausaGenerale);
    CHECK(p.registro().back().arg == kPausaAutomatica);

    // un secondo Annulla salta la pausa automatica e toglie il "Via"
    REQUIRE(p.applica(ev(TipoEvento::Annulla, 13000)));
    CHECK(p.duello().stato() == S::Pronti);
    CHECK_FALSE(p.duello().in_pausa());
    CHECK(p.duello().giocate().empty());
}

TEST_CASE("Duelli: vista pubblico senza la parola, vista plancia con la parola") {
    PartitaDuello p(config(), contenuti());
    REQUIRE(p.applica(ev(TipoEvento::ScegliCategoria, 0, 0)));
    DuelloPubblico pub = vista_pubblico(p);
    CHECK(pub.stato == "SceltaDuellanti");
    REQUIRE(pub.sinistra);
    CHECK(pub.sinistra->nome == "Anna");
    CHECK(pub.sinistra->foto == "anna.jpg");
    CHECK_FALSE(pub.destra);

    REQUIRE(p.applica(ev(TipoEvento::ScegliCategoria, 0, 1)));
    REQUIRE(p.applica(ev(TipoEvento::MostraDomanda, 1000, 3, "ACQUA")));
    REQUIRE(p.applica(ev(TipoEvento::TimerScaduto, 1000 + kLettera)));
    pub = vista_pubblico(p);
    CHECK(pub.definizione == "Bolle a cento gradi al livello del mare");
    REQUIRE(pub.caselle.size() == 5);
    std::string visto;
    for (const CasellaPubblico& c : pub.caselle) visto += c.testo;
    CHECK(visto.size() == 1);  // una lettera sola
    CHECK(pub.palla == 0);
    CHECK(pub.sinistra->orologio.corre);
    CHECK(pub.destra->orologio.residuo_ms == kOrologio);

    VistaPlanciaDuello pl = vista_plancia(p);
    CHECK(pl.parola == "ACQUA");
    CHECK(pl.lettere == 5);
    CHECK(pl.scoperte == 1);
    CHECK(std::count_if(pl.caselle.begin(), pl.caselle.end(), [](const CasellaPlancia& c) { return c.scoperta; }) == 1);
    CHECK(std::count_if(pl.caselle.begin(), pl.caselle.end(), [](const CasellaPlancia& c) { return c.prossima; }) == 1);
    const auto ammesso = [&](TipoEvento t) {
        return std::any_of(pl.ammessi.begin(), pl.ammessi.end(), [&](const EventoAmmesso& a) { return a.tipo == t; });
    };
    CHECK(ammesso(TipoEvento::ConfermaGiusta));
    CHECK(ammesso(TipoEvento::ConfermaSbagliata));
    CHECK(ammesso(TipoEvento::Rivela));
    CHECK(ammesso(TipoEvento::PausaGenerale));
    CHECK(ammesso(TipoEvento::Annulla));
    CHECK_FALSE(ammesso(TipoEvento::TimerScaduto));
    CHECK_FALSE(ammesso(TipoEvento::MostraDomanda));

    // a parola chiusa il pubblico riceve la parola, ormai conclusa, nell'ultimo esito
    REQUIRE(p.applica(ev(TipoEvento::ConfermaGiusta, 8000, 4, "CANE")));
    pub = vista_pubblico(p);
    REQUIRE(pub.ultimo_esito);
    CHECK(pub.ultimo_esito->tipo == "giusta");
    CHECK(pub.ultimo_esito->parola == "ACQUA");
    visto.clear();
    for (const CasellaPubblico& c : pub.caselle) visto += c.testo;
    CHECK(visto.empty());  // la parola nuova è tutta coperta
}

TEST_CASE("Duelli: nella scelta si offrono i concorrenti; senza parole il Via non è ammesso") {
    Configurazione cfg = config();
    Contenuti c = contenuti();
    c.duelli = {{"CANE", "Il migliore amico dell'uomo"}};
    PartitaDuello p(cfg, c);
    auto ammessi = eventi_ammessi(p);
    CHECK(std::count_if(ammessi.begin(), ammessi.end(),
                        [](const EventoAmmesso& a) { return a.tipo == TipoEvento::ScegliCategoria; }) == 3);
    REQUIRE(p.applica(ev(TipoEvento::ScegliCategoria, 0, 0)));
    REQUIRE(p.applica(ev(TipoEvento::ScegliCategoria, 0, 1)));
    ammessi = eventi_ammessi(p);
    CHECK(std::any_of(ammessi.begin(), ammessi.end(), [](const EventoAmmesso& a) { return a.tipo == TipoEvento::MostraDomanda; }));
    REQUIRE(p.applica(ev(TipoEvento::MostraDomanda, 0, 1, "CANE")));
    REQUIRE(p.applica(ev(TipoEvento::FineModalita, 1000)));
    REQUIRE(p.applica(ev(TipoEvento::ScegliCategoria, 0, 0)));
    REQUIRE(p.applica(ev(TipoEvento::ScegliCategoria, 0, 1)));
    ammessi = eventi_ammessi(p);
    CHECK_FALSE(std::any_of(ammessi.begin(), ammessi.end(), [](const EventoAmmesso& a) { return a.tipo == TipoEvento::MostraDomanda; }));
}
