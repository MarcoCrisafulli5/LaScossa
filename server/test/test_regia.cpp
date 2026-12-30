#include <doctest/doctest.h>

#include <algorithm>
#include <filesystem>

#include <nlohmann/json.hpp>

#include "cartella_temporanea.hpp"
#include "regia.hpp"

using namespace lascossa;
using namespace lascossa::server;
using nlohmann::json;
namespace fs = std::filesystem;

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
    REQUIRE(m.size() == 2);
    CHECK(m[0]["tipo"] == "snapshot");
    CHECK(m[1]["tipo"] == "audio");  // catalogo dei suoni da precaricare (vuoto senza suoni.csv)
    CHECK(m[1]["catalogo"].empty());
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
    prepara(d, R"({"concorrenti":{"numero":3},"esa":{"letturaIndizioMs":1000,"timerRispostaSec":2}})");
    d.scrivi("contenuti/mod2_esa.csv",
             "indizio1;indizio2;indizio3;soluzione\nRoma;Cesare;Rubicone;Il dado è tratto\n");
}
}  // namespace

TEST_CASE("ESA: TIMER_SCADUTO lo genera il server; la frase arriva al pubblico solo con RIVELA") {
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
    // allo scadere la frase non compare da sola (20/12)
    CHECK(per(out, kPubblico)[0].dump().find("dado") == std::string::npos);
    CHECK(s.regia.partita().registro().back().tipo == TipoEvento::TimerScaduto);
    CHECK_FALSE(s.regia.prossima_scadenza().has_value());
    CHECK(s.regia.scadenza(9000).empty());  // una volta sola

    out = s.invia("RIVELA");
    REQUIRE(per(out, kPubblico).size() == 1);
    CHECK(per(out, kPubblico)[0]["vista"]["esa"]["stato"] == "Rivelata");
    CHECK(per(out, kPubblico)[0]["vista"]["esa"]["frase"] == "Il dado è tratto");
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

TEST_CASE("Triello: in attesa materia e valore, la domanda solo in onda, mai la risposta giusta prima del giudizio") {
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
    CHECK(pub["valore"]["punti"] == 300);  // il valore va in onda con la materia (29/12): non è una soluzione
    CHECK(pub["valore"]["scossa"] == false);
    std::string pubblico = per(out, kPubblico).back().dump();
    CHECK(pubblico.find("Australia") == std::string::npos);  // la domanda non è ancora in onda
    CHECK(pubblico.find("Canberra") == std::string::npos);

    out = s.regia.messaggio(kPlancia, evento("m", "MOSTRA_DOMANDA"), 6000);
    pub = per(out, kPubblico).back()["vista"]["triello"];
    CHECK(pub["domanda"]["testo"] == "Qual è la capitale dell'Australia?");
    CHECK(pub["domanda"]["alternative"].size() == 4);
    CHECK(pub["valore"]["punti"] == 300);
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
    prepara(d, R"({"concorrenti":{"numero":3},"centos":{"durataSec":20,"tentativoSec":5,"ritardoAvvioMs":0}})");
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
    CHECK(pub["comparsaParolaMs"] == 800);
    CHECK(pub["montepremi"].is_null());  // la plancia non l'ha ancora impostato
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

    out = s.invia("IMPOSTA_MONTEPREMI", 10001);
    pub = per(out, kPubblico).back()["vista"]["ghigliottina"];
    CHECK(pub["montepremi"] == 10001);
    CHECK(per(out, kPlancia).back()["vista"]["ghigliottina"]["montepremi"] == 10001);
    s.invia("SELEZIONA", 1);
    out = s.invia("CONFERMA");
    pub = per(out, kPubblico).back()["vista"]["ghigliottina"];
    CHECK(pub["montepremi"] == 5000);
    CHECK(pub["montepremiPrima"] == 10001);
    CHECK(per(out, kPlancia).back()["vista"]["ghigliottina"]["montepremiAttuale"] == 5000);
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

// ------------------------------------------------------------------ Duelli (partita a parte, 15/12)

namespace {

constexpr IdClient kPlanciaDuello = 3;
constexpr IdClient kPubblicoDuello = 4;

void prepara_duelli(const test::CartellaTemporanea& d) {
    prepara(d, R"({"duelli":{"timerSec":60,"secondaLetteraSec":3,"lettereOgniSec":2,"cambioParolaMs":1500,"ritardoTimerMs":0}})");
    d.scrivi("contenuti/mod2_esa.csv", "indizio1;indizio2;indizio3;soluzione\nDado;Rubicone;Cesare;Il dado è tratto\n");
    d.scrivi("contenuti/mod8_duelli.csv",
             "parola;definizione\nCane;Il migliore amico dell'uomo\nAcqua;Bolle a cento gradi al livello del mare\n");
    d.scrivi("contenuti/concorrenti.csv", "nome;foto\nAnna;\nBruno;\n");
}

struct SalaDuelli {
    Regia regia;
    int contatore = 0;
    explicit SalaDuelli(const test::CartellaTemporanea& d, bool nuova = true) : regia(d.percorso(), nuova) {
        for (IdClient c : {kPlancia, kPubblico, kPlanciaDuello, kPubblicoDuello}) regia.connesso(c);
        regia.messaggio(kPlancia, R"({"tipo":"hello","ruolo":"plancia"})", 0);
        regia.messaggio(kPubblico, R"({"tipo":"hello","ruolo":"pubblico"})", 0);
        regia.messaggio(kPlanciaDuello, R"({"tipo":"hello","ruolo":"plancia-duello"})", 0);
        regia.messaggio(kPubblicoDuello, R"({"tipo":"hello","ruolo":"pubblico-duello"})", 0);
    }
    std::vector<Uscita> duello(const std::string& nome, int arg = -1, std::int64_t ora = 1000) {
        json m{{"tipo", "event"}, {"id", "d" + std::to_string(++contatore)}, {"evento", nome}, {"arg", arg}, {"testo", "Cane"}};
        return regia.messaggio(kPlanciaDuello, m.dump(), ora);
    }
    std::vector<Uscita> serata(const std::string& nome, int arg = -1, std::int64_t ora = 1000) {
        return regia.messaggio(kPlancia, evento("s" + std::to_string(++contatore), nome, arg), ora);
    }
    const Duello& d() const { return regia.partita_duello().duello(); }
};

bool rifiutato(const std::vector<Uscita>& out, IdClient c) {
    const auto m = per(out, c);
    return !m.empty() && m[0]["tipo"] == "reject";
}

}  // namespace

TEST_CASE("Duelli: la parola la sceglie il server, entra nello storico e non arriva mai al pubblico") {
    test::CartellaTemporanea d;
    prepara_duelli(d);
    SalaDuelli s(d);

    REQUIRE_FALSE(rifiutato(s.duello("SCEGLI_CATEGORIA", 0), kPlanciaDuello));
    REQUIRE_FALSE(rifiutato(s.duello("SCEGLI_CATEGORIA", 1), kPlanciaDuello));
    auto out = s.duello("MOSTRA_DOMANDA", 77);
    REQUIRE_FALSE(rifiutato(out, kPlanciaDuello));
    REQUIRE(s.d().parola() != nullptr);
    const std::string prima = s.d().parola()->parola;
    CHECK((prima == "Cane" || prima == "Acqua"));
    CHECK(s.regia.partita_duello().registro().back().testo == prima);

    // a tutti gli schermi, ognuno con la sua vista; il pubblico del duello vede solo l'iniziale
    REQUIRE(per(out, kPubblicoDuello).size() == 1);
    const json pub = per(out, kPubblicoDuello)[0]["vista"];
    CHECK(pub["stato"] == "ParolaInGioco");
    CHECK(pub["sinistra"]["nome"] == "Anna");
    CHECK(pub["caselle"].size() == prima.size());
    CHECK(pub["caselle"][0]["testo"] == prima.substr(0, 1));
    CHECK(pub["caselle"][1]["testo"] == "");
    CHECK(pub.dump().find(prima) == std::string::npos);
    CHECK(per(out, kPubblico)[0].dump().find(prima) == std::string::npos);
    CHECK(per(out, kPlanciaDuello).back()["vista"]["parola"] == prima);
    CHECK(per(out, kPlancia).back()["vista"]["server"]["statoDuello"] == "ParolaInGioco");

    // la serata non è toccata: registro e file separati
    CHECK(s.regia.partita().registro().empty());
    CHECK(fs::exists(s.regia.file_registro_duelli()));
    CHECK(leggi_parole_usate(s.regia.file_parole_usate()) == std::vector<std::string>{prima});

    // una lettera dal server, poi Rivela: parola nuova all'altro; la vecchia ora può andare al pubblico
    REQUIRE(*s.regia.prossima_scadenza() == 4000);  // la seconda lettera, 3 s dopo il Via
    out = s.regia.scadenza(4000);
    std::string viste;
    const json caselle = per(out, kPubblicoDuello)[0]["vista"]["caselle"];  // copia: per() restituisce un temporaneo
    for (const auto& c : caselle) viste += c["testo"].get<std::string>();
    CHECK(viste.size() == 2);  // l'iniziale e la seconda lettera
    out = s.duello("RIVELA", -1, 8000);
    const std::string seconda = s.d().parola()->parola;
    CHECK(seconda != prima);
    CHECK(per(out, kPubblicoDuello)[0]["vista"]["ultimoEsito"]["parola"] == prima);
    CHECK(per(out, kPubblicoDuello)[0]["vista"].dump().find(seconda) == std::string::npos);
    CHECK(leggi_parole_usate(s.regia.file_parole_usate()).size() == 2);

    // Annulla: la parola andata in onda resta bruciata
    REQUIRE_FALSE(rifiutato(s.duello("ANNULLA", -1, 9000), kPlanciaDuello));
    CHECK(s.d().parola()->parola == prima);
    CHECK(s.d().in_pausa());
    CHECK(leggi_parole_usate(s.regia.file_parole_usate()).size() == 2);
    REQUIRE_FALSE(rifiutato(s.duello("RIPRENDI_GENERALE", -1, 9500), kPlanciaDuello));

    // senza parole disponibili Rivela chiude il duello
    REQUIRE_FALSE(rifiutato(s.duello("RIVELA", -1, 10000), kPlanciaDuello));
    CHECK(s.d().stato() == Duello::Stato::ParoleFinite);
    CHECK(per(s.duello("FINE_MODALITA"), kPlanciaDuello)[0]["tipo"] == "ack");
    s.duello("SCEGLI_CATEGORIA", 1);
    s.duello("SCEGLI_CATEGORIA", 0);
    out = s.duello("MOSTRA_DOMANDA");
    REQUIRE(rifiutato(out, kPlanciaDuello));
    CHECK(per(out, kPlanciaDuello)[0]["motivo"].get<std::string>().find("parole dei duelli finite") != std::string::npos);
}

TEST_CASE("Duelli: il Via aspetta la pausa della serata; la plancia del duello non apre partite") {
    test::CartellaTemporanea d;
    prepara_duelli(d);
    SalaDuelli s(d);
    s.serata("AVVIA_SERATA");
    s.serata("SCEGLI_MODALITA", static_cast<int>(IdModalita::Esa));
    s.serata("MOSTRA_DOMANDA");  // il timer di ESA corre
    s.duello("SCEGLI_CATEGORIA", 0);
    auto out = s.duello("SCEGLI_CATEGORIA", 1);
    const json plancia = per(out, kPlanciaDuello).back()["vista"];
    CHECK(plancia["server"]["serataTimerCorre"] == true);
    for (const auto& a : plancia["ammessi"]) CHECK(a["evento"] != "MOSTRA_DOMANDA");
    out = s.duello("MOSTRA_DOMANDA");
    REQUIRE(rifiutato(out, kPlanciaDuello));
    CHECK(per(out, kPlanciaDuello)[0]["motivo"].get<std::string>().find("timer della serata") != std::string::npos);

    s.serata("PAUSA_GENERALE", -1, 2000);
    CHECK_FALSE(rifiutato(s.duello("MOSTRA_DOMANDA", -1, 3000), kPlanciaDuello));
    CHECK(s.d().stato() == Duello::Stato::ParolaInGioco);
    CHECK(s.regia.partita().serata().in_pausa());  // la serata resta dov'era

    // il prossimo timer è quello del duello (la serata è in pausa)
    CHECK(*s.regia.prossima_scadenza() == 3000 + 3000);

    out = s.duello("NUOVA_PARTITA");
    REQUIRE(rifiutato(out, kPlanciaDuello));
    // il pubblico del duello non può inviare eventi
    out = s.regia.messaggio(kPubblicoDuello, evento("x", "CONFERMA_GIUSTA"), 4000);
    REQUIRE(rifiutato(out, kPubblicoDuello));
}

TEST_CASE("Duelli: ripresa dopo un crash con l'orologio che corre, storico ricostruito") {
    test::CartellaTemporanea d;
    prepara_duelli(d);
    std::string parola;
    std::vector<std::string> giocate;
    std::filesystem::path registro_duelli;
    {
        SalaDuelli s(d);
        s.duello("SCEGLI_CATEGORIA", 0);
        s.duello("SCEGLI_CATEGORIA", 1);
        s.duello("MOSTRA_DOMANDA", -1, 1000);
        CHECK(rifiutato(s.duello("CONFERMA_SBAGLIATA", -1, 3000), kPlanciaDuello));  // 20/12: non si segna
        s.duello("CONFERMA_GIUSTA", -1, 4000);  // parola nuova a Bruno
        parola = s.d().parola()->parola;
        giocate = s.d().giocate();
        registro_duelli = s.regia.file_registro_duelli();
    }
    fs::remove(d.percorso() / "duelli" / "usate.csv");  // crash tra il registro e lo storico

    SalaDuelli s(d, /*nuova=*/false);
    CHECK(s.regia.file_registro_duelli() == registro_duelli);
    CHECK(s.d().stato() == Duello::Stato::ParolaInGioco);
    CHECK(s.d().parola()->parola == parola);
    CHECK(s.d().palla() == 1);
    CHECK(s.d().in_pausa());  // l'orologio di Bruno correva
    CHECK(s.d().orologio(1).residuo_ms() == 60000);  // fermo all'ultimo evento registrato
    CHECK(leggi_parole_usate(s.regia.file_parole_usate()) == giocate);
    CHECK(giocate.size() == 2);
    CHECK(std::any_of(s.regia.avvisi().begin(), s.regia.avvisi().end(),
                      [](const std::string& a) { return a.find("orologio del duello") != std::string::npos; }));
}

namespace {

constexpr IdClient kSuoni = 10;


std::string suono(const std::string& id, const std::string& azione, const json& extra = json::object()) {
    json m = {{"tipo", "suono"}, {"id", id}, {"azione", azione}};
    m.update(extra);
    return m.dump();
}

void prepara_suoni(const test::CartellaTemporanea& d) {
    prepara(d);
    d.scrivi("contenuti/suoni.csv", "nome;file;tipo;gruppo;volume;tasto\n"
                                    "Applauso;applauso.mp3;effetto;Sala;90;a\n"
                                    "Suspense;suspense.ogg;sottofondo;Sottofondi;;s\n");
    d.scrivi("suoni/applauso.mp3", "mp3");
    d.scrivi("suoni/suspense.ogg", "ogg");
}

}  // namespace

TEST_CASE("Suoni: la soundboard suona sull'uscita scelta, ferma e regola il volume su entrambi i pubblici") {
    test::CartellaTemporanea d;
    prepara_suoni(d);
    Sala s(d);
    s.regia.connesso(kSuoni);
    s.regia.connesso(kPubblicoDuello);
    auto out = s.regia.messaggio(kSuoni, R"({"tipo":"hello","ruolo":"plancia-suoni"})", 10);
    json v = per(out, kSuoni).back()["vista"];
    REQUIRE(v["catalogo"].size() == 2);
    CHECK(v["catalogo"][1]["sottofondo"] == true);
    CHECK(v["catalogo"][0]["tasto"] == "a");
    CHECK(v["uscita"] == "serata");
    CHECK(v["volume"] == 80);
    CHECK(v["uscite"][0]["collegati"] == 1);  // il pubblico della Sala
    CHECK(v["uscite"][0]["sbloccati"] == 0);

    // Il pubblico del duello si collega: riceve vista e stato audio; la soundboard lo conta.
    out = s.regia.messaggio(kPubblicoDuello, R"({"tipo":"hello","ruolo":"pubblico-duello"})", 20);
    auto pd = per(out, kPubblicoDuello);
    REQUIRE(pd.size() == 2);
    CHECK(pd[1]["tipo"] == "audio");
    CHECK(pd[1]["azione"] == "stato");
    CHECK(pd[1]["catalogo"].size() == 2);
    CHECK(pd[1]["catalogo"][0]["file"] == "applauso.mp3");
    CHECK_FALSE(pd[1]["catalogo"][0].contains("tasto"));  // i tasti servono solo alla soundboard
    CHECK(per(out, kSuoni).back()["vista"]["uscite"][1]["collegati"] == 1);

    // Il browser del pubblico sblocca l'audio: la soundboard lo vede. Un secondo messaggio uguale non cambia nulla.
    out = s.regia.messaggio(kPubblico, R"({"tipo":"statoAudio","sbloccato":true})", 30);
    CHECK(per(out, kSuoni).back()["vista"]["uscite"][0]["sbloccati"] == 1);
    CHECK(s.regia.messaggio(kPubblico, R"({"tipo":"statoAudio","sbloccato":true})", 31).empty());

    // Effetto sull'uscita della serata: solo il pubblico della serata lo riceve.
    out = s.regia.messaggio(kSuoni, suono("s1", "suona", {{"nome", "Applauso"}}), 40);
    CHECK(per(out, kSuoni).front()["tipo"] == "ack");
    REQUIRE(per(out, kPubblico).size() == 1);
    CHECK(per(out, kPubblico)[0]["tipo"] == "audio");
    CHECK(per(out, kPubblico)[0]["azione"] == "suona");
    CHECK(per(out, kPubblico)[0]["nome"] == "Applauso");
    CHECK(per(out, kPubblicoDuello).empty());
    CHECK(per(out, kPlancia).empty());  // le plance di gioco non c'entrano

    // Doppio invio: solo ack, il suono non riparte.
    out = s.regia.messaggio(kSuoni, suono("s1", "suona", {{"nome", "Applauso"}}), 41);
    CHECK(per(out, kPubblico).empty());

    // Si passa all'uscita del duello: il sottofondo va lì e la soundboard lo vede in corso.
    s.regia.messaggio(kSuoni, suono("s2", "uscita", {{"uscita", "duello"}}), 50);
    out = s.regia.messaggio(kSuoni, suono("s3", "suona", {{"nome", "Suspense"}}), 60);
    CHECK(per(out, kPubblico).empty());
    REQUIRE(per(out, kPubblicoDuello).size() == 1);
    v = per(out, kSuoni).back()["vista"];
    REQUIRE(v["inCorso"].size() == 1);
    CHECK(v["inCorso"][0]["nome"] == "Suspense");
    CHECK(v["inCorso"][0]["uscita"] == "duello");
    CHECK(v["inCorso"][0]["dalMs"] == 60);

    // Lo stesso sottofondo due volte: rifiutato.
    out = s.regia.messaggio(kSuoni, suono("s4", "suona", {{"nome", "Suspense"}}), 61);
    CHECK(per(out, kSuoni).front()["tipo"] == "reject");

    // Un pubblico del duello che si ricollega riprende il sottofondo in corso.
    s.regia.connesso(12);
    out = s.regia.messaggio(12, R"({"tipo":"hello","ruolo":"pubblico-duello"})", 70);
    CHECK(per(out, 12)[1]["sottofondi"] == json::array({"Suspense"}));
    out = s.regia.disconnesso(12, 71);
    CHECK(per(out, kSuoni).back()["vista"]["uscite"][1]["collegati"] == 1);

    // Volume e "ferma" arrivano a tutti i pubblici, qualunque sia l'uscita scelta.
    out = s.regia.messaggio(kSuoni, suono("s5", "volume", {{"valore", 35}}), 80);
    CHECK(per(out, kPubblico)[0]["valore"] == 35);
    CHECK(per(out, kPubblicoDuello)[0]["valore"] == 35);
    CHECK(per(out, kSuoni).back()["vista"]["volume"] == 35);
    out = s.regia.messaggio(kSuoni, suono("s6", "ferma", {{"nome", "Suspense"}}), 90);
    CHECK(per(out, kPubblico)[0]["azione"] == "ferma");
    CHECK(per(out, kPubblicoDuello)[0]["azione"] == "ferma");
    CHECK(per(out, kSuoni).back()["vista"]["inCorso"].empty());
    out = s.regia.messaggio(kSuoni, suono("s7", "fermaTutto"), 95);
    CHECK(per(out, kPubblico)[0]["azione"] == "fermaTutto");
    CHECK(per(out, kPubblicoDuello)[0]["azione"] == "fermaTutto");

    // Niente di tutto questo tocca le partite.
    CHECK(s.regia.partita().registro().empty());
}

TEST_CASE("Suoni: comandi rifiutati e ruoli separati") {
    test::CartellaTemporanea d;
    prepara_suoni(d);
    Sala s(d);
    s.regia.connesso(kSuoni);
    s.regia.messaggio(kSuoni, R"({"tipo":"hello","ruolo":"plancia-suoni"})", 0);

    const auto rifiuto = [&](IdClient c, const std::string& m) {
        const auto r = per(s.regia.messaggio(c, m, 1), c);
        return !r.empty() && r.front()["tipo"] == "reject";
    };
    CHECK(rifiuto(kSuoni, suono("a", "suona", {{"nome", "Fischio"}})));      // non nel catalogo
    CHECK(rifiuto(kSuoni, suono("b", "volume", {{"valore", 101}})));
    CHECK(rifiuto(kSuoni, suono("c", "uscita", {{"uscita", "plancia"}})));
    CHECK(rifiuto(kSuoni, suono("d", "balla")));
    CHECK(rifiuto(kSuoni, R"({"tipo":"suono","azione":"fermaTutto"})"));    // senza id
    CHECK(rifiuto(kPlancia, suono("e", "suona", {{"nome", "Applauso"}})));  // la plancia di gioco non suona
    CHECK(rifiuto(kPubblico, suono("f", "suona", {{"nome", "Applauso"}})));
    CHECK(rifiuto(kSuoni, evento("g", "AVVIA_SERATA")));                    // la soundboard non gioca
    CHECK(rifiuto(kSuoni, R"({"tipo":"statoAudio","sbloccato":true})"));    // lo stato audio è dei pubblici
    CHECK(s.regia.partita().registro().empty());
}

TEST_CASE("Suoni: il PIN della plancia vale anche per la soundboard") {
    test::CartellaTemporanea d;
    prepara(d, R"({"concorrenti":{"numero":3},"plancia":{"pin":"4321"}})");
    Regia r(d.percorso(), false);
    r.connesso(kSuoni);
    auto m = per(r.messaggio(kSuoni, R"({"tipo":"hello","ruolo":"plancia-suoni"})", 0), kSuoni);
    CHECK(m[0]["tipo"] == "reject");
    m = per(r.messaggio(kSuoni, R"({"tipo":"hello","ruolo":"plancia-suoni","pin":"4321"})", 0), kSuoni);
    CHECK(m[0]["tipo"] == "snapshot");
    CHECK(m[0]["vista"]["catalogo"].empty());  // senza suoni.csv: catalogo vuoto
}

TEST_CASE("regole: le ricevono le plance, mai il pubblico (20/12)") {
    test::CartellaTemporanea d;
    prepara(d);
    d.scrivi("contenuti/regole.md", "# Regole\n\n## estas\nSi dice Estas o non Estas.\n\n## duelli\nUno contro uno.\n");
    Sala s(d, true);
    auto out = s.invia("AVVIA_SERATA");
    const json regole = per(out, kPlancia).back()["vista"]["server"]["regole"];
    REQUIRE(regole.size() == kTutteLeModalita.size());
    CHECK(regole[static_cast<std::size_t>(IdModalita::Estas)] == "Si dice Estas o non Estas.");
    CHECK(regole[static_cast<std::size_t>(IdModalita::Duelli)] == "Uno contro uno.");
    CHECK(per(out, kPubblico).back().dump().find("Estas o non Estas.") == std::string::npos);
}
