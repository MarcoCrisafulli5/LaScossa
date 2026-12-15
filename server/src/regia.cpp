#include "regia.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <ctime>

#include "json_viste.hpp"
#include "lascossa/viste.hpp"

namespace lascossa::server {

namespace fs = std::filesystem;
using nlohmann::json;

namespace {

constexpr std::size_t kIdRicordati = 256;
constexpr std::size_t kMassimoTestoRiquadro = 500;

std::string testo(const json& j) { return j.dump(); }

std::string ack(const std::string& id) { return testo({{"tipo", "ack"}, {"id", id}}); }

std::string reject(const json& id, const std::string& motivo) {
    return testo({{"tipo", "reject"}, {"id", id}, {"motivo", motivo}});
}

std::string minuscolo(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

bool contiene(const std::vector<std::string>& v, const std::string& parola) {
    const std::string p = minuscolo(parola);
    return std::any_of(v.begin(), v.end(), [&](const std::string& x) { return minuscolo(x) == p; });
}

// Data di oggi (AAAA-MM-GG) per lo storico delle parole dei duelli.
std::string oggi() {
    const std::time_t t = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    char buf[16];
    std::strftime(buf, sizeof buf, "%Y-%m-%d", &tm);
    return buf;
}

}  // namespace

Regia::Regia(fs::path cartella_dati, bool nuova) : cartella_dati_(std::move(cartella_dati)) {
    apri_partita(carica_dati(cartella_dati_), nuova);
}

void Regia::apri_partita(DatiSerata dati, bool nuova) {
    impostazioni_ = dati.impostazioni;
    avvisi_ = std::move(dati.avvisi);
    partita_ = std::make_unique<Partita>(dati.configurazione, std::move(dati.contenuti));
    file_usate_ = cartella_dati_ / "duelli" / "usate.csv";
    usate_ = leggi_parole_usate(file_usate_);
    const fs::path cartella_partite = cartella_dati_ / "partite";
    const auto ora = std::chrono::system_clock::now();

    const auto ultimo = nuova ? std::nullopt : RegistroSuFile::ultimo(cartella_partite);
    if (!ultimo) {
        registro_.emplace(RegistroSuFile::nuovo(cartella_partite, ora));
        apri_duelli(false);
        return;
    }

    LetturaRegistro letti = RegistroSuFile::leggi(*ultimo);
    if (letti.avviso) avvisi_.push_back(*letti.avviso);
    std::size_t rifiutati = 0;
    for (const Evento& e : letti.eventi) {
        if (!partita_->applica(e)) ++rifiutati;
    }
    if (rifiutati > 0) {
        avvisi_.push_back(std::to_string(rifiutati) + " eventi del registro " + ultimo->filename().generic_string() +
                          " rifiutati durante la ripresa (contenuti cambiati?)");
    }

    if (partita_->serata().stato() == Serata::Stato::Chiusa) {
        // La partita precedente era finita: se ne apre una nuova con gli stessi dati.
        auto cfg = partita_->serata().configurazione();
        auto contenuti = partita_->serata().contenuti();
        partita_ = std::make_unique<Partita>(cfg, std::move(contenuti));
        registro_.emplace(RegistroSuFile::nuovo(cartella_partite, ora));
        apri_duelli(false);
        return;
    }
    if (!letti.eventi.empty()) {
        avvisi_.push_back("ripresa la partita " + ultimo->filename().generic_string() + " (" +
                          std::to_string(letti.eventi.size()) + " eventi)");
    }
    registro_.emplace(RegistroSuFile::riprendi(*ultimo, letti.eventi.size()));

    // Un timer di gioco che correva al momento del crash scadrebbe subito per il tempo passato:
    // si riprende in pausa generale, con il timer fermo all'ultimo evento registrato.
    if (partita_->serata().prossima_scadenza() && !letti.eventi.empty()) {
        const Evento pausa{TipoEvento::PausaGenerale, kPausaAutomatica, letti.eventi.back().t_ms};
        const std::string da = stato_corrente();
        if (partita_->applica(pausa)) {
            registro_->aggiungi(pausa, da);
            avvisi_.push_back("un timer di gioco correva: la partita riprende in pausa generale");
        }
    }
    apri_duelli(true);
}

// I duelli della serata: registro <serata>-duelli.jsonl accanto a quello della serata, ripreso con lei.
void Regia::apri_duelli(bool riprendi) {
    file_duelli_ = RegistroSuFile::file_duelli(registro_->file());
    registro_duelli_.reset();
    duello_ = std::make_unique<PartitaDuello>(partita_->serata().configurazione(), partita_->serata().contenuti());
    if (!riprendi || !fs::exists(file_duelli_)) return;

    LetturaRegistro letti = RegistroSuFile::leggi(file_duelli_);
    if (letti.avviso) avvisi_.push_back(*letti.avviso);
    std::size_t rifiutati = 0;
    for (const Evento& e : letti.eventi) {
        if (!duello_->applica(e)) ++rifiutati;
    }
    if (rifiutati > 0) {
        avvisi_.push_back(std::to_string(rifiutati) + " eventi del registro " + file_duelli_.filename().generic_string() +
                          " rifiutati durante la ripresa (parole cambiate?)");
    }
    registro_duelli_.emplace(RegistroSuFile::riprendi(file_duelli_, letti.eventi.size()));
    if (!letti.eventi.empty()) {
        avvisi_.push_back("ripresi i duelli (" + std::to_string(letti.eventi.size()) + " eventi)");
    }
    if (duello_->duello().prossima_scadenza() && !letti.eventi.empty()) {
        const Evento pausa{TipoEvento::PausaGenerale, kPausaAutomatica, letti.eventi.back().t_ms};
        const std::string da = stato_duello();
        if (duello_->applica(pausa)) {
            registro_duelli_->aggiungi(pausa, da);
            avvisi_.push_back("un orologio del duello correva: il duello riprende in pausa generale");
        }
    }
    brucia_parole();  // se il server è caduto tra il registro e lo storico
}

RegistroSuFile& Regia::registro_duelli() {
    if (!registro_duelli_) registro_duelli_.emplace(RegistroSuFile::riprendi(file_duelli_, 0));
    return *registro_duelli_;
}

std::vector<std::string> Regia::parole_disponibili() const {
    std::vector<std::string> r;
    for (const ParolaDuello& p : duello_->duello().parole()) {
        if (!contiene(usate_, p.parola) && !contiene(duello_->duello().giocate(), p.parola)) r.push_back(p.parola);
    }
    return r;
}

std::string Regia::prepara_evento_duello(Evento& e) {
    e.testo.clear();  // la parola la sceglie il server, mai il browser
    const bool parola_nuova =
        e.tipo == TipoEvento::MostraDomanda || e.tipo == TipoEvento::ConfermaGiusta || e.tipo == TipoEvento::Rivela;
    if (!parola_nuova) return {};
    if (e.tipo == TipoEvento::MostraDomanda && serata_timer_corre()) {
        return "un timer della serata sta correndo: metti in pausa la serata prima del Via";
    }
    const auto disponibili = parole_disponibili();
    if (disponibili.empty()) {
        if (e.tipo == TipoEvento::MostraDomanda) {
            return "parole dei duelli finite: sono tutte in duelli/usate.csv (svuotalo o aggiungi parole a "
                   "mod8_duelli.csv)";
        }
        e.arg = -1;  // senza parola nuova il duello si chiude (ParoleFinite)
        return {};
    }
    std::uniform_int_distribution<std::size_t> quale(0, disponibili.size() - 1);
    std::uniform_int_distribution<int> seme(0, 1'000'000'000);
    e.testo = disponibili[quale(caso_)];
    e.arg = seme(caso_);
    return {};
}

void Regia::brucia_parole() {
    for (const std::string& p : duello_->duello().giocate()) {
        if (contiene(usate_, p)) continue;
        aggiungi_parola_usata(file_usate_, p, oggi());  // dopo il registro: bruciata anche se poi si annulla
        usate_.push_back(p);
    }
}

std::optional<std::int64_t> Regia::prossima_scadenza() const {
    const auto a = partita_->serata().prossima_scadenza();
    const auto b = duello_->duello().prossima_scadenza();
    if (a && b) return std::min(*a, *b);
    return a ? a : b;
}

std::vector<Uscita> Regia::scadenza(std::int64_t ora) {
    bool cambiato = false;
    const Evento e{TipoEvento::TimerScaduto, -1, ora};
    if (const auto q = partita_->serata().prossima_scadenza(); q && ora >= *q) {
        const std::string da = stato_corrente();
        if (partita_->applica(e)) {
            registro_->aggiungi(e, da);  // prima il registro, poi gli schermi
            cambiato = true;
        }
    }
    if (const auto q = duello_->duello().prossima_scadenza(); q && ora >= *q) {
        const std::string da = stato_duello();
        if (duello_->applica(e)) {
            registro_duelli().aggiungi(e, da);
            cambiato = true;
        }
    }
    return cambiato ? a_tutti(ora) : std::vector<Uscita>{};
}

void Regia::connesso(IdClient c) { client_[c] = Ruolo::Nessuno; }

void Regia::disconnesso(IdClient c) { client_.erase(c); }

std::vector<Uscita> Regia::messaggio(IdClient c, std::string_view testo_msg, std::int64_t ora) {
    json m;
    try {
        m = json::parse(testo_msg);
    } catch (const json::parse_error&) {
        return {{c, reject(nullptr, "messaggio non valido: JSON malformato")}};
    }
    const std::string tipo = m.is_object() ? m.value("tipo", std::string()) : std::string();
    if (tipo == "hello") return su_hello(c, m, ora);
    if (tipo == "ping") return {{c, testo({{"tipo", "pong"}, {"oraServer", ora}})}};
    if (tipo == "event") return su_evento(c, m, ora);
    return {{c, reject(nullptr, "tipo di messaggio sconosciuto: \"" + tipo + "\"")}};
}

std::vector<Uscita> Regia::su_hello(IdClient c, const json& m, std::int64_t ora) {
    const std::string ruolo = m.value("ruolo", std::string());
    Ruolo r = Ruolo::Nessuno;
    if (ruolo == "plancia" || ruolo == "plancia-duello") {
        if (impostazioni_.pin) {
            const auto pin = m.contains("pin") && m["pin"].is_string() ? m["pin"].get<std::string>() : std::string();
            if (pin != *impostazioni_.pin) return {{c, reject(nullptr, "PIN della plancia errato")}};
        }
        r = ruolo == "plancia" ? Ruolo::Plancia : Ruolo::PlanciaDuello;
    } else if (ruolo == "pubblico") {
        r = Ruolo::Pubblico;
    } else if (ruolo == "pubblico-duello") {
        r = Ruolo::PubblicoDuello;
    } else {
        return {{c, reject(nullptr, "ruolo sconosciuto: usa \"plancia\", \"pubblico\", \"plancia-duello\" o "
                                    "\"pubblico-duello\"")}};
    }
    client_[c] = r;
    return {{c, messaggio_vista("snapshot", r, ora)}};
}

std::vector<Uscita> Regia::su_evento(IdClient c, const json& m, std::int64_t ora) {
    const json id_json = m.contains("id") ? m["id"] : json(nullptr);
    const auto ruolo = client_.find(c);
    if (ruolo == client_.end() || (ruolo->second != Ruolo::Plancia && ruolo->second != Ruolo::PlanciaDuello)) {
        return {{c, reject(id_json, "solo la plancia può inviare eventi")}};
    }
    const bool duello = ruolo->second == Ruolo::PlanciaDuello;
    if (!id_json.is_string() || id_json.get<std::string>().empty()) {
        return {{c, reject(id_json, "evento senza id")}};
    }
    const std::string id = id_json.get<std::string>();
    if (gia_visto(id)) return {{c, ack(id)}};  // doppio invio: già applicato, si conferma soltanto

    const std::string nome_evento = m.value("evento", std::string());
    if (nome_evento == kNuovaPartita) {
        if (duello) return {{c, reject(id, "la nuova partita si apre dalla plancia della serata")}};
        return su_nuova_partita(c, id, ora);
    }

    const auto tipo = tipo_da_nome(nome_evento);
    if (!tipo) return {{c, reject(id, "evento sconosciuto: \"" + nome_evento + "\"")}};
    if (*tipo == TipoEvento::TimerScaduto) return {{c, reject(id, "TIMER_SCADUTO lo genera solo il server")}};

    Evento e{*tipo};
    e.arg = m.contains("arg") && m["arg"].is_number_integer() ? m["arg"].get<int>() : -1;
    if (*tipo == TipoEvento::PausaGenerale) e.arg = -1;  // kPausaAutomatica la mette solo il sistema
    e.t_ms = ora;
    e.testo = m.contains("testo") && m["testo"].is_string() ? m["testo"].get<std::string>() : std::string();
    if (e.testo.size() > kMassimoTestoRiquadro) {
        return {{c, reject(id, "testo troppo lungo (massimo " + std::to_string(kMassimoTestoRiquadro) + " caratteri)")}};
    }

    Esito esito = Esito::ok();
    std::string da;
    if (duello) {
        const std::string motivo = prepara_evento_duello(e);
        da = stato_duello();
        esito = motivo.empty() ? duello_->applica(e) : Esito::rifiuto(motivo);
    } else {
        da = stato_corrente();
        esito = partita_->applica(e);
    }
    ricorda(id);
    if (!esito) {
        // Il rifiuto cambia solo i dati di debug: si aggiornano le plance con il motivo.
        std::vector<Uscita> out{{c, reject(id, esito.motivo)}};
        ++seq_;
        for (const auto& [altro, r] : client_) {
            if (r == Ruolo::Plancia || r == Ruolo::PlanciaDuello) out.push_back({altro, messaggio_vista("update", r, ora)});
        }
        return out;
    }

    // Prima il registro su disco, poi gli schermi: dopo un crash lo stato è quello già visto.
    if (duello) {
        registro_duelli().aggiungi(e, da);
        brucia_parole();
    } else {
        registro_->aggiungi(e, da);
    }
    std::vector<Uscita> out{{c, ack(id)}};
    auto viste = a_tutti(ora);
    out.insert(out.end(), viste.begin(), viste.end());
    return out;
}

std::vector<Uscita> Regia::su_nuova_partita(IdClient c, const std::string& id, std::int64_t ora) {
    const auto stato = partita_->serata().stato();
    if (stato != Serata::Stato::Lobby && stato != Serata::Stato::Chiusa) {
        return {{c, reject(id, "nuova partita solo nella lobby o a serata chiusa")}};
    }
    if (duello_->duello().stato() == Duello::Stato::ParolaInGioco) {
        return {{c, reject(id, "un duello è in corso: chiudilo dalla plancia del duello")}};
    }
    DatiSerata dati;
    try {
        dati = carica_dati(cartella_dati_);
    } catch (const ErroreDati& e) {
        return {{c, reject(id, std::string("dati non validi, partita non cambiata: ") + e.what())}};
    }
    apri_partita(std::move(dati), /*nuova=*/true);
    ricorda(id);
    std::vector<Uscita> out{{c, ack(id)}};
    auto viste = a_tutti(ora);
    out.insert(out.end(), viste.begin(), viste.end());
    return out;
}

json Regia::vista(Ruolo r) const {
    switch (r) {
        case Ruolo::Pubblico: return a_json(vista_pubblico(*partita_));
        case Ruolo::PubblicoDuello: return a_json(vista_pubblico(*duello_));
        case Ruolo::PlanciaDuello: {
            json v = a_json(vista_plancia(*duello_));
            const bool serata_corre = serata_timer_corre();
            if (serata_corre) {
                // Decisione del 15/12: il "Via" aspetta che la serata sia in pausa.
                json ammessi = json::array();
                for (const auto& a : v["ammessi"]) {
                    if (a["evento"] != "MOSTRA_DOMANDA") ammessi.push_back(a);
                }
                v["ammessi"] = ammessi;
            }
            v["server"] = {
                {"registro", file_duelli_.filename().generic_string()},
                {"avvisi", avvisi_},
                {"pinAttivo", impostazioni_.pin.has_value()},
                {"paroleDisponibili", parole_disponibili().size()},
                {"paroleUsate", usate_.size()},
                {"serataTimerCorre", serata_corre},
            };
            return v;
        }
        case Ruolo::Plancia:
        case Ruolo::Nessuno: break;
    }
    json v = a_json(vista_plancia(*partita_));
    const auto stato = partita_->serata().stato();
    v["server"] = {
        {"registro", registro_->file().filename().generic_string()},
        {"avvisi", avvisi_},
        {"nuovaPartitaAmmessa", (stato == Serata::Stato::Lobby || stato == Serata::Stato::Chiusa) &&
                                    duello_->duello().stato() != Duello::Stato::ParolaInGioco},
        {"pinAttivo", impostazioni_.pin.has_value()},
        {"statoDuello", std::string(duello_->duello().nome_stato())},
    };
    return v;
}

std::string Regia::messaggio_vista(std::string_view tipo, Ruolo r, std::int64_t ora) const {
    return testo({{"tipo", std::string(tipo)}, {"seq", seq_}, {"oraServer", ora}, {"vista", vista(r)}});
}

std::vector<Uscita> Regia::a_tutti(std::int64_t ora) {
    ++seq_;
    std::vector<Uscita> out;
    std::map<Ruolo, std::string> calcolate;  // una vista per ruolo, calcolata una volta sola
    for (const auto& [c, r] : client_) {
        if (r == Ruolo::Nessuno) continue;
        auto it = calcolate.find(r);
        if (it == calcolate.end()) it = calcolate.emplace(r, messaggio_vista("update", r, ora)).first;
        out.push_back({c, it->second});
    }
    return out;
}

bool Regia::gia_visto(const std::string& id) const { return id_visti_.count(id) > 0; }

void Regia::ricorda(const std::string& id) {
    id_recenti_.push_back(id);
    id_visti_.insert(id);
    if (id_recenti_.size() > kIdRicordati) {
        id_visti_.erase(id_recenti_.front());
        id_recenti_.pop_front();
    }
}

std::string Regia::stato_corrente() const {
    const Serata& s = partita_->serata();
    std::string da(Serata::nome(s.stato()));
    if (s.modalita() != nullptr) da += "/" + std::string(s.modalita()->nome_stato());
    return da;
}

std::string Regia::stato_duello() const { return "Duello/" + std::string(duello_->duello().nome_stato()); }

}  // namespace lascossa::server
