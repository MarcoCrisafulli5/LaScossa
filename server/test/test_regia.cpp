#include <doctest/doctest.h>

#include <nlohmann/json.hpp>

#include "cartella_temporanea.hpp"
#include "regia.hpp"

using namespace lascossa;
using namespace lascossa::server;
using nlohmann::json;

namespace {

constexpr IdClient kPlancia = 1;
constexpr IdClient kPubblico = 2;

void prepara(const test::CartellaTemporanea& d, std::string_view config = R"({"concorrenti":{"numero":3}})") {
    d.scrivi("config.json", config);
    d.scrivi("contenuti/mod1_estas.csv",
             "categoria;oggetto;appartiene\nPiatti tipici regionali;Arancini;si\nPiatti tipici regionali;Sushi;no\n");
}

// Messaggi ricevuti da un client in una risposta.
std::vector<json> per(const std::vector<Uscita>& out, IdClient c) {
    std::vector<json> r;
    for (const auto& u : out) {
        if (u.destinatario == c) r.push_back(json::parse(u.testo));
    }
    return r;
}

std::string evento(const std::string& id, const std::string& nome, int arg = -1) {
    return json{{"tipo", "event"}, {"id", id}, {"evento", nome}, {"arg", arg}}.dump();
}

struct Sala {
    Regia regia;
    int contatore = 0;
    explicit Sala(const test::CartellaTemporanea& d, bool nuova = false) : regia(d.percorso(), nuova) {
        regia.connesso(kPlancia);
        regia.connesso(kPubblico);
        regia.messaggio(kPlancia, R"({"tipo":"hello","ruolo":"plancia"})", 0);
        regia.messaggio(kPubblico, R"({"tipo":"hello","ruolo":"pubblico"})", 0);
    }
    std::vector<Uscita> invia(const std::string& nome, int arg = -1) {
        return regia.messaggio(kPlancia, evento("e" + std::to_string(++contatore), nome, arg), 1000);
    }
};

}  // namespace

TEST_CASE("hello: snapshot per ruolo; il pubblico non può inviare eventi") {
    test::CartellaTemporanea d;
    prepara(d);
    Regia r(d.percorso(), false);
    r.connesso(kPubblico);
    auto m = per(r.messaggio(kPubblico, R"({"tipo":"hello","ruolo":"pubblico"})", 5), kPubblico);
    REQUIRE(m.size() == 1);
    CHECK(m[0]["tipo"] == "snapshot");
    CHECK(m[0]["vista"]["modalita"].is_null());
    CHECK_FALSE(m[0]["vista"].contains("ammessi"));

    m = per(r.messaggio(kPubblico, evento("x", "AVVIA_SERATA"), 5), kPubblico);
    REQUIRE(m.size() == 1);
    CHECK(m[0]["tipo"] == "reject");
    CHECK(r.partita().registro().empty());
}

TEST_CASE("partita: ack, aggiornamenti a entrambi, soluzione mai al pubblico") {
    test::CartellaTemporanea d;
    prepara(d);
    Sala s(d);

    auto out = s.invia("AVVIA_SERATA");
    auto plancia = per(out, kPlancia);
    REQUIRE(plancia.size() == 2);
    CHECK(plancia[0]["tipo"] == "ack");
    CHECK(plancia[1]["tipo"] == "update");
    CHECK(plancia[1]["vista"]["statoSerata"] == "SceltaModalita");
    CHECK(per(out, kPubblico).size() == 1);

    s.invia("SCEGLI_MODALITA", 0);
    out = s.invia("SCEGLI_CATEGORIA", 0);
    CHECK(per(out, kPlancia).back()["vista"]["estas"]["anteprima"] == "Arancini");
    const std::string attesa = per(out, kPubblico).back().dump();
    CHECK(attesa.find("Piatti tipici regionali") != std::string::npos);
    CHECK(attesa.find("Arancini") == std::string::npos);  // l'oggetto in arrivo resta in plancia

    out = s.invia("MOSTRA_DOMANDA");
    const json vp = per(out, kPlancia).back()["vista"];
    CHECK(vp["estas"]["oggetto"] == "Arancini");
    CHECK(vp["estas"]["oggettoAppartiene"] == true);

    const std::string pubblico = per(out, kPubblico).back().dump();
    CHECK(pubblico.find("Arancini") != std::string::npos);
    CHECK(pubblico.find("Sushi") == std::string::npos);  // oggetti futuri
    CHECK(pubblico.find("appartiene") == std::string::npos);
    CHECK(pubblico.find("corretta") == std::string::npos);
    CHECK(pubblico.find("soluzione") == std::string::npos);
}

TEST_CASE("evento rifiutato: reject con motivo, registro invariato, plancia aggiornata") {
    test::CartellaTemporanea d;
    prepara(d);
    Sala s(d);
    const auto out = s.invia("CONFERMA");
    const auto plancia = per(out, kPlancia);
    REQUIRE(plancia.size() == 2);
    CHECK(plancia[0]["tipo"] == "reject");
    CHECK(plancia[0]["motivo"] == "CONFERMA non ammesso in Lobby");
    CHECK(plancia[1]["vista"]["debug"]["ultimiRifiutati"].size() == 1);
    CHECK(per(out, kPubblico).empty());
    CHECK(s.regia.partita().registro().empty());
}

TEST_CASE("doppio invio dello stesso id: confermato ma applicato una volta") {
    test::CartellaTemporanea d;
    prepara(d);
    Sala s(d);
    s.regia.messaggio(kPlancia, evento("uguale", "PAUSA_GENERALE"), 1);
    const auto m = per(s.regia.messaggio(kPlancia, evento("uguale", "PAUSA_GENERALE"), 2), kPlancia);
    REQUIRE(m.size() == 1);
    CHECK(m[0]["tipo"] == "ack");
    CHECK(s.regia.partita().registro().size() == 1);
}

TEST_CASE("ripresa dopo un crash: stesso stato, registro che continua") {
    test::CartellaTemporanea d;
    prepara(d);
    std::filesystem::path file;
    {
        Sala s(d);
        s.invia("AVVIA_SERATA");
        s.invia("SCEGLI_MODALITA", 0);
        s.invia("SCEGLI_CATEGORIA", 0);
        s.invia("MOSTRA_DOMANDA");
        s.invia("SELEZIONA", 1);
        s.invia("ANNULLA");
        file = s.regia.file_registro();
    }
    Sala ripresa(d);
    CHECK(ripresa.regia.file_registro() == file);
    CHECK(ripresa.regia.partita().serata().stato() == Serata::Stato::InGioco);
    CHECK(ripresa.regia.partita().registro().size() == 4);  // il SELEZIONA è stato annullato
    ripresa.invia("SELEZIONA", 0);
    CHECK(RegistroSuFile::leggi(file).eventi.size() == 7);
}

TEST_CASE("nuova partita: rifiutata in gioco, ammessa nella lobby; serata chiusa non si riprende") {
    test::CartellaTemporanea d;
    prepara(d);
    Sala s(d);
    s.invia("AVVIA_SERATA");
    s.invia("SCEGLI_MODALITA", 0);
    CHECK(per(s.invia("NUOVA_PARTITA"), kPlancia)[0]["tipo"] == "reject");

    s.invia("FINE_MODALITA");
    s.invia("CHIUDI_SERATA");
    const auto prima = s.regia.file_registro();
    CHECK(per(s.invia("NUOVA_PARTITA"), kPlancia)[0]["tipo"] == "ack");
    CHECK(s.regia.file_registro() != prima);
    CHECK(s.regia.partita().serata().stato() == Serata::Stato::Lobby);

    s.invia("AVVIA_SERATA");
    s.invia("CHIUDI_SERATA");
    Sala dopo(d);  // l'ultima partita è chiusa: se ne apre una nuova
    CHECK(dopo.regia.partita().serata().stato() == Serata::Stato::Lobby);
    CHECK(dopo.regia.partita().registro().empty());
}

TEST_CASE("PIN della plancia") {
    test::CartellaTemporanea d;
    prepara(d, R"({"plancia":{"pin":"1234"}})");
    Regia r(d.percorso(), false);
    r.connesso(kPlancia);
    CHECK(per(r.messaggio(kPlancia, R"({"tipo":"hello","ruolo":"plancia","pin":"0000"})", 0), kPlancia)[0]["tipo"] ==
          "reject");
    CHECK(per(r.messaggio(kPlancia, evento("a", "AVVIA_SERATA"), 0), kPlancia)[0]["tipo"] == "reject");
    CHECK(per(r.messaggio(kPlancia, R"({"tipo":"hello","ruolo":"plancia","pin":"1234"})", 0), kPlancia)[0]["tipo"] ==
          "snapshot");
}

TEST_CASE("messaggi malformati e ping") {
    test::CartellaTemporanea d;
    prepara(d);
    Regia r(d.percorso(), false);
    r.connesso(kPlancia);
    CHECK(per(r.messaggio(kPlancia, "{rotto", 0), kPlancia)[0]["tipo"] == "reject");
    CHECK(per(r.messaggio(kPlancia, R"({"tipo":"boh"})", 0), kPlancia)[0]["tipo"] == "reject");
    const auto pong = per(r.messaggio(kPlancia, R"({"tipo":"ping"})", 77), kPlancia);
    CHECK(pong[0]["tipo"] == "pong");
    CHECK(pong[0]["oraServer"] == 77);
}

namespace {
// ESA con tempi brevi: 3 indizi da 1 s, poi 2 s di risposta -> scade 5 s dopo MOSTRA_DOMANDA.
void prepara_esa(const test::CartellaTemporanea& d) {
    prepara(d, R"({"concorrenti":{"numero":3},"esa":{"tempoLetturaIndizioSec":1,"timerRispostaSec":2}})");
    d.scrivi("contenuti/mod2_esa.csv",
             "indizio1;indizio2;indizio3;soluzione\nRoma;Cesare;Rubicone;Il dado è tratto\n");
}
}  // namespace

TEST_CASE("ESA: TIMER_SCADUTO lo genera il server; la frase arriva al pubblico solo dopo") {
    test::CartellaTemporanea d;
    prepara_esa(d);
    Sala s(d, true);
    s.invia("AVVIA_SERATA");
    s.invia("SCEGLI_MODALITA", static_cast<int>(IdModalita::Esa));
    auto out = s.regia.messaggio(kPlancia, evento("m", "MOSTRA_DOMANDA"), 1000);
    REQUIRE(per(out, kPubblico).size() == 1);
    const json pubblico = per(out, kPubblico)[0]["vista"]["esa"];
    CHECK(pubblico["indizi"].size() == 3);
    CHECK(pubblico["timer"]["stato"] == "corre");
    CHECK(pubblico["timer"]["scadenzaMs"] == 6000);
    CHECK(per(out, kPubblico)[0].dump().find("dado") == std::string::npos);  // la soluzione non c'è

    // la plancia non può far scadere il timer
    auto r = per(s.invia("TIMER_SCADUTO"), kPlancia);
    REQUIRE_FALSE(r.empty());
    CHECK(r[0]["tipo"] == "reject");

    REQUIRE(s.regia.prossima_scadenza().has_value());
    CHECK(*s.regia.prossima_scadenza() == 6000);
    CHECK(s.regia.scadenza(5999).empty());  // non ancora

    out = s.regia.scadenza(6000);
    REQUIRE(per(out, kPubblico).size() == 1);
    CHECK(per(out, kPubblico)[0]["vista"]["esa"]["stato"] == "Scaduta");
    CHECK(per(out, kPubblico)[0]["vista"]["esa"]["frase"] == "Il dado è tratto");
    CHECK(s.regia.partita().registro().back().tipo == TipoEvento::TimerScaduto);
    CHECK_FALSE(s.regia.prossima_scadenza().has_value());
    CHECK(s.regia.scadenza(9000).empty());  // una volta sola
}

TEST_CASE("ESA: ripresa dopo un crash con un timer che correva -> pausa generale") {
    test::CartellaTemporanea d;
    prepara_esa(d);
    {
        Sala s(d, true);
        s.invia("AVVIA_SERATA");
        s.invia("SCEGLI_MODALITA", static_cast<int>(IdModalita::Esa));
        s.regia.messaggio(kPlancia, evento("m", "MOSTRA_DOMANDA"), 1000);
    }  // crash

    Regia r(d.percorso(), false);
    CHECK(r.partita().serata().in_pausa());
    CHECK_FALSE(r.prossima_scadenza().has_value());
    CHECK(r.partita().registro().back().arg == kPausaAutomatica);
    bool avvisato = false;
    for (const auto& a : r.avvisi()) avvisato = avvisato || a.find("pausa generale") != std::string::npos;
    CHECK(avvisato);

    // la pausa automatica è nel registro: un'altra ripresa ritrova lo stesso stato, senza doppioni
    Regia r2(d.percorso(), false);
    CHECK(r2.partita().serata().in_pausa());
    CHECK(r2.partita().registro().size() == r.partita().registro().size());
}

TEST_CASE("Date: il pubblico vede gli anni e la domanda, mai l'anno giusto prima del giudizio") {
    test::CartellaTemporanea d;
    prepara(d, R"({"concorrenti":{"numero":3},"date":{"comparsaAnnoMs":700}})");
    d.scrivi("contenuti/mod3_date.csv",
             "anno1;anno2;anno3;anno4;domanda;anno_corretto\n"
             "1914;1939;1945;1968;Inizio della Prima guerra mondiale;1914\n"
             "1914;1939;1945;1968;Sbarco sulla Luna;1969\n");
    // anno_corretto fuori dal round: i dati non si caricano
    CHECK_THROWS_AS(Regia(d.percorso(), true), ErroreDati);
    d.scrivi("contenuti/mod3_date.csv",
             "anno1;anno2;anno3;anno4;domanda;anno_corretto\n"
             "1914;1939;1945;1968;Inizio della Prima guerra mondiale;1914\n"
             "1914;1939;1945;1969;Primo uomo sulla Luna;1969\n");
    Sala s(d, true);
    s.invia("AVVIA_SERATA");
    s.invia("SCEGLI_MODALITA", static_cast<int>(IdModalita::Date));
    auto out = s.regia.messaggio(kPlancia, evento("r", "SCEGLI_CATEGORIA", 0), 4000);
    const json vp = per(out, kPlancia).back()["vista"]["date"];
    CHECK(vp["round"][0]["nome"] == "1914 · 1939 · 1945 · 1968");
    CHECK(vp["anteprima"]["annoCorretto"] == "1914");
    const json pub = per(out, kPubblico).back()["vista"]["date"];
    CHECK(pub["stato"] == "AttesaDomanda");
    CHECK(pub["anni"].size() == 4);
    CHECK(pub["aperturaRoundMs"] == 4000);
    CHECK(pub["comparsaAnnoMs"] == 700);
    CHECK(pub["domanda"] == "");
    CHECK(per(out, kPubblico).back().dump().find("Prima guerra") == std::string::npos);

    out = s.invia("MOSTRA_DOMANDA");
    std::string pubblico = per(out, kPubblico).back().dump();
    CHECK(pubblico.find("Prima guerra") != std::string::npos);
    CHECK(pubblico.find("corrett") == std::string::npos);
    CHECK(pubblico.find("soluzione") == std::string::npos);
    CHECK(pubblico.find("giusta") == std::string::npos);
    CHECK(pubblico.find("Luna") == std::string::npos);  // domande future

    s.invia("SELEZIONA", 0);
    out = s.invia("CONFERMA");
    CHECK(per(out, kPubblico).back()["vista"]["date"]["anni"][0]["stato"] == "giusta");
}

TEST_CASE("La Scossa: il pubblico vede domanda e alternative, mai la scossa prima che qualcuno la prenda") {
    test::CartellaTemporanea d;
    prepara(d, R"({"concorrenti":{"numero":3},"lascossa":{"comparsaAlternativaMs":200}})");
    d.scrivi("contenuti/mod4_lascossa.csv",
             "domanda;alt1;alt2;alt3;alt4;alt5;alt6;alt7;alt8;alt9;sbagliata\n"
             "Quali sono capitali europee?;Roma;Parigi;Madrid;Berlino;Lisbona;Vienna;Atene;Barcellona;Dublino;8\n"
             "Quali sono pianeti del Sistema solare?;Mercurio;Venere;Terra;Plutone;Marte;Giove;Saturno;Urano;Nettuno;4\n");
    Sala s(d, true);
    s.invia("AVVIA_SERATA");
    s.invia("SCEGLI_MODALITA", static_cast<int>(IdModalita::LaScossa));
    auto out = s.invia("SCEGLI_CATEGORIA", 0);
    const json vp = per(out, kPlancia).back()["vista"]["lascossa"];
    CHECK(vp["round"][0]["domanda"] == "Quali sono capitali europee?");
    CHECK(vp["scossa"] == 7);
    CHECK(vp["alternative"][7]["corretta"] == false);
    json pub = per(out, kPubblico).back()["vista"]["lascossa"];
    CHECK(pub["stato"] == "AttesaRound");
    CHECK(pub["domanda"] == "Quali sono capitali europee?");
    CHECK(pub["alternative"].empty());
    CHECK(per(out, kPubblico).back().dump().find("Barcellona") == std::string::npos);

    out = s.regia.messaggio(kPlancia, evento("m", "MOSTRA_DOMANDA"), 5000);
    pub = per(out, kPubblico).back()["vista"]["lascossa"];
    CHECK(pub["alternative"].size() == 9);
    CHECK(pub["aperturaMs"] == 5000);
    CHECK(pub["comparsaAlternativaMs"] == 200);
    std::string pubblico = per(out, kPubblico).back().dump();
    CHECK(pubblico.find("Barcellona") != std::string::npos);
    CHECK(pubblico.find("corrett") == std::string::npos);
    CHECK(pubblico.find("\"scossa\"") == std::string::npos);  // nessun campo "scossa"
    CHECK(pubblico.find("soluzione") == std::string::npos);
    CHECK(pubblico.find("sbagliata") == std::string::npos);
    CHECK(pubblico.find("Plutone") == std::string::npos);  // round futuri

    s.invia("SELEZIONA", 0);
    out = s.invia("CONFERMA");
    pub = per(out, kPubblico).back()["vista"]["lascossa"];
    CHECK(pub["alternative"][0]["stato"] == "giusta");
    CHECK(per(out, kPubblico).back().dump().find("sbagliata") == std::string::npos);
    s.invia("SELEZIONA", 7);
    out = s.invia("CONFERMA");
    pub = per(out, kPubblico).back()["vista"]["lascossa"];
    CHECK(pub["statoRound"] == "Scossa");
    CHECK(pub["alternative"][7]["stato"] == "sbagliata");
}

TEST_CASE("Triello: materia a scatola chiusa, valore solo con la domanda, mai la risposta giusta prima del giudizio") {
    test::CartellaTemporanea d;
    prepara(d, R"({"concorrenti":{"numero":3},"triello":{"comparsaAlternativaMs":250}})");
    d.scrivi("contenuti/mod5_triello.csv",
             "materia;domanda;a;b;c;d;corretta;valore\n"
             "Geografia;Qual è la capitale dell'Australia?;Sydney;Canberra;Melbourne;Perth;b;300\n"
             "Scienze;Qual è il simbolo chimico dell'oro?;Ag;Au;Fe;Pb;b;SCOSSA\n");
    Sala s(d, true);
    s.invia("AVVIA_SERATA");
    s.invia("SCEGLI_MODALITA", static_cast<int>(IdModalita::Triello));
    auto out = s.invia("SCEGLI_CATEGORIA", 0);
    const json vp = per(out, kPlancia).back()["vista"]["triello"];
    CHECK(vp["materie"][0]["nome"] == "Geografia");
    CHECK(vp["anteprima"]["valore"]["punti"] == 300);
    CHECK(vp["anteprima"]["alternative"][1]["corretta"] == true);
    json pub = per(out, kPubblico).back()["vista"]["triello"];
    CHECK(pub["stato"] == "AttesaDomanda");
    CHECK(pub["materia"] == "Geografia");
    CHECK(pub["domanda"].is_null());
    std::string pubblico = per(out, kPubblico).back().dump();
    CHECK(pubblico.find("Australia") == std::string::npos);  // la domanda non è ancora in onda
    CHECK(pubblico.find("Canberra") == std::string::npos);
    CHECK(pubblico.find("300") == std::string::npos);        // né il suo valore
    CHECK(pubblico.find("\"valore\"") == std::string::npos);

    out = s.regia.messaggio(kPlancia, evento("m", "MOSTRA_DOMANDA"), 6000);
    pub = per(out, kPubblico).back()["vista"]["triello"];
    CHECK(pub["domanda"]["testo"] == "Qual è la capitale dell'Australia?");
    CHECK(pub["domanda"]["alternative"].size() == 4);
    CHECK(pub["domanda"]["valore"]["punti"] == 300);
    CHECK(pub["domanda"]["valore"]["scossa"] == false);
    CHECK(pub["aperturaMs"] == 6000);
    CHECK(pub["comparsaAlternativaMs"] == 250);
    pubblico = per(out, kPubblico).back().dump();
    CHECK(pubblico.find("corrett") == std::string::npos);
    CHECK(pubblico.find("soluzione") == std::string::npos);
    CHECK(pubblico.find("giusta") == std::string::npos);
    CHECK(pubblico.find("simbolo chimico") == std::string::npos);  // materie future

    s.invia("SELEZIONA", 0);
    out = s.invia("CONFERMA");
    pub = per(out, kPubblico).back()["vista"]["triello"];
    CHECK(pub["domanda"]["alternative"][0]["stato"] == "sbagliata");
    CHECK(pub["stato"] == "DomandaInGioco");
    CHECK(per(out, kPubblico).back().dump().find("giusta") == std::string::npos);
    s.invia("SELEZIONA", 1);
    out = s.invia("CONFERMA");
    pub = per(out, kPubblico).back()["vista"]["triello"];
    CHECK(pub["stato"] == "MateriaChiusa");
    CHECK(pub["statoDomanda"] == "Giusta");
    CHECK(pub["domanda"]["alternative"][1]["stato"] == "giusta");
    CHECK(pub["materie"][0]["chiusa"] == true);
}

TEST_CASE("Centos: due timer dal server, il pubblico non vede mai risposta né domanda successiva") {
    test::CartellaTemporanea d;
    prepara(d, R"({"concorrenti":{"numero":3},"centos":{"durataSec":20,"tentativoSec":5}})");
    d.scrivi("contenuti/mod6_centos.csv",
             "domanda;risposta\n"
             "Qual è la capitale del Portogallo?;Lisbona\n"
             "Quante zampe ha un ragno?;Otto\n");
    Sala s(d, true);
    s.invia("AVVIA_SERATA");
    auto out = s.invia("SCEGLI_MODALITA", static_cast<int>(IdModalita::Centos));
    CHECK(per(out, kPlancia).back()["vista"]["contenuti"]["centosDomande"] == 2);
    CHECK(per(out, kPlancia).back()["vista"]["centos"]["anteprima"]["risposta"] == "Lisbona");
    json pub = per(out, kPubblico).back()["vista"]["centos"];
    CHECK(pub["stato"] == "Pronta");
    CHECK(pub["domanda"].is_null());
    CHECK(per(out, kPubblico).back().dump().find("Portogallo") == std::string::npos);

    out = s.regia.messaggio(kPlancia, evento("m", "MOSTRA_DOMANDA"), 1000);
    pub = per(out, kPubblico).back()["vista"]["centos"];
    CHECK(pub["domanda"] == "Qual è la capitale del Portogallo?");
    CHECK(pub["timerManche"]["stato"] == "corre");
    CHECK(pub["timerManche"]["scadenzaMs"] == 21000);
    CHECK(pub["timerTentativo"]["stato"] == "spento");
    CHECK(pub["tentativoMs"] == 5000);
    std::string pubblico = per(out, kPubblico).back().dump();
    CHECK(pubblico.find("Lisbona") == std::string::npos);
    CHECK(pubblico.find("\"risposta\"") == std::string::npos);
    CHECK(pubblico.find("ragno") == std::string::npos);  // la domanda successiva
    CHECK(pubblico.find("\"anteprima\"") == std::string::npos);

    out = s.regia.messaggio(kPlancia, evento("t1", "AVVIA_TIMER"), 2000);
    pub = per(out, kPubblico).back()["vista"]["centos"];
    CHECK(pub["timerTentativo"]["stato"] == "corre");
    CHECK(pub["avvii"] == 1);
    REQUIRE(s.regia.prossima_scadenza().has_value());
    CHECK(*s.regia.prossima_scadenza() == 7000);  // prima i 5 s
    out = s.regia.scadenza(7000);
    pub = per(out, kPubblico).back()["vista"]["centos"];
    CHECK(pub["timerTentativo"]["stato"] == "scaduto");
    CHECK(pub["domanda"] == "Qual è la capitale del Portogallo?");  // la domanda resta
    CHECK(*s.regia.prossima_scadenza() == 21000);                    // poi la manche

    out = s.regia.scadenza(21000);
    pub = per(out, kPubblico).back()["vista"]["centos"];
    CHECK(pub["stato"] == "TempoScaduto");
    CHECK(pub["domanda"].is_null());
    CHECK_FALSE(s.regia.prossima_scadenza().has_value());
}

TEST_CASE("Ghigliottina: il pubblico non vede mai la parola giusta prima della conferma né la parola finale prima di Rivela") {
    test::CartellaTemporanea d;
    prepara(d, R"({"concorrenti":{"numero":3},"ghigliottina":{"timerSec":30,"attesaEsitoMs":1200}})");
    d.scrivi("contenuti/mod7_ghigliottina.csv",
             "round;parola_a;parola_b;corretta;soluzione_finale\n"
             "Round segreto;Merci;Lettere;a;Treno\n"
             "Round segreto;Vela;Binario;b;Treno\n");
    Sala s(d, true);
    s.invia("AVVIA_SERATA");
    auto out = s.invia("SCEGLI_MODALITA", static_cast<int>(IdModalita::Ghigliottina));
    CHECK(per(out, kPlancia).back()["vista"]["contenuti"]["ghigliottinaRound"] == 1);
    out = s.invia("SCEGLI_CATEGORIA", 0);
    json pl = per(out, kPlancia).back()["vista"]["ghigliottina"];
    CHECK(pl["parolaFinale"] == "Treno");
    CHECK(pl["coppie"][1]["parole"][1]["corretta"] == true);
    json pub = per(out, kPubblico).back()["vista"]["ghigliottina"];
    CHECK(pub["stato"] == "AttesaRound");
    CHECK(pub["numeroCoppie"] == 2);
    CHECK(pub["parolaFinale"].is_null());
    CHECK(pub["attesaEsitoMs"] == 1200);
    std::string pubblico = per(out, kPubblico).back().dump();
    CHECK(pubblico.find("Treno") == std::string::npos);
    CHECK(pubblico.find("Merci") == std::string::npos);  // la coppia non è ancora in onda
    CHECK(pubblico.find("Round segreto") == std::string::npos);

    out = s.invia("MOSTRA_DOMANDA");
    pub = per(out, kPubblico).back()["vista"]["ghigliottina"];
    CHECK(pub["coppia"][0]["etichetta"] == "Merci");
    CHECK(pub["coppia"][1]["etichetta"] == "Lettere");
    pubblico = per(out, kPubblico).back().dump();
    CHECK(pubblico.find("\"corretta\"") == std::string::npos);
    CHECK(pubblico.find("Treno") == std::string::npos);
    CHECK(pubblico.find("Binario") == std::string::npos);  // la coppia successiva

    s.invia("SELEZIONA", 1);
    out = s.invia("CONFERMA");
    pub = per(out, kPubblico).back()["vista"]["ghigliottina"];
    CHECK(pub["coppia"][1]["stato"] == "sbagliata");
    CHECK(pub["coppia"][0]["stato"] == "soluzione");
    CHECK(pub["parole"][0]["etichetta"] == "Merci");

    s.invia("PROSSIMA_DOMANDA");
    s.invia("RIVELA");
    out = s.invia("PROSSIMA_DOMANDA");
    pub = per(out, kPubblico).back()["vista"]["ghigliottina"];
    CHECK(pub["stato"] == "ParoleComplete");
    CHECK(pub["parole"].size() == 2);
    CHECK(pub["timerMs"] == 30000);

    out = s.regia.messaggio(kPlancia, evento("t", "AVVIA_TIMER"), 2000);
    pub = per(out, kPubblico).back()["vista"]["ghigliottina"];
    CHECK(pub["timer"]["stato"] == "corre");
    REQUIRE(s.regia.prossima_scadenza().has_value());
    CHECK(*s.regia.prossima_scadenza() == 32000);
    CHECK(per(out, kPubblico).back().dump().find("Treno") == std::string::npos);

    out = s.regia.scadenza(32000);
    pub = per(out, kPubblico).back()["vista"]["ghigliottina"];
    CHECK(pub["stato"] == "TempoScaduto");
    CHECK(pub["parolaFinale"].is_null());

    out = s.regia.messaggio(kPlancia, evento("r", "RIVELA"), 40000);
    pub = per(out, kPubblico).back()["vista"]["ghigliottina"];
    CHECK(pub["stato"] == "Rivelata");
    CHECK(pub["parolaFinale"] == "Treno");
}
