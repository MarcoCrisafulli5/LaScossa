#include <doctest/doctest.h>

#include <algorithm>

#include "cartella_temporanea.hpp"
#include "csv.hpp"
#include "dati.hpp"

using namespace lascossa;
using namespace lascossa::server;

TEST_CASE("csv: punto e virgola, BOM, CRLF, righe vuote, spazi ai lati") {
    const auto t = leggi_csv("\xEF\xBB\xBF" "Categoria ; Oggetto;appartiene\r\nPiatti;Arancini;si\r\n\r\n;;\r\nPiatti; Sushi ;no", "x.csv");
    REQUIRE(t.intestazione.size() == 3);
    CHECK(t.intestazione[0] == "categoria");
    CHECK(t.intestazione[1] == "oggetto");
    REQUIRE(t.righe.size() == 2);
    CHECK(t.righe[0].numero == 2);
    CHECK(t.righe[1].numero == 5);
    CHECK(t.righe[1].campi[1] == "Sushi");
}

TEST_CASE("csv: campi tra virgolette con punto e virgola e virgolette doppie") {
    const auto t = leggi_csv("a;b\n\"x; y\";\"di \"\"lui\"\"\"\n", "x.csv");
    REQUIRE(t.righe.size() == 1);
    CHECK(t.righe[0].campi[0] == "x; y");
    CHECK(t.righe[0].campi[1] == "di \"lui\"");
}

TEST_CASE("csv: file non UTF-8 (Excel in Windows-1252) dà un errore chiaro") {
    CHECK_THROWS_WITH_AS(leggi_csv("a;b\nPerch\xE9;no\n", "mod1_estas.csv"),
                         doctest::Contains("non è in UTF-8"), ErroreDati);
}

TEST_CASE("estas: categorie nell'ordine del file, si/sì/no") {
    std::vector<std::string> avvisi;
    const auto t = leggi_csv("categoria;oggetto;appartiene\nPiatti;Arancini;si\nFiumi;Po;Sì\nPiatti;Sushi;NO\n", "e.csv");
    const auto c = leggi_estas(t, "e.csv", avvisi);
    REQUIRE(c.size() == 2);
    CHECK(c[0].nome == "Piatti");
    REQUIRE(c[0].oggetti.size() == 2);
    CHECK(c[0].oggetti[0].appartiene);
    CHECK_FALSE(c[0].oggetti[1].appartiene);
    CHECK(c[1].oggetti[0].appartiene);
    CHECK(avvisi.size() == 2);  // entrambe con meno di 11 oggetti
}

TEST_CASE("estas: errori con file e riga") {
    std::vector<std::string> avvisi;
    CHECK_THROWS_WITH_AS(leggi_estas(leggi_csv("categoria;oggetto;appartiene\nPiatti;Arancini;forse\n", "e.csv"), "e.csv", avvisi),
                         "e.csv riga 2: appartiene deve essere si o no, trovato \"forse\"", ErroreDati);
    CHECK_THROWS_WITH_AS(leggi_estas(leggi_csv("categoria;oggetto\nPiatti;Arancini\n", "e.csv"), "e.csv", avvisi),
                         doctest::Contains("manca la colonna \"appartiene\""), ErroreDati);
    CHECK_THROWS_AS(leggi_estas(leggi_csv("categoria;oggetto;appartiene\nPiatti;;si\n", "e.csv"), "e.csv", avvisi), ErroreDati);
}

TEST_CASE("config: valori, PIN e errori") {
    Configurazione cfg;
    Impostazioni imp;
    leggi_config(R"({"concorrenti":{"numero":6},"plancia":{"pin":"1234"},"esa":{"timerRispostaSec":30}})", cfg, imp);
    CHECK(cfg.numero_concorrenti == 6);
    CHECK(cfg.estas.attesa_esito_ms == 2000);  // default se manca in config.json
    REQUIRE(imp.pin.has_value());
    CHECK(*imp.pin == "1234");

    leggi_config(R"({"plancia":{"pin":null}})", cfg, imp);
    CHECK_FALSE(imp.pin.has_value());

    leggi_config(R"({"estas":{"attesaEsitoMs":0}})", cfg, imp);
    CHECK(cfg.estas.attesa_esito_ms == 0);  // 0 = esito subito, senza suspense

    CHECK_THROWS_AS(leggi_config(R"({"concorrenti":{"numero":0}})", cfg, imp), ErroreDati);
    CHECK_THROWS_WITH_AS(leggi_config(R"({"estas":{"attesaEsitoMs":-1}})", cfg, imp),
                         doctest::Contains("estas.attesaEsitoMs"), ErroreDati);
    CHECK_THROWS_AS(leggi_config(R"({"estas":{"attesaEsitoMs":"2s"}})", cfg, imp), ErroreDati);
    CHECK_THROWS_AS(leggi_config("{non json", cfg, imp), ErroreDati);
}

TEST_CASE("esa: frasi valide, avvisi ed errori con file e riga") {
    std::vector<std::string> avvisi;
    const auto frasi = leggi_esa(leggi_csv("soluzione;indizio1;indizio2;indizio3\n"
                                           "Il dado è tratto;Roma;Cesare;Rubicone\n"
                                           "Il dado è tratto;Alea;Iacta;Est\n",
                                           "e.csv"),
                                 "e.csv", avvisi);
    REQUIRE(frasi.size() == 2);
    CHECK(frasi[0].indizi[2] == "Rubicone");  // ordine delle colonne libero
    CHECK(frasi[0].soluzione == "Il dado è tratto");
    CHECK(frasi[0].definizione.empty());  // senza la colonna definizione (facoltativa, 30/12)
    REQUIRE(avvisi.size() == 1);
    CHECK(avvisi[0].find("ripetuta") != std::string::npos);

    const auto con_definizione = leggi_esa(leggi_csv("definizione;indizio1;indizio2;indizio3;soluzione\n"
                                                     "Frase di Cesare;Roma;Cesare;Rubicone;Il dado è tratto\n"
                                                     ";Galileo;Pisa;Terra;Eppur si muove\n",
                                                     "e.csv"),
                                           "e.csv", avvisi);
    REQUIRE(con_definizione.size() == 2);
    CHECK(con_definizione[0].definizione == "Frase di Cesare");
    CHECK(con_definizione[0].soluzione == "Il dado è tratto");
    CHECK(con_definizione[1].definizione.empty());  // anche il singolo valore può mancare

    CHECK_THROWS_WITH_AS(
        leggi_esa(leggi_csv("indizio1;indizio2;indizio3;soluzione\nRoma;;Rubicone;X\n", "e.csv"), "e.csv", avvisi),
        "e.csv riga 2: indizio2 vuoto", ErroreDati);
    CHECK_THROWS_WITH_AS(
        leggi_esa(leggi_csv("indizio1;indizio2;indizio3;soluzione\nA;B;C;\n", "e.csv"), "e.csv", avvisi),
        "e.csv riga 2: soluzione vuota", ErroreDati);
    CHECK_THROWS_WITH_AS(leggi_esa(leggi_csv("indizio1;indizio2;soluzione\nA;B;C\n", "e.csv"), "e.csv", avvisi),
                         doctest::Contains("indizio3"), ErroreDati);
}

TEST_CASE("config: tempi di ESA (indizi in millisecondi dal 29/12, risposta in secondi)") {
    Configurazione cfg;
    Impostazioni imp;
    CHECK(cfg.esa.lettura_indizio_ms == 1500);
    leggi_config(R"({"esa":{"letturaIndizioMs":2000,"timerRispostaSec":45}})", cfg, imp);
    CHECK(cfg.esa.lettura_indizio_ms == 2000);
    CHECK(cfg.esa.timer_risposta_ms == 45000);
    CHECK_THROWS_WITH_AS(leggi_config(R"({"esa":{"timerRispostaSec":0}})", cfg, imp),
                         doctest::Contains("esa.timerRispostaSec"), ErroreDati);
    CHECK_THROWS_WITH_AS(leggi_config(R"({"esa":{"letturaIndizioMs":20000}})", cfg, imp),
                         doctest::Contains("esa.letturaIndizioMs"), ErroreDati);
}

TEST_CASE("carica_dati: cartella completa e file mancanti") {
    test::CartellaTemporanea d;
    CHECK_THROWS_WITH_AS(carica_dati(d.percorso()), doctest::Contains("config.json"), ErroreDati);
    d.scrivi("config.json", R"({"concorrenti":{"numero":3}})");
    CHECK_THROWS_WITH_AS(carica_dati(d.percorso()), doctest::Contains("mod1_estas.csv"), ErroreDati);
    d.scrivi("contenuti/mod1_estas.csv", "categoria;oggetto;appartiene\nPiatti;Arancini;si\n");
    const DatiSerata dati = carica_dati(d.percorso());
    CHECK(dati.configurazione.numero_concorrenti == 3);
    CHECK(dati.contenuti.estas.size() == 1);
    CHECK(dati.contenuti.esa.empty());  // mod2_esa.csv facoltativo: solo un avviso
    CHECK(std::any_of(dati.avvisi.begin(), dati.avvisi.end(),
                      [](const std::string& a) { return a.find("mod2_esa.csv") != std::string::npos; }));
}

TEST_CASE("date: round dagli anni, ordine del file, avvisi ed errori con file e riga") {
    std::vector<std::string> avvisi;
    const auto round = leggi_date(leggi_csv("anno1;anno2;anno3;anno4;domanda;anno_corretto\n"
                                            "1914;1939;1945;1968;Inizio della Prima guerra mondiale;1914\n"
                                            "1492;1789;1861;1946;Proclamazione del Regno d'Italia;1861\n"
                                            "1914;1939;1945;1968;Fine della Seconda guerra mondiale;1945\n"
                                            "1914;1939;1945;1968;Fine della Seconda guerra mondiale;1945\n",
                                            "d.csv"),
                                  "d.csv", avvisi);
    REQUIRE(round.size() == 2);
    CHECK(round[0].anni[3] == "1968");
    REQUIRE(round[0].domande.size() == 3);  // righe non contigue dello stesso round
    CHECK(round[0].domande[1].testo == "Fine della Seconda guerra mondiale");
    CHECK(round[0].domande[1].corretta == 2);
    CHECK(round[1].domande[0].corretta == 2);
    REQUIRE(avvisi.size() == 1);
    CHECK(avvisi[0].find("ripetuta") != std::string::npos);

    const std::string intest = "anno1;anno2;anno3;anno4;domanda;anno_corretto\n";
    const auto errore = [&](const std::string& righe) {
        return leggi_date(leggi_csv(intest + righe, "d.csv"), "d.csv", avvisi);
    };
    CHECK_THROWS_WITH_AS(errore("1914;1939;;1968;X;1914\n"), doctest::Contains("d.csv riga 2: anno3"), ErroreDati);
    CHECK_THROWS_WITH_AS(errore("1914;'39;1945;1968;X;1914\n"), doctest::Contains("anno2"), ErroreDati);
    CHECK_THROWS_WITH_AS(errore("1914;1939;1914;1968;X;1914\n"), doctest::Contains("due volte"), ErroreDati);
    CHECK_THROWS_WITH_AS(errore("1914;1939;1945;1968;;1914\n"), "d.csv riga 2: domanda vuota", ErroreDati);
    CHECK_THROWS_WITH_AS(errore("1914;1939;1945;1968;X;1918\n"), doctest::Contains("anno_corretto"), ErroreDati);
    CHECK_THROWS_WITH_AS(errore("1914;1939;1945;1968;X;1914\n1939;1914;1945;1968;Y;1939\n"),
                         doctest::Contains("d.csv riga 3: gli anni sono quelli del round di riga 2"), ErroreDati);
    CHECK(errore("-44;476;800;1492;Morte di Giulio Cesare;-44\n")[0].domande[0].corretta == 0);  // avanti Cristo
}

TEST_CASE("config: tempi di Date in millisecondi") {
    Configurazione cfg;
    Impostazioni imp;
    CHECK(cfg.date.attesa_esito_ms == 2000);
    CHECK(cfg.date.comparsa_anno_ms == 1000);
    leggi_config(R"({"date":{"attesaEsitoMs":1500,"comparsaAnnoMs":0}})", cfg, imp);
    CHECK(cfg.date.attesa_esito_ms == 1500);
    CHECK(cfg.date.comparsa_anno_ms == 0);  // 0 = tutti gli anni insieme
    CHECK_THROWS_WITH_AS(leggi_config(R"({"date":{"comparsaAnnoMs":9000}})", cfg, imp),
                         doctest::Contains("date.comparsaAnnoMs"), ErroreDati);
}

TEST_CASE("lascossa: un round per riga, alternative nell'ordine delle colonne, errori con file e riga") {
    const std::string intest = "domanda;alt1;alt2;alt3;alt4;alt5;alt6;alt7;alt8;alt9;sbagliata\n";
    std::vector<std::string> avvisi;
    const auto round = leggi_lascossa(
        leggi_csv(intest +
                      "Capitali europee;Roma;Parigi;Madrid;Berlino;Lisbona;Vienna;Atene;Barcellona;Dublino;8\n"
                      "Pianeti;Mercurio;Venere;Terra;Plutone;Marte;Giove;Saturno;Urano;Nettuno;4\n"
                      "Pianeti;Mercurio;Venere;Terra;Plutone;Marte;Giove;Saturno;Urano;Nettuno;4\n",
                  "s.csv"),
        "s.csv", avvisi);
    REQUIRE(round.size() == 3);
    CHECK(round[0].domanda == "Capitali europee");
    CHECK(round[0].alternative[8] == "Dublino");
    CHECK(round[0].scossa == 7);
    CHECK(round[1].scossa == 3);
    REQUIRE(avvisi.size() == 1);
    CHECK(avvisi[0].find("ripetuta") != std::string::npos);

    const auto errore = [&](const std::string& riga) {
        return leggi_lascossa(leggi_csv(intest + riga, "s.csv"), "s.csv", avvisi);
    };
    CHECK_THROWS_WITH_AS(errore(";a;b;c;d;e;f;g;h;i;1\n"), "s.csv riga 2: domanda vuota", ErroreDati);
    CHECK_THROWS_WITH_AS(errore("X;a;b;c;d;;f;g;h;i;1\n"), "s.csv riga 2: alt5 vuota", ErroreDati);
    CHECK_THROWS_WITH_AS(errore("X;a;b;c;d;e;f;g;h;i;0\n"), doctest::Contains("sbagliata deve essere un numero tra 1 e 9"),
                         ErroreDati);
    CHECK_THROWS_WITH_AS(errore("X;a;b;c;d;e;f;g;h;i;10\n"), doctest::Contains("sbagliata"), ErroreDati);
    CHECK_THROWS_WITH_AS(errore("X;a;b;c;d;e;f;g;h;i;\n"), doctest::Contains("sbagliata"), ErroreDati);
    CHECK_THROWS_WITH_AS(errore("X;Roma;b;c;d;e;f;g;roma;i;1\n"), doctest::Contains("compare due volte (alt1 e alt8)"),
                         ErroreDati);
    CHECK_THROWS_WITH_AS(leggi_lascossa(leggi_csv("domanda;alt1;sbagliata\nX;a;1\n", "s.csv"), "s.csv", avvisi),
                         doctest::Contains("alt2"), ErroreDati);  // colonna mancante
    // una colonna in più (es. la vecchia "round") non dà fastidio
    CHECK(leggi_lascossa(leggi_csv("round;" + intest + "1;X;a;b;c;d;e;f;g;h;i;9\n", "s.csv"), "s.csv", avvisi)[0].scossa ==
          8);
}

TEST_CASE("config: tempi di La Scossa in millisecondi") {
    Configurazione cfg;
    Impostazioni imp;
    CHECK(cfg.lascossa.attesa_esito_ms == 2500);
    CHECK(cfg.lascossa.comparsa_alternativa_ms == 800);  // 20/12: più lente (prima 300)
    leggi_config(R"({"lascossa":{"attesaEsitoMs":3000,"comparsaAlternativaMs":0}})", cfg, imp);
    CHECK(cfg.lascossa.attesa_esito_ms == 3000);
    CHECK(cfg.lascossa.comparsa_alternativa_ms == 0);  // 0 = tutte insieme
    CHECK_THROWS_WITH_AS(leggi_config(R"({"lascossa":{"comparsaAlternativaMs":2500}})", cfg, imp),
                         doctest::Contains("lascossa.comparsaAlternativaMs"), ErroreDati);
    CHECK_THROWS_WITH_AS(leggi_config(R"({"lascossa":{"attesaEsitoMs":-1}})", cfg, imp),
                         doctest::Contains("lascossa.attesaEsitoMs"), ErroreDati);
}

TEST_CASE("triello: materie dalle righe, valore in punti o SCOSSA, errori con file e riga") {
    const std::string intest = "materia;domanda;a;b;c;d;corretta;valore\n";
    std::vector<std::string> avvisi;
    const auto materie = leggi_triello(
        leggi_csv(intest +
                      "Geografia;Qual è il fiume più lungo d'Italia?;Po;Adige;Tevere;Arno;a;100\n"
                      "Storia;In che anno è caduto il muro di Berlino?;1987;1988;1989;1991;C;scossa\n"
                      "Geografia;Qual è la capitale dell'Australia?;Sydney;Canberra;Melbourne;Perth;b;200\n"
                      "Geografia;Qual è la capitale dell'Australia?;Sydney;Canberra;Melbourne;Perth;b;200\n",
                  "t.csv"),
        "t.csv", avvisi);
    REQUIRE(materie.size() == 2);
    CHECK(materie[0].nome == "Geografia");
    REQUIRE(materie[0].domande.size() == 3);
    CHECK(materie[0].domande[1].testo == "Qual è la capitale dell'Australia?");
    CHECK(materie[0].domande[1].corretta == 1);
    CHECK(materie[0].domande[1].valore == ValoreTriello{false, 200});
    CHECK(materie[0].domande[0].alternative[3] == "Arno");
    CHECK(materie[1].nome == "Storia");
    CHECK(materie[1].domande[0].corretta == 2);  // "C" maiuscola
    CHECK(materie[1].domande[0].valore.scossa);
    REQUIRE(avvisi.size() == 1);
    CHECK(avvisi[0].find("ripetuta") != std::string::npos);

    const auto errore = [&](const std::string& riga) {
        return leggi_triello(leggi_csv(intest + riga, "t.csv"), "t.csv", avvisi);
    };
    CHECK_THROWS_WITH_AS(errore(";X;a;b;c;d;a;100\n"), "t.csv riga 2: materia vuota", ErroreDati);
    CHECK_THROWS_WITH_AS(errore("M;;a;b;c;d;a;100\n"), "t.csv riga 2: domanda vuota", ErroreDati);
    CHECK_THROWS_WITH_AS(errore("M;X;a;b;;d;a;100\n"), "t.csv riga 2: alternativa c vuota", ErroreDati);
    CHECK_THROWS_WITH_AS(errore("M;X;Po;b;c;po;a;100\n"), doctest::Contains("compare due volte (a e d)"), ErroreDati);
    CHECK_THROWS_WITH_AS(errore("M;X;a;b;c;d;e;100\n"), doctest::Contains("corretta deve essere una lettera tra a e d"),
                         ErroreDati);
    CHECK_THROWS_WITH_AS(errore("M;X;a;b;c;d;2;100\n"), doctest::Contains("corretta"), ErroreDati);
    CHECK_THROWS_WITH_AS(errore("M;X;a;b;c;d;a;\n"), doctest::Contains("valore deve essere"), ErroreDati);
    CHECK_THROWS_WITH_AS(errore("M;X;a;b;c;d;a;0\n"), doctest::Contains("valore"), ErroreDati);
    CHECK_THROWS_WITH_AS(errore("M;X;a;b;c;d;a;-5\n"), doctest::Contains("valore"), ErroreDati);
    CHECK_THROWS_WITH_AS(errore("M;X;a;b;c;d;a;100 punti\n"), doctest::Contains("valore"), ErroreDati);
    CHECK_THROWS_WITH_AS(leggi_triello(leggi_csv("materia;domanda;a;b;corretta;valore\nM;X;a;b;a;1\n", "t.csv"),
                                       "t.csv", avvisi),
                         doctest::Contains("\"c\""), ErroreDati);  // colonna mancante
}

TEST_CASE("config: tempi del Triello in millisecondi") {
    Configurazione cfg;
    Impostazioni imp;
    CHECK(cfg.triello.attesa_esito_ms == 2000);
    CHECK(cfg.triello.comparsa_alternativa_ms == 1000);
    leggi_config(R"({"triello":{"attesaEsitoMs":2500,"comparsaAlternativaMs":0}})", cfg, imp);
    CHECK(cfg.triello.attesa_esito_ms == 2500);
    CHECK(cfg.triello.comparsa_alternativa_ms == 0);  // 0 = tutte insieme
    CHECK_THROWS_WITH_AS(leggi_config(R"({"triello":{"comparsaAlternativaMs":3500}})", cfg, imp),
                         doctest::Contains("triello.comparsaAlternativaMs"), ErroreDati);
    CHECK_THROWS_WITH_AS(leggi_config(R"({"triello":{"attesaEsitoMs":-1}})", cfg, imp),
                         doctest::Contains("triello.attesaEsitoMs"), ErroreDati);
}

TEST_CASE("centos: domande nell'ordine del file, risposta facoltativa, avvisi ed errori con file e riga") {
    std::vector<std::string> avvisi;
    const auto domande = leggi_centos(leggi_csv("risposta;domanda\n"
                                                "Lisbona;Qual è la capitale del Portogallo?\n"
                                                ";Quante zampe ha un ragno?\n"
                                                "Lisbona;Qual è la capitale del Portogallo?\n",
                                                "c.csv"),
                                      "c.csv", avvisi);
    REQUIRE(domande.size() == 3);
    CHECK(domande[0].testo == "Qual è la capitale del Portogallo?");  // ordine delle colonne libero
    CHECK(domande[0].risposta == "Lisbona");
    CHECK(domande[1].risposta.empty());  // risposta lasciata vuota
    REQUIRE(avvisi.size() == 2);
    CHECK(avvisi[0].find("ripetuta") != std::string::npos);
    CHECK(avvisi[1].find("circa 20") != std::string::npos);  // poche domande per una manche

    // Senza la colonna risposta: solo le domande.
    avvisi.clear();
    const auto solo = leggi_centos(leggi_csv("domanda\nQuanto fa 2+2?\n", "c.csv"), "c.csv", avvisi);
    REQUIRE(solo.size() == 1);
    CHECK(solo[0].risposta.empty());

    CHECK_THROWS_WITH_AS(leggi_centos(leggi_csv("domanda;risposta\n;Otto\n", "c.csv"), "c.csv", avvisi),
                         "c.csv riga 2: domanda vuota", ErroreDati);
    CHECK_THROWS_WITH_AS(leggi_centos(leggi_csv("testo;risposta\nA;B\n", "c.csv"), "c.csv", avvisi),
                         doctest::Contains("domanda"), ErroreDati);
}

TEST_CASE("config: tempi di Centos") {
    Configurazione cfg;
    Impostazioni imp;
    CHECK(cfg.centos.manche_ms == 100000);
    CHECK(cfg.centos.tentativo_ms == 5000);
    CHECK(cfg.centos.avvii_per_domanda == 2);
    leggi_config(R"({"centos":{"durataSec":60,"tentativoSec":4,"avviiPerDomanda":3}})", cfg, imp);
    CHECK(cfg.centos.manche_ms == 60000);
    CHECK(cfg.centos.tentativo_ms == 4000);
    CHECK(cfg.centos.avvii_per_domanda == 3);
    CHECK_THROWS_WITH_AS(leggi_config(R"({"centos":{"durataSec":0}})", cfg, imp),
                         doctest::Contains("centos.durataSec"), ErroreDati);
    CHECK_THROWS_WITH_AS(leggi_config(R"({"centos":{"avviiPerDomanda":0}})", cfg, imp),
                         doctest::Contains("centos.avviiPerDomanda"), ErroreDati);
}

TEST_CASE("ghigliottina: round dalle righe, coppie nell'ordine del file, avvisi ed errori con file e riga") {
    std::vector<std::string> avvisi;
    const auto round = leggi_ghigliottina(leggi_csv("round;parola_a;parola_b;corretta;soluzione_finale\n"
                                                    "Uno;Miele;Sale;a;Luna\n"
                                                    "Due;Merci;Lettere;A;Treno\n"
                                                    "Uno;Vuota;Piena;b;Luna\n"
                                                    "Due;Vela;Binario;B;Treno\n",
                                                    "g.csv"),
                                          "g.csv", avvisi);
    REQUIRE(round.size() == 2);
    CHECK(round[0].nome == "Uno");
    CHECK(round[0].parola_finale == "Luna");
    REQUIRE(round[0].coppie.size() == 2);
    CHECK(round[0].coppie[0].parole[0] == "Miele");
    CHECK(round[0].coppie[0].corretta == 0);
    CHECK(round[0].coppie[1].parole[1] == "Piena");
    CHECK(round[0].coppie[1].corretta == 1);
    CHECK(round[1].coppie[1].corretta == 1);  // maiuscole ammesse
    REQUIRE(avvisi.size() == 2);              // 2 coppie invece di 5
    CHECK(avvisi[0].find("di solito 5") != std::string::npos);

    const std::string intestazione = "round;parola_a;parola_b;corretta;soluzione_finale\n";
    const auto errore = [&](const std::string& righe) {
        return leggi_ghigliottina(leggi_csv(intestazione + righe, "g.csv"), "g.csv", avvisi);
    };
    CHECK_THROWS_WITH_AS(errore(";Miele;Sale;a;Luna\n"), "g.csv riga 2: round vuoto", ErroreDati);
    CHECK_THROWS_WITH_AS(errore("Uno;;Sale;a;Luna\n"), "g.csv riga 2: parola_a vuota", ErroreDati);
    CHECK_THROWS_WITH_AS(errore("Uno;Miele;;a;Luna\n"), "g.csv riga 2: parola_b vuota", ErroreDati);
    CHECK_THROWS_WITH_AS(errore("Uno;Miele;miele;a;Luna\n"), doctest::Contains("stessa parola"), ErroreDati);
    CHECK_THROWS_WITH_AS(errore("Uno;Miele;Sale;c;Luna\n"), doctest::Contains("a oppure b"), ErroreDati);
    CHECK_THROWS_WITH_AS(errore("Uno;Miele;Sale;a;\n"), "g.csv riga 2: soluzione_finale vuota", ErroreDati);
    CHECK_THROWS_WITH_AS(errore("Uno;Miele;Sale;a;Luna\nUno;Vuota;Piena;b;Sole\n"),
                         doctest::Contains("g.csv riga 3: soluzione_finale \"Sole\" diversa"), ErroreDati);
    CHECK_THROWS_WITH_AS(leggi_ghigliottina(leggi_csv("round;parola_a;parola_b;corretta\nUno;A;B;a\n", "g.csv"),
                                            "g.csv", avvisi),
                         doctest::Contains("soluzione_finale"), ErroreDati);
}

TEST_CASE("config: tempi della Ghigliottina") {
    Configurazione cfg;
    Impostazioni imp;
    CHECK(cfg.ghigliottina.timer_ms == 120000);
    CHECK(cfg.ghigliottina.attesa_esito_ms == 2000);
    CHECK(cfg.ghigliottina.comparsa_parola_ms == 800);
    leggi_config(R"({"ghigliottina":{"timerSec":90,"attesaEsitoMs":1500,"comparsaParolaMs":0}})", cfg, imp);
    CHECK(cfg.ghigliottina.timer_ms == 90000);
    CHECK(cfg.ghigliottina.attesa_esito_ms == 1500);
    CHECK(cfg.ghigliottina.comparsa_parola_ms == 0);
    CHECK_THROWS_WITH_AS(leggi_config(R"({"ghigliottina":{"comparsaParolaMs":4000}})", cfg, imp),
                         doctest::Contains("ghigliottina.comparsaParolaMs"), ErroreDati);
    CHECK_THROWS_WITH_AS(leggi_config(R"({"ghigliottina":{"timerSec":0}})", cfg, imp),
                         doctest::Contains("ghigliottina.timerSec"), ErroreDati);
    CHECK_THROWS_WITH_AS(leggi_config(R"({"ghigliottina":{"attesaEsitoMs":-1}})", cfg, imp),
                         doctest::Contains("ghigliottina.attesaEsitoMs"), ErroreDati);
}

TEST_CASE("duelli: parole e definizioni, ripetute scartate, errori con file e riga") {
    std::vector<std::string> avvisi;
    const auto p = leggi_duelli(leggi_csv("parola;definizione\nCane;Il migliore amico dell'uomo\nacqua;Bolle a cento "
                                          "gradi\nCANE;Abbaia\n",
                                          "mod8_duelli.csv"),
                                "mod8_duelli.csv", avvisi);
    REQUIRE(p.size() == 2);
    CHECK(p[1].parola == "acqua");
    REQUIRE(avvisi.size() == 1);
    CHECK(avvisi[0].find("riga 4") != std::string::npos);
    CHECK_THROWS_WITH_AS(leggi_duelli(leggi_csv("parola;definizione\nCane;\n", "m.csv"), "m.csv", avvisi),
                         doctest::Contains("m.csv riga 2: definizione vuota"), ErroreDati);
    CHECK_THROWS_WITH_AS(leggi_duelli(leggi_csv("parola;definizione\n' - ';Niente\n", "m.csv"), "m.csv", avvisi),
                         doctest::Contains("non ha lettere"), ErroreDati);
    CHECK_THROWS_AS(leggi_duelli(leggi_csv("parola\nCane\n", "m.csv"), "m.csv", avvisi), ErroreDati);
}

TEST_CASE("concorrenti: nome obbligatorio, foto facoltativa; foto mancanti tolte con un avviso") {
    std::vector<std::string> avvisi;
    auto c = leggi_concorrenti(leggi_csv("nome\nAnna\nBruno\n", "concorrenti.csv"), "concorrenti.csv", avvisi);
    REQUIRE(c.size() == 2);
    CHECK(c[0].foto.empty());
    CHECK_THROWS_WITH_AS(leggi_concorrenti(leggi_csv("nome;foto\n;a.jpg\n", "c.csv"), "c.csv", avvisi),
                         doctest::Contains("c.csv riga 2: nome vuoto"), ErroreDati);

    test::CartellaTemporanea d;
    d.scrivi("config.json", "{}");
    d.scrivi("contenuti/mod1_estas.csv", "categoria;oggetto;appartiene\nFiumi;Po;si\n");
    d.scrivi("contenuti/concorrenti.csv", "nome;foto\nAnna;anna.jpg\nBruno;bruno.jpg\nCarla;../config.json\n");
    d.scrivi("foto/anna.jpg", "jpg");
    const DatiSerata dati = carica_dati(d.percorso());
    REQUIRE(dati.contenuti.concorrenti.size() == 3);
    CHECK(dati.contenuti.concorrenti[0].foto == "anna.jpg");
    CHECK(dati.contenuti.concorrenti[1].foto.empty());
    CHECK(dati.contenuti.concorrenti[2].foto.empty());  // niente percorsi fuori da foto/
    CHECK(std::count_if(dati.avvisi.begin(), dati.avvisi.end(),
                        [](const std::string& a) { return a.find("non trovata in foto/") != std::string::npos; }) == 2);
    CHECK(std::any_of(dati.avvisi.begin(), dati.avvisi.end(),
                      [](const std::string& a) { return a.find("mod8_duelli.csv: nessuna parola") != std::string::npos; }));
}

TEST_CASE("suoni: catalogo con colonne facoltative, ripetuti scartati, errori con file e riga") {
    std::vector<std::string> avvisi;
    const auto s = leggi_suoni(leggi_csv("nome;file;tipo;gruppo;volume;tasto\n"
                                         "Applauso;applauso.mp3;effetto;Sala;90;A\n"
                                         "Suspense;suspense.ogg;Sottofondo;;;s\n"
                                         "Giusto;giusto.wav;;Esiti;;a\n"
                                         "Applauso;altro.mp3;;;;\n",
                                         "suoni.csv"),
                               "suoni.csv", avvisi);
    REQUIRE(s.size() == 3);
    CHECK(s[0].nome == "Applauso");
    CHECK_FALSE(s[0].sottofondo);
    CHECK(s[0].gruppo == "Sala");
    CHECK(s[0].volume == 90);
    CHECK(s[0].tasto == "a");  // le scorciatoie in minuscolo
    CHECK(s[1].sottofondo);
    CHECK(s[1].gruppo == "Suoni");  // gruppo vuoto: quello di default
    CHECK(s[1].volume == 100);
    CHECK(s[2].tasto.empty());  // tasto già usato: niente scorciatoia, con un avviso
    REQUIRE(avvisi.size() == 2);
    CHECK(avvisi[0].find("suoni.csv riga 4: tasto \"a\" già usato") != std::string::npos);
    CHECK(avvisi[1].find("suoni.csv riga 5: suono \"Applauso\" ripetuto") != std::string::npos);

    // Solo le colonne obbligatorie.
    CHECK(leggi_suoni(leggi_csv("nome;file\nGong;gong.mp3\n", "s.csv"), "s.csv", avvisi).size() == 1);

    CHECK_THROWS_WITH_AS(leggi_suoni(leggi_csv("nome;file\nGong;\n", "s.csv"), "s.csv", avvisi),
                         doctest::Contains("s.csv riga 2: file vuoto"), ErroreDati);
    CHECK_THROWS_WITH_AS(leggi_suoni(leggi_csv("nome;file;tipo\nGong;g.mp3;musica\n", "s.csv"), "s.csv", avvisi),
                         doctest::Contains("s.csv riga 2: tipo \"musica\" non valido"), ErroreDati);
    CHECK_THROWS_WITH_AS(leggi_suoni(leggi_csv("nome;file;volume\nGong;g.mp3;101\n", "s.csv"), "s.csv", avvisi),
                         doctest::Contains("s.csv riga 2: volume \"101\" non valido"), ErroreDati);
    CHECK_THROWS_WITH_AS(leggi_suoni(leggi_csv("nome;file;tasto\nGong;g.mp3;F1\n", "s.csv"), "s.csv", avvisi),
                         doctest::Contains("s.csv riga 2: tasto \"f1\" non valido"), ErroreDati);
}

TEST_CASE("suoni: i file mancanti restano fuori con un avviso; config del volume e della sfumatura") {
    test::CartellaTemporanea d;
    d.scrivi("config.json", R"({"suoni":{"volume":60,"sfumaturaMs":800}})");
    d.scrivi("contenuti/mod1_estas.csv", "categoria;oggetto;appartiene\nFiumi;Po;si\n");
    d.scrivi("contenuti/suoni.csv", "nome;file\nGong;gong.mp3\nManca;manca.mp3\nFuori;../config.json\n");
    d.scrivi("suoni/gong.mp3", "mp3");
    const DatiSerata dati = carica_dati(d.percorso());
    REQUIRE(dati.suoni.size() == 1);
    CHECK(dati.suoni[0].nome == "Gong");
    CHECK(std::count_if(dati.avvisi.begin(), dati.avvisi.end(),
                        [](const std::string& a) { return a.find("non trovato in suoni/") != std::string::npos; }) == 2);
    CHECK(dati.impostazioni.volume_suoni == 60);
    CHECK(dati.impostazioni.sfumatura_suoni_ms == 800);

    Configurazione cfg;
    Impostazioni imp;
    leggi_config("{}", cfg, imp);
    CHECK(imp.volume_suoni == 80);
    CHECK(imp.sfumatura_suoni_ms == 1500);
    CHECK_THROWS_WITH_AS(leggi_config(R"({"suoni":{"volume":120}})", cfg, imp), doctest::Contains("suoni.volume"),
                         ErroreDati);
    CHECK_THROWS_WITH_AS(leggi_config(R"({"suoni":{"sfumaturaMs":20000}})", cfg, imp),
                         doctest::Contains("suoni.sfumaturaMs"), ErroreDati);
}

TEST_CASE("config: tempi dei Duelli") {
    Configurazione cfg;
    Impostazioni imp;
    CHECK(cfg.duelli.orologio_ms == 60000);
    CHECK(cfg.duelli.seconda_lettera_ms == 3000);
    CHECK(cfg.duelli.lettera_ms == 2000);
    CHECK(cfg.duelli.cambio_parola_ms == 1500);
    CHECK(cfg.duelli.ritardo_ms == 1000);
    CHECK(cfg.centos.ritardo_ms == 1500);
    leggi_config(R"({"duelli":{"timerSec":45,"secondaLetteraSec":5,"lettereOgniSec":4,"cambioParolaMs":1000,
                     "ritardoTimerMs":1500},"centos":{"ritardoAvvioMs":2000}})", cfg, imp);
    CHECK(cfg.duelli.ritardo_ms == 1500);
    CHECK(cfg.centos.ritardo_ms == 2000);
    CHECK_THROWS_WITH_AS(leggi_config(R"({"centos":{"ritardoAvvioMs":9000}})", cfg, imp),
                         doctest::Contains("centos.ritardoAvvioMs"), ErroreDati);
    CHECK(cfg.duelli.seconda_lettera_ms == 5000);
    CHECK(cfg.duelli.orologio_ms == 45000);
    CHECK(cfg.duelli.lettera_ms == 4000);
    CHECK(cfg.duelli.cambio_parola_ms == 1000);
    CHECK_THROWS_WITH_AS(leggi_config(R"({"duelli":{"lettereOgniSec":0}})", cfg, imp),
                         doctest::Contains("duelli.lettereOgniSec"), ErroreDati);
}

TEST_CASE("regole.md: una sezione per modalità, solo per le plance") {
    std::vector<std::string> avvisi;
    const auto r = leggi_regole("# Regole del gioco\r\nnota ignorata\r\n\r\n## Estas\r\n\r\nRiga uno\r\n- punto\r\n\r\n"
                                "## centos\nCento secondi.\n## boh\ntesto perso\n",
                                avvisi);
    REQUIRE(r.size() == kTutteLeModalita.size());
    CHECK(r[static_cast<std::size_t>(IdModalita::Estas)] == "Riga uno\n- punto");
    CHECK(r[static_cast<std::size_t>(IdModalita::Centos)] == "Cento secondi.");
    CHECK(r[static_cast<std::size_t>(IdModalita::Esa)].empty());
    REQUIRE(avvisi.size() == 1);
    CHECK(avvisi[0].find("\"boh\" sconosciuta") != std::string::npos);
    CHECK(chiave_modalita(IdModalita::LaScossa) == "lascossa");
}

TEST_CASE("storico delle parole dei duelli: file modificabile a mano, aggiunte in fondo") {
    test::CartellaTemporanea d;
    const auto file = d.percorso() / "duelli" / "usate.csv";
    CHECK(leggi_parole_usate(file).empty());  // file assente
    aggiungi_parola_usata(file, "Cane", "2026-12-15");
    aggiungi_parola_usata(file, "Perché", "2026-12-15");
    CHECK(leggi_parole_usate(file) == std::vector<std::string>{"Cane", "Perché"});
    CHECK(leggi_file(file) == "parola;data\nCane;2026-12-15\nPerché;2026-12-15\n");

    // scritto a mano in Excel: BOM, CRLF, senza data, righe vuote
    d.scrivi("usate2.csv", "\xEF\xBB\xBFParola\r\nAcqua\r\n\r\n  Fuoco ;2025-12-01\r\n");
    CHECK(leggi_parole_usate(d.percorso() / "usate2.csv") == std::vector<std::string>{"Acqua", "Fuoco"});
}
