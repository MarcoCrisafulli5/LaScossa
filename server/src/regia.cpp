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
constexpr int kVolumeMassimo = 100;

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
    volume_audio_ = impostazioni_.volume_suoni;  // poi lo decide la soundboard, anche dopo una nuova partita
}

void Regia::apri_partita(DatiSerata dati, bool nuova) {
    impostazioni_ = dati.impostazioni;
    avvisi_ = std::move(dati.avvisi);
    // Catalogo dei suoni riletto (così una nuova partita prende i suoni aggiunti); i sottofondi in corso
    // che non ci sono più si dimenticano.
    suoni_ = std::move(dati.suoni);
    regole_ = std::move(dati.regole);
    std::erase_if(sottofondi_, [&](const SottofondoInCorso& s) { return suono(s.nome) == nullptr; });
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

std::vector<Uscita> Regia::disconnesso(IdClient c, std::int64_t ora) {
    const auto it = client_.find(c);
    const bool pubblico = it != client_.end() && (it->second == Ruolo::Pubblico || it->second == Ruolo::PubblicoDuello);
    client_.erase(c);
    audio_sbloccato_.erase(c);
    return pubblico ? alle_soundboard(ora) : std::vector<Uscita>{};
}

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
    if (tipo == "suono") return su_suono(c, m, ora);
    if (tipo == "statoAudio") return su_stato_audio(c, m, ora);
    return {{c, reject(nullptr, "tipo di messaggio sconosciuto: \"" + tipo + "\"")}};
}

std::vector<Uscita> Regia::su_hello(IdClient c, const json& m, std::int64_t ora) {
    const std::string ruolo = m.value("ruolo", std::string());
    Ruolo r = Ruolo::Nessuno;
    if (ruolo == "plancia" || ruolo == "plancia-duello" || ruolo == "plancia-suoni") {
        if (impostazioni_.pin) {
            const auto pin = m.contains("pin") && m["pin"].is_string() ? m["pin"].get<std::string>() : std::string();
            if (pin != *impostazioni_.pin) return {{c, reject(nullptr, "PIN della plancia errato")}};
        }
        r = ruolo == "plancia" ? Ruolo::Plancia : ruolo == "plancia-duello" ? Ruolo::PlanciaDuello : Ruolo::PlanciaSuoni;
    } else if (ruolo == "pubblico") {
        r = Ruolo::Pubblico;
    } else if (ruolo == "pubblico-duello") {
        r = Ruolo::PubblicoDuello;
    } else {
        return {{c, reject(nullptr, "ruolo sconosciuto: usa \"plancia\", \"pubblico\", \"plancia-duello\", "
                                    "\"pubblico-duello\" o \"plancia-suoni\"")}};
    }
    client_[c] = r;
    std::vector<Uscita> out{{c, messaggio_vista("snapshot", r, ora)}};
    if (r == Ruolo::Pubblico || r == Ruolo::PubblicoDuello) {
        // Il pubblico riceve subito il catalogo da precaricare e i sottofondi della sua uscita; la soundboard
        // vede uno schermo in più (con l'audio ancora bloccato finché il browser non lo sblocca).
        audio_sbloccato_[c] = false;
        out.push_back({c, stato_audio(r, ora)});
        auto soundboard = alle_soundboard(ora);
        out.insert(out.end(), soundboard.begin(), soundboard.end());
    }
    return out;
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
    // Il catalogo dei suoni è stato riletto: i pubblici lo ricaricano.
    for (const auto& [altro, r] : client_) {
        if (r == Ruolo::Pubblico || r == Ruolo::PubblicoDuello) out.push_back({altro, stato_audio(r, ora)});
    }
    return out;
}

// ------------------------------------------------------------------ soundboard

const Suono* Regia::suono(const std::string& nome) const {
    const auto it = std::find_if(suoni_.begin(), suoni_.end(), [&](const Suono& s) { return s.nome == nome; });
    return it == suoni_.end() ? nullptr : &*it;
}

std::string Regia::stato_audio(Ruolo r, std::int64_t ora) const {
    const UscitaAudio uscita = r == Ruolo::PubblicoDuello ? UscitaAudio::Duello : UscitaAudio::Serata;
    json catalogo = json::array();
    for (const Suono& s : suoni_) {
        catalogo.push_back({{"nome", s.nome}, {"file", s.file}, {"sottofondo", s.sottofondo}, {"volume", s.volume}});
    }
    json sottofondi = json::array();
    for (const SottofondoInCorso& s : sottofondi_) {
        if (s.uscita == uscita) sottofondi.push_back(s.nome);
    }
    return testo({{"tipo", "audio"},
                  {"azione", "stato"},
                  {"oraServer", ora},
                  {"catalogo", catalogo},
                  {"volume", volume_audio_},
                  {"sfumaturaMs", impostazioni_.sfumatura_suoni_ms},
                  {"sottofondi", sottofondi}});
}

void Regia::ai_pubblici(std::vector<Uscita>& out, const json& m, std::optional<UscitaAudio> solo) const {
    const std::string t = testo(m);
    for (const auto& [c, r] : client_) {
        const bool serata = r == Ruolo::Pubblico;
        const bool duello = r == Ruolo::PubblicoDuello;
        if (!serata && !duello) continue;
        if (solo && (*solo == UscitaAudio::Serata) != serata) continue;
        out.push_back({c, t});
    }
}

std::vector<Uscita> Regia::alle_soundboard(std::int64_t ora) {
    ++seq_;
    std::vector<Uscita> out;
    std::string msg;
    for (const auto& [c, r] : client_) {
        if (r != Ruolo::PlanciaSuoni) continue;
        if (msg.empty()) msg = messaggio_vista("update", r, ora);
        out.push_back({c, msg});
    }
    return out;
}

std::vector<Uscita> Regia::su_suono(IdClient c, const json& m, std::int64_t ora) {
    const json id_json = m.contains("id") ? m["id"] : json(nullptr);
    const auto ruolo = client_.find(c);
    if (ruolo == client_.end() || ruolo->second != Ruolo::PlanciaSuoni) {
        return {{c, reject(id_json, "i suoni li comanda solo la plancia dei suoni")}};
    }
    if (!id_json.is_string() || id_json.get<std::string>().empty()) return {{c, reject(id_json, "comando senza id")}};
    const std::string id = id_json.get<std::string>();
    if (gia_visto(id)) return {{c, ack(id)}};
    ricorda(id);

    const std::string azione = m.value("azione", std::string());
    const std::string nome = m.contains("nome") && m["nome"].is_string() ? m["nome"].get<std::string>() : std::string();
    std::vector<Uscita> out{{c, ack(id)}};
    json audio = {{"tipo", "audio"}, {"azione", azione}, {"oraServer", ora}};

    if (azione == "suona") {
        const Suono* s = suono(nome);
        if (s == nullptr) return {{c, reject(id, "suono sconosciuto: \"" + nome + "\"")}};
        if (s->sottofondo) {
            const bool gia = std::any_of(sottofondi_.begin(), sottofondi_.end(),
                                         [&](const SottofondoInCorso& x) { return x.nome == nome; });
            if (gia) return {{c, reject(id, "\"" + nome + "\" sta già suonando: fermalo prima")}};
            sottofondi_.push_back({nome, uscita_audio_, ora});
        }
        audio["nome"] = nome;
        ai_pubblici(out, audio, uscita_audio_);
    } else if (azione == "ferma") {
        if (suono(nome) == nullptr) return {{c, reject(id, "suono sconosciuto: \"" + nome + "\"")}};
        std::erase_if(sottofondi_, [&](const SottofondoInCorso& x) { return x.nome == nome; });
        audio["nome"] = nome;
        ai_pubblici(out, audio, std::nullopt);  // anche sull'altra uscita, se ci stava suonando
    } else if (azione == "fermaTutto") {
        sottofondi_.clear();
        ai_pubblici(out, audio, std::nullopt);
    } else if (azione == "volume") {
        const bool valido = m.contains("valore") && m["valore"].is_number_integer() && m["valore"].get<int>() >= 0 &&
                            m["valore"].get<int>() <= kVolumeMassimo;
        if (!valido) return {{c, reject(id, "volume: un intero tra 0 e " + std::to_string(kVolumeMassimo))}};
        volume_audio_ = m["valore"].get<int>();
        audio["valore"] = volume_audio_;
        ai_pubblici(out, audio, std::nullopt);
    } else if (azione == "uscita") {
        const std::string u = m.value("uscita", std::string());
        if (u != "serata" && u != "duello") return {{c, reject(id, "uscita: \"serata\" o \"duello\"")}};
        uscita_audio_ = u == "serata" ? UscitaAudio::Serata : UscitaAudio::Duello;
    } else {
        return {{c, reject(id, "azione sconosciuta: \"" + azione + "\"")}};
    }
    auto soundboard = alle_soundboard(ora);
    out.insert(out.end(), soundboard.begin(), soundboard.end());
    return out;
}

// Il pubblico non invia eventi: dice soltanto se il browser gli lascia suonare (deciso il 15/12).
std::vector<Uscita> Regia::su_stato_audio(IdClient c, const json& m, std::int64_t ora) {
    const auto ruolo = client_.find(c);
    if (ruolo == client_.end() || (ruolo->second != Ruolo::Pubblico && ruolo->second != Ruolo::PubblicoDuello)) {
        return {{c, reject(nullptr, "lo stato dell'audio lo manda solo uno schermo del pubblico")}};
    }
    const bool sbloccato = m.contains("sbloccato") && m["sbloccato"].is_boolean() && m["sbloccato"].get<bool>();
    if (audio_sbloccato_[c] == sbloccato) return {};
    audio_sbloccato_[c] = sbloccato;
    return alle_soundboard(ora);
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
                {"regole", regole_},
            };
            return v;
        }
        case Ruolo::PlanciaSuoni: {
            json catalogo = json::array();
            for (const Suono& s : suoni_) {
                catalogo.push_back({{"nome", s.nome},
                                    {"file", s.file},
                                    {"sottofondo", s.sottofondo},
                                    {"gruppo", s.gruppo},
                                    {"volume", s.volume},
                                    {"tasto", s.tasto}});
            }
            json in_corso = json::array();
            for (const SottofondoInCorso& s : sottofondi_) {
                in_corso.push_back({{"nome", s.nome},
                                    {"uscita", s.uscita == UscitaAudio::Serata ? "serata" : "duello"},
                                    {"dalMs", s.dal_ms}});
            }
            // Schermi del pubblico collegati per uscita, e quanti possono suonare (audio sbloccato nel browser).
            int collegati[2] = {0, 0};
            int sbloccati[2] = {0, 0};
            for (const auto& [c, ruolo] : client_) {
                if (ruolo != Ruolo::Pubblico && ruolo != Ruolo::PubblicoDuello) continue;
                const int i = ruolo == Ruolo::Pubblico ? 0 : 1;
                ++collegati[i];
                const auto it = audio_sbloccato_.find(c);
                if (it != audio_sbloccato_.end() && it->second) ++sbloccati[i];
            }
            json avvisi = json::array();  // solo quelli dei suoni: gli altri stanno nelle plance di gioco
            for (const std::string& a : avvisi_) {
                if (a.rfind("suoni.csv", 0) == 0) avvisi.push_back(a);
            }
            return {
                {"catalogo", catalogo},
                {"uscita", uscita_audio_ == UscitaAudio::Serata ? "serata" : "duello"},
                {"volume", volume_audio_},
                {"sfumaturaMs", impostazioni_.sfumatura_suoni_ms},
                {"uscite",
                 {{{"id", "serata"}, {"collegati", collegati[0]}, {"sbloccati", sbloccati[0]}},
                  {{"id", "duello"}, {"collegati", collegati[1]}, {"sbloccati", sbloccati[1]}}}},
                {"inCorso", in_corso},
                {"server", {{"avvisi", avvisi}, {"pinAttivo", impostazioni_.pin.has_value()}}},
            };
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
        {"regole", regole_},  // nell'ordine di IdModalita: la plancia mostra quelle della modalità in corso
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
