#include "dati.hpp"

#include "lascossa/duello.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <fstream>
#include <limits>
#include <map>
#include <optional>
#include <sstream>

#include <nlohmann/json.hpp>

namespace lascossa::server {

namespace {

constexpr std::size_t kMinimoOggettiPerCategoria = 11;  // regole: "più di 10 oggetti per categoria"
constexpr int kMassimoConcorrenti = 20;
constexpr int kMassimaAttesaEsitoMs = 10000;  // oltre 10 s la suspense blocca la plancia troppo a lungo
constexpr int kMassimaComparsaAnnoMs = 5000;  // 4 anni in al massimo 15 s
constexpr int kMassimaComparsaAlternativaMs = 2000;  // 9 alternative in al massimo 16 s
constexpr int kMassimaComparsaAlternativaTrielloMs = 3000;  // 4 alternative in al massimo 9 s
constexpr int kMassimaComparsaParolaMs = 3000;  // la seconda parola della Ghigliottina al massimo 3 s dopo la prima
constexpr int kMassimaLetturaIndizioMs = 10000;  // ESA: 3 indizi in al massimo 30 s
constexpr int kMassimoSecondi = 600;           // limite per i tempi in secondi della config
constexpr int kMassimiAvviiPerDomanda = 10;    // Centos: avvii dei 5 s sulla stessa domanda
// Centos: una manche di 100 s a 5 s per concorrente ne consuma circa 20; sotto questa soglia si avvisa.
constexpr std::size_t kDomandeCentosConsigliate = 20;
constexpr std::size_t kCoppieGhigliottina = 5;  // regole: "5 volte"; con un numero diverso si avvisa
constexpr int kVolumeMassimo = 100;            // volumi dei suoni in percentuale
constexpr int kMassimaSfumaturaMs = 10000;     // un sottofondo sfuma al massimo in 10 s
constexpr int kMassimoRitardoMs = 5000;        // Centos e Duelli: timer che partono dopo la domanda o la definizione

// Legge sezione.chiave in secondi interi (1..kMassimoSecondi) e lo restituisce in ms; se manca, `ms`.
void secondi(const nlohmann::json& j, const char* sezione, const char* chiave, int& ms) {
    if (!j.contains(sezione) || !j[sezione].is_object() || !j[sezione].contains(chiave)) return;
    const auto& v = j[sezione][chiave];
    if (!v.is_number_integer() || v.get<int>() < 1 || v.get<int>() > kMassimoSecondi) {
        throw ErroreDati(std::string("config.json: ") + sezione + "." + chiave + " deve essere un intero tra 1 e " +
                         std::to_string(kMassimoSecondi) + " (secondi)");
    }
    ms = v.get<int>() * 1000;
}

// Legge sezione.chiave in millisecondi interi (0..massimo); se manca, `ms` resta com'è.
void millisecondi(const nlohmann::json& j, const char* sezione, const char* chiave, int massimo, int& ms) {
    if (!j.contains(sezione) || !j[sezione].is_object() || !j[sezione].contains(chiave)) return;
    const auto& v = j[sezione][chiave];
    if (!v.is_number_integer() || v.get<int>() < 0 || v.get<int>() > massimo) {
        throw ErroreDati(std::string("config.json: ") + sezione + "." + chiave + " deve essere un intero tra 0 e " +
                         std::to_string(massimo));
    }
    ms = v.get<int>();
}

// Un anno valido: solo cifre, al massimo 4, con un "-" davanti per gli anni avanti Cristo.
std::optional<int> anno(const std::string& s) {
    const std::size_t inizio = !s.empty() && s[0] == '-' ? 1 : 0;
    const std::size_t cifre = s.size() - inizio;
    if (cifre == 0 || cifre > 4) return std::nullopt;
    int n = 0;
    for (std::size_t i = inizio; i < s.size(); ++i) {
        if (s[i] < '0' || s[i] > '9') return std::nullopt;
        n = n * 10 + (s[i] - '0');
    }
    return inizio == 1 ? -n : n;
}

// Un intero non negativo di al massimo 3 cifre (i volumi in percentuale).
std::optional<int> intero(const std::string& s) {
    if (s.empty() || s.size() > 3) return std::nullopt;
    int n = 0;
    for (const char c : s) {
        if (c < '0' || c > '9') return std::nullopt;
        n = n * 10 + (c - '0');
    }
    return n;
}

std::string minuscolo(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

std::string posizione(std::string_view file, std::size_t riga) {
    return std::string(file) + " riga " + std::to_string(riga) + ": ";
}

}  // namespace

std::string leggi_file(const std::filesystem::path& p) {
    std::ifstream in(p, std::ios::binary);
    if (!in) {
        throw ErroreDati("impossibile aprire " + p.generic_string());
    }
    std::ostringstream s;
    s << in.rdbuf();
    return s.str();
}

void leggi_config(std::string_view testo, Configurazione& cfg, Impostazioni& imp) {
    nlohmann::json j;
    try {
        j = nlohmann::json::parse(testo);
    } catch (const nlohmann::json::parse_error& e) {
        throw ErroreDati(std::string("config.json: JSON non valido (") + e.what() + ")");
    }
    if (!j.is_object()) throw ErroreDati("config.json: deve essere un oggetto JSON");

    if (j.contains("concorrenti")) {
        const auto& c = j["concorrenti"];
        if (!c.is_object() || !c.contains("numero") || !c["numero"].is_number_integer()) {
            throw ErroreDati("config.json: concorrenti.numero deve essere un numero intero");
        }
        const int n = c["numero"].get<int>();
        if (n < 1 || n > kMassimoConcorrenti) {
            throw ErroreDati("config.json: concorrenti.numero deve essere tra 1 e " + std::to_string(kMassimoConcorrenti));
        }
        cfg.numero_concorrenti = n;
    }
    millisecondi(j, "estas", "attesaEsitoMs", kMassimaAttesaEsitoMs, cfg.estas.attesa_esito_ms);
    millisecondi(j, "date", "attesaEsitoMs", kMassimaAttesaEsitoMs, cfg.date.attesa_esito_ms);
    millisecondi(j, "date", "comparsaAnnoMs", kMassimaComparsaAnnoMs, cfg.date.comparsa_anno_ms);
    millisecondi(j, "lascossa", "attesaEsitoMs", kMassimaAttesaEsitoMs, cfg.lascossa.attesa_esito_ms);
    millisecondi(j, "lascossa", "comparsaAlternativaMs", kMassimaComparsaAlternativaMs,
                 cfg.lascossa.comparsa_alternativa_ms);
    millisecondi(j, "triello", "attesaEsitoMs", kMassimaAttesaEsitoMs, cfg.triello.attesa_esito_ms);
    millisecondi(j, "triello", "comparsaAlternativaMs", kMassimaComparsaAlternativaTrielloMs,
                 cfg.triello.comparsa_alternativa_ms);
    millisecondi(j, "esa", "letturaIndizioMs", kMassimaLetturaIndizioMs, cfg.esa.lettura_indizio_ms);
    secondi(j, "esa", "timerRispostaSec", cfg.esa.timer_risposta_ms);
    secondi(j, "ghigliottina", "timerSec", cfg.ghigliottina.timer_ms);
    millisecondi(j, "ghigliottina", "attesaEsitoMs", kMassimaAttesaEsitoMs, cfg.ghigliottina.attesa_esito_ms);
    millisecondi(j, "ghigliottina", "comparsaParolaMs", kMassimaComparsaParolaMs, cfg.ghigliottina.comparsa_parola_ms);
    secondi(j, "duelli", "timerSec", cfg.duelli.orologio_ms);
    secondi(j, "duelli", "secondaLetteraSec", cfg.duelli.seconda_lettera_ms);
    secondi(j, "duelli", "lettereOgniSec", cfg.duelli.lettera_ms);
    millisecondi(j, "duelli", "cambioParolaMs", kMassimaAttesaEsitoMs, cfg.duelli.cambio_parola_ms);
    millisecondi(j, "duelli", "ritardoTimerMs", kMassimoRitardoMs, cfg.duelli.ritardo_ms);
    millisecondi(j, "centos", "ritardoAvvioMs", kMassimoRitardoMs, cfg.centos.ritardo_ms);
    secondi(j, "centos", "durataSec", cfg.centos.manche_ms);
    secondi(j, "centos", "tentativoSec", cfg.centos.tentativo_ms);
    if (j.contains("centos") && j["centos"].is_object() && j["centos"].contains("avviiPerDomanda")) {
        const auto& a = j["centos"]["avviiPerDomanda"];
        if (!a.is_number_integer() || a.get<int>() < 1 || a.get<int>() > kMassimiAvviiPerDomanda) {
            throw ErroreDati("config.json: centos.avviiPerDomanda deve essere un intero tra 1 e " +
                             std::to_string(kMassimiAvviiPerDomanda));
        }
        cfg.centos.avvii_per_domanda = a.get<int>();
    }
    if (j.contains("suoni") && j["suoni"].is_object() && j["suoni"].contains("volume")) {
        const auto& v = j["suoni"]["volume"];
        if (!v.is_number_integer() || v.get<int>() < 0 || v.get<int>() > kVolumeMassimo) {
            throw ErroreDati("config.json: suoni.volume deve essere un intero tra 0 e " + std::to_string(kVolumeMassimo));
        }
        imp.volume_suoni = v.get<int>();
    }
    millisecondi(j, "suoni", "sfumaturaMs", kMassimaSfumaturaMs, imp.sfumatura_suoni_ms);
    if (j.contains("plancia") && j["plancia"].contains("pin")) {
        const auto& pin = j["plancia"]["pin"];
        if (pin.is_null()) {
            imp.pin.reset();
        } else if (pin.is_string() && !pin.get<std::string>().empty()) {
            imp.pin = pin.get<std::string>();
        } else {
            throw ErroreDati("config.json: plancia.pin deve essere null o una stringa non vuota");
        }
    }
}

std::vector<CategoriaEstas> leggi_estas(const TabellaCsv& t, std::string_view nome_file,
                                        std::vector<std::string>& avvisi) {
    const std::size_t c_cat = t.colonna("categoria", nome_file);
    const std::size_t c_ogg = t.colonna("oggetto", nome_file);
    const std::size_t c_app = t.colonna("appartiene", nome_file);

    std::vector<CategoriaEstas> categorie;
    std::map<std::string, std::size_t> indice;  // nome categoria -> posizione
    for (const RigaCsv& r : t.righe) {
        const auto campo = [&](std::size_t c) { return c < r.campi.size() ? r.campi[c] : std::string(); };
        const std::string cat = campo(c_cat);
        const std::string ogg = campo(c_ogg);
        const std::string app = minuscolo(campo(c_app));
        if (cat.empty()) throw ErroreDati(posizione(nome_file, r.numero) + "categoria vuota");
        if (ogg.empty()) throw ErroreDati(posizione(nome_file, r.numero) + "oggetto vuoto");

        bool appartiene = false;
        if (app == "si" || app == "s\xC3\xAC" || app == "s\xC3\x8C") {  // si, sì, sÌ
            appartiene = true;
        } else if (app == "no") {
            appartiene = false;
        } else {
            throw ErroreDati(posizione(nome_file, r.numero) + "appartiene deve essere si o no, trovato \"" +
                             campo(c_app) + "\"");
        }

        auto [it, nuova] = indice.try_emplace(cat, categorie.size());
        if (nuova) categorie.push_back({cat, {}});
        auto& oggetti = categorie[it->second].oggetti;
        if (std::any_of(oggetti.begin(), oggetti.end(), [&](const OggettoEstas& o) { return o.nome == ogg; })) {
            avvisi.push_back(posizione(nome_file, r.numero) + "\"" + ogg + "\" ripetuto nella categoria \"" + cat + "\"");
        }
        oggetti.push_back({ogg, appartiene});
    }
    for (const CategoriaEstas& c : categorie) {
        if (c.oggetti.size() < kMinimoOggettiPerCategoria) {
            avvisi.push_back(std::string(nome_file) + ": la categoria \"" + c.nome + "\" ha " +
                             std::to_string(c.oggetti.size()) + " oggetti (le regole ne chiedono più di 10)");
        }
    }
    return categorie;
}

std::vector<FraseEsa> leggi_esa(const TabellaCsv& t, std::string_view nome_file, std::vector<std::string>& avvisi) {
    const std::array<std::size_t, kIndiziEsa> c_ind = {
        t.colonna("indizio1", nome_file), t.colonna("indizio2", nome_file), t.colonna("indizio3", nome_file)};
    const std::size_t c_sol = t.colonna("soluzione", nome_file);
    // La definizione è facoltativa, anche come colonna (30/12): senza, il riquadro resta vuoto fino alla frase.
    const auto it = std::find(t.intestazione.begin(), t.intestazione.end(), "definizione");
    const std::size_t c_def = it != t.intestazione.end() ? static_cast<std::size_t>(it - t.intestazione.begin())
                                                         : std::numeric_limits<std::size_t>::max();

    std::vector<FraseEsa> frasi;
    for (const RigaCsv& r : t.righe) {
        const auto campo = [&](std::size_t c) { return c < r.campi.size() ? r.campi[c] : std::string(); };
        FraseEsa f;
        for (std::size_t i = 0; i < kIndiziEsa; ++i) {
            f.indizi[i] = campo(c_ind[i]);
            if (f.indizi[i].empty()) {
                throw ErroreDati(posizione(nome_file, r.numero) + "indizio" + std::to_string(i + 1) + " vuoto");
            }
        }
        f.soluzione = campo(c_sol);
        if (f.soluzione.empty()) throw ErroreDati(posizione(nome_file, r.numero) + "soluzione vuota");
        f.definizione = campo(c_def);
        if (std::any_of(frasi.begin(), frasi.end(), [&](const FraseEsa& x) { return x.soluzione == f.soluzione; })) {
            avvisi.push_back(posizione(nome_file, r.numero) + "frase \"" + f.soluzione + "\" ripetuta");
        }
        frasi.push_back(std::move(f));
    }
    return frasi;
}

std::vector<RoundDate> leggi_date(const TabellaCsv& t, std::string_view nome_file, std::vector<std::string>& avvisi) {
    const std::array<std::size_t, kAnniDate> c_anni = {t.colonna("anno1", nome_file), t.colonna("anno2", nome_file),
                                                        t.colonna("anno3", nome_file), t.colonna("anno4", nome_file)};
    const std::size_t c_dom = t.colonna("domanda", nome_file);
    const std::size_t c_cor = t.colonna("anno_corretto", nome_file);

    std::vector<RoundDate> round;
    std::vector<std::size_t> riga_round;  // riga in cui compare per la prima volta ogni round
    for (const RigaCsv& r : t.righe) {
        const auto campo = [&](std::size_t c) { return c < r.campi.size() ? r.campi[c] : std::string(); };
        const std::string pos = posizione(nome_file, r.numero);

        std::array<std::string, kAnniDate> anni;
        std::array<int, kAnniDate> valori{};
        for (std::size_t i = 0; i < kAnniDate; ++i) {
            anni[i] = campo(c_anni[i]);
            const auto a = anno(anni[i]);
            if (!a) {
                throw ErroreDati(pos + "anno" + std::to_string(i + 1) + " deve essere un anno (es. 1968), trovato \"" +
                                 anni[i] + "\"");
            }
            valori[i] = *a;
            for (std::size_t k = 0; k < i; ++k) {
                if (valori[k] == valori[i]) throw ErroreDati(pos + "l'anno " + anni[i] + " compare due volte");
            }
        }
        const std::string testo = campo(c_dom);
        if (testo.empty()) throw ErroreDati(pos + "domanda vuota");
        const auto corretto = anno(campo(c_cor));
        const auto it_cor = corretto ? std::find(valori.begin(), valori.end(), *corretto) : valori.end();
        if (it_cor == valori.end()) {
            throw ErroreDati(pos + "anno_corretto \"" + campo(c_cor) + "\" non è uno dei 4 anni della riga");
        }
        const int indice = static_cast<int>(it_cor - valori.begin());

        // Stessi anni nello stesso ordine = stesso round. Stessi anni in un altro ordine è quasi certamente
        // un errore di battitura: si ferma l'avvio invece di creare un secondo round.
        auto stessi = [&](const RoundDate& x) { return x.anni == anni; };
        auto it = std::find_if(round.begin(), round.end(), stessi);
        if (it == round.end()) {
            std::array<int, kAnniDate> ordinati = valori;
            std::sort(ordinati.begin(), ordinati.end());
            for (std::size_t k = 0; k < round.size(); ++k) {
                std::array<int, kAnniDate> altri{};
                for (std::size_t i = 0; i < kAnniDate; ++i) altri[i] = *anno(round[k].anni[i]);
                std::sort(altri.begin(), altri.end());
                if (altri == ordinati) {
                    throw ErroreDati(pos + "gli anni sono quelli del round di riga " + std::to_string(riga_round[k]) +
                                     " ma in un altro ordine: scrivili nello stesso ordine");
                }
            }
            round.push_back({anni, {}});
            riga_round.push_back(r.numero);
            it = round.end() - 1;
        }
        if (std::any_of(it->domande.begin(), it->domande.end(), [&](const DomandaDate& d) { return d.testo == testo; })) {
            avvisi.push_back(pos + "domanda \"" + testo + "\" ripetuta nel round " + nome_round(*it));
        }
        it->domande.push_back({testo, indice});
    }
    return round;
}

std::vector<RoundScossa> leggi_lascossa(const TabellaCsv& t, std::string_view nome_file,
                                        std::vector<std::string>& avvisi) {
    const std::size_t c_dom = t.colonna("domanda", nome_file);
    std::array<std::size_t, kAlternativeScossa> c_alt{};
    for (std::size_t i = 0; i < kAlternativeScossa; ++i) {
        c_alt[i] = t.colonna("alt" + std::to_string(i + 1), nome_file);
    }
    const std::size_t c_sba = t.colonna("sbagliata", nome_file);

    std::vector<RoundScossa> round;
    for (const RigaCsv& r : t.righe) {
        const auto campo = [&](std::size_t c) { return c < r.campi.size() ? r.campi[c] : std::string(); };
        const std::string pos = posizione(nome_file, r.numero);
        RoundScossa x;
        x.domanda = campo(c_dom);
        if (x.domanda.empty()) throw ErroreDati(pos + "domanda vuota");
        for (std::size_t i = 0; i < kAlternativeScossa; ++i) {
            x.alternative[i] = campo(c_alt[i]);
            if (x.alternative[i].empty()) throw ErroreDati(pos + "alt" + std::to_string(i + 1) + " vuota");
            for (std::size_t k = 0; k < i; ++k) {
                if (minuscolo(x.alternative[k]) == minuscolo(x.alternative[i])) {
                    throw ErroreDati(pos + "l'alternativa \"" + x.alternative[i] + "\" compare due volte (alt" +
                                     std::to_string(k + 1) + " e alt" + std::to_string(i + 1) + ")");
                }
            }
        }
        const std::string sbagliata = campo(c_sba);
        if (sbagliata.size() != 1 || sbagliata[0] < '1' || sbagliata[0] > '9') {
            throw ErroreDati(pos + "sbagliata deve essere un numero tra 1 e 9, trovato \"" + sbagliata + "\"");
        }
        x.scossa = sbagliata[0] - '1';
        if (std::any_of(round.begin(), round.end(), [&](const RoundScossa& y) { return y.domanda == x.domanda; })) {
            avvisi.push_back(pos + "domanda \"" + x.domanda + "\" ripetuta");
        }
        round.push_back(std::move(x));
    }
    return round;
}

std::vector<MateriaTriello> leggi_triello(const TabellaCsv& t, std::string_view nome_file,
                                         std::vector<std::string>& avvisi) {
    static constexpr std::array<const char*, kAlternativeTriello> kLettere = {"a", "b", "c", "d"};
    const std::size_t c_mat = t.colonna("materia", nome_file);
    const std::size_t c_dom = t.colonna("domanda", nome_file);
    std::array<std::size_t, kAlternativeTriello> c_alt{};
    for (std::size_t i = 0; i < kAlternativeTriello; ++i) c_alt[i] = t.colonna(kLettere[i], nome_file);
    const std::size_t c_cor = t.colonna("corretta", nome_file);
    const std::size_t c_val = t.colonna("valore", nome_file);

    std::vector<MateriaTriello> materie;
    std::map<std::string, std::size_t> indice;  // nome materia -> posizione
    for (const RigaCsv& r : t.righe) {
        const auto campo = [&](std::size_t c) { return c < r.campi.size() ? r.campi[c] : std::string(); };
        const std::string pos = posizione(nome_file, r.numero);
        const std::string materia = campo(c_mat);
        if (materia.empty()) throw ErroreDati(pos + "materia vuota");
        DomandaTriello q;
        q.testo = campo(c_dom);
        if (q.testo.empty()) throw ErroreDati(pos + "domanda vuota");
        for (std::size_t i = 0; i < kAlternativeTriello; ++i) {
            q.alternative[i] = campo(c_alt[i]);
            if (q.alternative[i].empty()) throw ErroreDati(pos + "alternativa " + kLettere[i] + " vuota");
            for (std::size_t k = 0; k < i; ++k) {
                if (minuscolo(q.alternative[k]) == minuscolo(q.alternative[i])) {
                    throw ErroreDati(pos + "l'alternativa \"" + q.alternative[i] + "\" compare due volte (" +
                                     kLettere[k] + " e " + kLettere[i] + ")");
                }
            }
        }
        const std::string corretta = minuscolo(campo(c_cor));
        if (corretta.size() != 1 || corretta[0] < 'a' || corretta[0] > 'd') {
            throw ErroreDati(pos + "corretta deve essere una lettera tra a e d, trovato \"" + campo(c_cor) + "\"");
        }
        q.corretta = corretta[0] - 'a';
        // Valore: un intero positivo (i punti) oppure SCOSSA.
        const std::string valore = campo(c_val);
        if (minuscolo(valore) == "scossa") {
            q.valore = {true, 0};
        } else {
            const bool cifre = !valore.empty() && valore.size() <= 7 &&
                               std::all_of(valore.begin(), valore.end(), [](char c) { return c >= '0' && c <= '9'; });
            if (!cifre || std::stoi(valore) <= 0) {
                throw ErroreDati(pos + "valore deve essere un numero intero positivo o SCOSSA, trovato \"" + valore +
                                 "\"");
            }
            q.valore = {false, std::stoi(valore)};
        }

        auto [it, nuova] = indice.try_emplace(materia, materie.size());
        if (nuova) materie.push_back({materia, {}});
        MateriaTriello& m = materie[it->second];
        if (std::any_of(m.domande.begin(), m.domande.end(), [&](const DomandaTriello& x) { return x.testo == q.testo; })) {
            avvisi.push_back(pos + "domanda \"" + q.testo + "\" ripetuta nella materia " + materia);
        }
        m.domande.push_back(std::move(q));
    }
    return materie;
}

std::vector<DomandaCentos> leggi_centos(const TabellaCsv& t, std::string_view nome_file,
                                        std::vector<std::string>& avvisi) {
    const std::size_t c_dom = t.colonna("domanda", nome_file);
    // La risposta è facoltativa: può mancare la colonna o il singolo valore. Senza colonna l'indice
    // è oltre la fine della riga, e campo() restituisce una stringa vuota.
    const auto it = std::find(t.intestazione.begin(), t.intestazione.end(), "risposta");
    const std::size_t c_ris = it != t.intestazione.end() ? static_cast<std::size_t>(it - t.intestazione.begin())
                                                         : std::numeric_limits<std::size_t>::max();

    std::vector<DomandaCentos> domande;
    for (const RigaCsv& r : t.righe) {
        const auto campo = [&](std::size_t c) { return c < r.campi.size() ? r.campi[c] : std::string(); };
        DomandaCentos q;
        q.testo = campo(c_dom);
        if (q.testo.empty()) throw ErroreDati(posizione(nome_file, r.numero) + "domanda vuota");
        q.risposta = campo(c_ris);
        if (std::any_of(domande.begin(), domande.end(), [&](const DomandaCentos& x) { return x.testo == q.testo; })) {
            avvisi.push_back(posizione(nome_file, r.numero) + "domanda \"" + q.testo + "\" ripetuta");
        }
        domande.push_back(std::move(q));
    }
    if (!domande.empty() && domande.size() < kDomandeCentosConsigliate) {
        avvisi.push_back(std::string(nome_file) + ": " + std::to_string(domande.size()) +
                         " domande; una manche ne consuma circa " + std::to_string(kDomandeCentosConsigliate));
    }
    return domande;
}

std::vector<RoundGhigliottina> leggi_ghigliottina(const TabellaCsv& t, std::string_view nome_file,
                                                  std::vector<std::string>& avvisi) {
    const std::size_t c_round = t.colonna("round", nome_file);
    const std::size_t c_a = t.colonna("parola_a", nome_file);
    const std::size_t c_b = t.colonna("parola_b", nome_file);
    const std::size_t c_cor = t.colonna("corretta", nome_file);
    const std::size_t c_fin = t.colonna("soluzione_finale", nome_file);

    std::vector<RoundGhigliottina> round;
    std::map<std::string, std::size_t> indice;  // nome del round -> posizione
    for (const RigaCsv& r : t.righe) {
        const auto campo = [&](std::size_t c) { return c < r.campi.size() ? r.campi[c] : std::string(); };
        const std::string pos = posizione(nome_file, r.numero);
        const std::string nome = campo(c_round);
        if (nome.empty()) throw ErroreDati(pos + "round vuoto");
        CoppiaGhigliottina c;
        c.parole = {campo(c_a), campo(c_b)};
        if (c.parole[0].empty()) throw ErroreDati(pos + "parola_a vuota");
        if (c.parole[1].empty()) throw ErroreDati(pos + "parola_b vuota");
        if (minuscolo(c.parole[0]) == minuscolo(c.parole[1])) {
            throw ErroreDati(pos + "parola_a e parola_b sono la stessa parola (\"" + c.parole[0] + "\")");
        }
        const std::string corretta = minuscolo(campo(c_cor));
        if (corretta != "a" && corretta != "b") {
            throw ErroreDati(pos + "corretta deve essere a oppure b, trovato \"" + campo(c_cor) + "\"");
        }
        c.corretta = corretta == "a" ? 0 : 1;
        const std::string finale = campo(c_fin);
        if (finale.empty()) throw ErroreDati(pos + "soluzione_finale vuota");

        auto [it, nuovo] = indice.try_emplace(nome, round.size());
        if (nuovo) round.push_back({nome, {}, finale});
        RoundGhigliottina& g = round[it->second];
        if (g.parola_finale != finale) {
            throw ErroreDati(pos + "soluzione_finale \"" + finale + "\" diversa da quella delle righe precedenti del round " +
                             nome + " (\"" + g.parola_finale + "\")");
        }
        g.coppie.push_back(std::move(c));
    }
    for (const RoundGhigliottina& g : round) {
        if (g.coppie.size() != kCoppieGhigliottina) {
            avvisi.push_back(std::string(nome_file) + ": il round " + g.nome + " ha " + std::to_string(g.coppie.size()) +
                             " coppie (di solito " + std::to_string(kCoppieGhigliottina) + ")");
        }
    }
    return round;
}

std::vector<ParolaDuello> leggi_duelli(const TabellaCsv& t, std::string_view nome_file,
                                       std::vector<std::string>& avvisi) {
    const std::size_t c_par = t.colonna("parola", nome_file);
    const std::size_t c_def = t.colonna("definizione", nome_file);

    std::vector<ParolaDuello> parole;
    for (const RigaCsv& r : t.righe) {
        const auto campo = [&](std::size_t c) { return c < r.campi.size() ? r.campi[c] : std::string(); };
        const std::string pos = posizione(nome_file, r.numero);
        ParolaDuello p{campo(c_par), campo(c_def)};
        if (p.parola.empty()) throw ErroreDati(pos + "parola vuota");
        if (p.definizione.empty()) throw ErroreDati(pos + "definizione vuota");
        const auto caratteri = caratteri_utf8(p.parola);
        const auto lettere = std::count_if(caratteri.begin(), caratteri.end(), [](const std::string& c) { return da_indovinare(c); });
        if (lettere == 0) throw ErroreDati(pos + "la parola \"" + p.parola + "\" non ha lettere da indovinare");
        if (std::any_of(parole.begin(), parole.end(), [&](const ParolaDuello& x) { return minuscolo(x.parola) == minuscolo(p.parola); })) {
            avvisi.push_back(pos + "parola \"" + p.parola + "\" ripetuta: tenuta solo la prima");
            continue;
        }
        parole.push_back(std::move(p));
    }
    return parole;
}

std::vector<Concorrente> leggi_concorrenti(const TabellaCsv& t, std::string_view nome_file,
                                           std::vector<std::string>& avvisi) {
    const std::size_t c_nome = t.colonna("nome", nome_file);
    const auto c_foto = std::find(t.intestazione.begin(), t.intestazione.end(), "foto");
    const std::size_t c_foto_i = static_cast<std::size_t>(c_foto - t.intestazione.begin());

    std::vector<Concorrente> concorrenti;
    for (const RigaCsv& r : t.righe) {
        const auto campo = [&](std::size_t c) { return c < r.campi.size() ? r.campi[c] : std::string(); };
        Concorrente c{campo(c_nome), c_foto != t.intestazione.end() ? campo(c_foto_i) : std::string()};
        if (c.nome.empty()) throw ErroreDati(posizione(nome_file, r.numero) + "nome vuoto");
        if (std::any_of(concorrenti.begin(), concorrenti.end(), [&](const Concorrente& x) { return x.nome == c.nome; })) {
            avvisi.push_back(posizione(nome_file, r.numero) + "concorrente \"" + c.nome + "\" ripetuto");
        }
        concorrenti.push_back(std::move(c));
    }
    return concorrenti;
}

std::vector<Suono> leggi_suoni(const TabellaCsv& t, std::string_view nome_file, std::vector<std::string>& avvisi) {
    const std::size_t c_nome = t.colonna("nome", nome_file);
    const std::size_t c_file = t.colonna("file", nome_file);
    const auto facoltativa = [&](std::string_view nome) -> std::optional<std::size_t> {
        const auto it = std::find(t.intestazione.begin(), t.intestazione.end(), nome);
        if (it == t.intestazione.end()) return std::nullopt;
        return static_cast<std::size_t>(it - t.intestazione.begin());
    };
    const auto c_tipo = facoltativa("tipo");
    const auto c_gruppo = facoltativa("gruppo");
    const auto c_volume = facoltativa("volume");
    const auto c_tasto = facoltativa("tasto");

    std::vector<Suono> suoni;
    for (const RigaCsv& r : t.righe) {
        const auto campo = [&](std::optional<std::size_t> c) {
            return c && *c < r.campi.size() ? r.campi[*c] : std::string();
        };
        Suono s;
        s.nome = campo(c_nome);
        s.file = campo(c_file);
        if (s.nome.empty()) throw ErroreDati(posizione(nome_file, r.numero) + "nome vuoto");
        if (s.file.empty()) throw ErroreDati(posizione(nome_file, r.numero) + "file vuoto per \"" + s.nome + "\"");

        const std::string tipo = minuscolo(campo(c_tipo));
        if (tipo == "sottofondo") {
            s.sottofondo = true;
        } else if (!tipo.empty() && tipo != "effetto") {
            throw ErroreDati(posizione(nome_file, r.numero) + "tipo \"" + campo(c_tipo) +
                             "\" non valido: usa effetto o sottofondo");
        }

        s.gruppo = campo(c_gruppo);
        if (s.gruppo.empty()) s.gruppo = "Suoni";

        if (const std::string v = campo(c_volume); !v.empty()) {
            const auto n = intero(v);
            if (!n || *n < 0 || *n > kVolumeMassimo) {
                throw ErroreDati(posizione(nome_file, r.numero) + "volume \"" + v + "\" non valido: un intero tra 0 e " +
                                 std::to_string(kVolumeMassimo));
            }
            s.volume = *n;
        }

        if (const std::string k = minuscolo(campo(c_tasto)); !k.empty()) {
            const bool valido = k.size() == 1 && std::isalnum(static_cast<unsigned char>(k[0])) != 0;
            if (!valido) {
                throw ErroreDati(posizione(nome_file, r.numero) + "tasto \"" + k + "\" non valido: una lettera o una cifra");
            }
            if (std::any_of(suoni.begin(), suoni.end(), [&](const Suono& x) { return x.tasto == k; })) {
                avvisi.push_back(posizione(nome_file, r.numero) + "tasto \"" + k + "\" già usato: \"" + s.nome +
                                 "\" resta senza scorciatoia");
            } else {
                s.tasto = k;
            }
        }

        if (std::any_of(suoni.begin(), suoni.end(), [&](const Suono& x) { return x.nome == s.nome; })) {
            avvisi.push_back(posizione(nome_file, r.numero) + "suono \"" + s.nome + "\" ripetuto: scartato");
            continue;
        }
        suoni.push_back(std::move(s));
    }
    return suoni;
}

std::vector<std::string> leggi_parole_usate(const std::filesystem::path& file) {
    std::vector<std::string> parole;
    if (!std::filesystem::exists(file)) return parole;
    std::string testo = leggi_file(file);
    if (testo.rfind("\xEF\xBB\xBF", 0) == 0) testo.erase(0, 3);  // BOM di Excel
    std::istringstream in(testo);
    for (std::string riga; std::getline(in, riga);) {
        std::string parola = riga.substr(0, riga.find(';'));
        const auto spazio = [](unsigned char c) { return std::isspace(c) != 0; };
        parola.erase(parola.begin(), std::find_if_not(parola.begin(), parola.end(), spazio));
        parola.erase(std::find_if_not(parola.rbegin(), parola.rend(), spazio).base(), parola.end());
        if (parola.size() >= 2 && parola.front() == '"' && parola.back() == '"') parola = parola.substr(1, parola.size() - 2);
        if (parola.empty() || minuscolo(parola) == "parola") continue;
        parole.push_back(std::move(parola));
    }
    return parole;
}

void aggiungi_parola_usata(const std::filesystem::path& file, const std::string& parola, std::string_view data) {
    std::filesystem::create_directories(file.parent_path());
    const bool nuovo = !std::filesystem::exists(file) || std::filesystem::file_size(file) == 0;
    std::ofstream out(file, std::ios::binary | std::ios::app);
    if (!out) throw ErroreDati("impossibile scrivere " + file.generic_string());
    if (nuovo) out << "parola;data\n";
    out << parola << ';' << data << '\n';
    out.flush();
    if (!out) throw ErroreDati("scrittura fallita: " + file.generic_string());
}

std::string_view chiave_modalita(IdModalita m) {
    switch (m) {
        case IdModalita::Estas: return "estas";
        case IdModalita::Esa: return "esa";
        case IdModalita::Date: return "date";
        case IdModalita::LaScossa: return "lascossa";
        case IdModalita::Triello: return "triello";
        case IdModalita::Centos: return "centos";
        case IdModalita::Ghigliottina: return "ghigliottina";
        case IdModalita::Duelli: return "duelli";
    }
    return "?";
}

std::vector<std::string> leggi_regole(std::string_view testo, std::vector<std::string>& avvisi) {
    std::vector<std::string> regole(kTutteLeModalita.size());
    std::string* corrente = nullptr;  // nullptr: prima della prima sezione o in una sezione sconosciuta
    const auto chiudi = [](std::string* s) {
        if (s == nullptr) return;
        const auto inizio = s->find_first_not_of(" \t\r\n");
        if (inizio == std::string::npos) {
            s->clear();
            return;
        }
        const auto fine = s->find_last_not_of(" \t\r\n");
        *s = s->substr(inizio, fine - inizio + 1);
    };
    std::size_t pos = 0;
    while (pos <= testo.size()) {
        auto a_capo = testo.find('\n', pos);
        if (a_capo == std::string_view::npos) a_capo = testo.size();
        std::string_view riga = testo.substr(pos, a_capo - pos);
        if (!riga.empty() && riga.back() == '\r') riga.remove_suffix(1);
        pos = a_capo + 1;
        if (riga.rfind("## ", 0) == 0) {
            chiudi(corrente);
            corrente = nullptr;
            std::string chiave(riga.substr(3));
            while (!chiave.empty() && (chiave.back() == ' ' || chiave.back() == '\t')) chiave.pop_back();
            for (char& c : chiave) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            for (IdModalita m : kTutteLeModalita) {
                if (chiave_modalita(m) == chiave) corrente = &regole[static_cast<std::size_t>(m)];
            }
            if (corrente == nullptr) {
                avvisi.push_back("regole.md: sezione \"" + chiave +
                                 "\" sconosciuta (valide: estas, esa, date, lascossa, triello, centos, "
                                 "ghigliottina, duelli)");
            } else if (!corrente->empty()) {
                avvisi.push_back("regole.md: sezione \"" + chiave + "\" ripetuta, conta l'ultima");
                corrente->clear();
            }
            continue;
        }
        if (corrente != nullptr) {
            corrente->append(riga);
            corrente->push_back('\n');
        }
    }
    chiudi(corrente);
    return regole;
}

DatiSerata carica_dati(const std::filesystem::path& cartella) {
    DatiSerata d;
    const auto config = cartella / "config.json";
    if (!std::filesystem::exists(config)) {
        throw ErroreDati("manca " + config.generic_string());
    }
    leggi_config(leggi_file(config), d.configurazione, d.impostazioni);

    const auto estas = cartella / "contenuti" / "mod1_estas.csv";
    if (!std::filesystem::exists(estas)) {
        throw ErroreDati("manca " + estas.generic_string());
    }
    d.contenuti.estas = leggi_estas(leggi_csv(leggi_file(estas), "mod1_estas.csv"), "mod1_estas.csv", d.avvisi);
    if (d.contenuti.estas.empty()) {
        throw ErroreDati("mod1_estas.csv: nessuna categoria");
    }

    const auto esa = cartella / "contenuti" / "mod2_esa.csv";
    if (std::filesystem::exists(esa)) {
        d.contenuti.esa = leggi_esa(leggi_csv(leggi_file(esa), "mod2_esa.csv"), "mod2_esa.csv", d.avvisi);
    }
    if (d.contenuti.esa.empty()) d.avvisi.push_back("mod2_esa.csv: nessuna frase, ESA non si può giocare");

    const auto date = cartella / "contenuti" / "mod3_date.csv";
    if (std::filesystem::exists(date)) {
        d.contenuti.date = leggi_date(leggi_csv(leggi_file(date), "mod3_date.csv"), "mod3_date.csv", d.avvisi);
    }
    if (d.contenuti.date.empty()) d.avvisi.push_back("mod3_date.csv: nessuna domanda, ¿Cuándo fue? non si può giocare");

    const auto lascossa = cartella / "contenuti" / "mod4_lascossa.csv";
    if (std::filesystem::exists(lascossa)) {
        d.contenuti.lascossa =
            leggi_lascossa(leggi_csv(leggi_file(lascossa), "mod4_lascossa.csv"), "mod4_lascossa.csv", d.avvisi);
    }
    if (d.contenuti.lascossa.empty()) {
        d.avvisi.push_back("mod4_lascossa.csv: nessun round, La Scossa non si può giocare");
    }

    const auto triello = cartella / "contenuti" / "mod5_triello.csv";
    if (std::filesystem::exists(triello)) {
        d.contenuti.triello =
            leggi_triello(leggi_csv(leggi_file(triello), "mod5_triello.csv"), "mod5_triello.csv", d.avvisi);
    }
    if (d.contenuti.triello.empty()) {
        d.avvisi.push_back("mod5_triello.csv: nessuna materia, Triellos non si può giocare");
    }

    const auto centos = cartella / "contenuti" / "mod6_centos.csv";
    if (std::filesystem::exists(centos)) {
        d.contenuti.centos = leggi_centos(leggi_csv(leggi_file(centos), "mod6_centos.csv"), "mod6_centos.csv", d.avvisi);
    }
    if (d.contenuti.centos.empty()) d.avvisi.push_back("mod6_centos.csv: nessuna domanda, Centos non si può giocare");

    const auto ghigliottina = cartella / "contenuti" / "mod7_ghigliottina.csv";
    if (std::filesystem::exists(ghigliottina)) {
        d.contenuti.ghigliottina = leggi_ghigliottina(leggi_csv(leggi_file(ghigliottina), "mod7_ghigliottina.csv"),
                                                      "mod7_ghigliottina.csv", d.avvisi);
    }
    if (d.contenuti.ghigliottina.empty()) {
        d.avvisi.push_back("mod7_ghigliottina.csv: nessun round, la Ghigliottinas non si può giocare");
    }

    const auto duelli = cartella / "contenuti" / "mod8_duelli.csv";
    if (std::filesystem::exists(duelli)) {
        d.contenuti.duelli = leggi_duelli(leggi_csv(leggi_file(duelli), "mod8_duelli.csv"), "mod8_duelli.csv", d.avvisi);
    }
    if (d.contenuti.duelli.empty()) d.avvisi.push_back("mod8_duelli.csv: nessuna parola, i Duelli non si possono giocare");

    const auto concorrenti = cartella / "contenuti" / "concorrenti.csv";
    if (std::filesystem::exists(concorrenti)) {
        d.contenuti.concorrenti =
            leggi_concorrenti(leggi_csv(leggi_file(concorrenti), "concorrenti.csv"), "concorrenti.csv", d.avvisi);
    }
    if (d.contenuti.concorrenti.size() < 2) {
        d.avvisi.push_back("concorrenti.csv: servono almeno 2 concorrenti per un duello");
    }
    for (Concorrente& c : d.contenuti.concorrenti) {
        if (c.foto.empty()) continue;
        const std::filesystem::path f = std::filesystem::path(c.foto);
        const bool sicuro = !f.is_absolute() && f.filename() == f;  // solo un nome di file, niente cartelle
        if (!sicuro || !std::filesystem::is_regular_file(cartella / "foto" / f)) {
            d.avvisi.push_back("concorrenti.csv: foto \"" + c.foto + "\" di " + c.nome +
                               " non trovata in foto/ (sul pubblico le iniziali)");
            c.foto.clear();
        }
    }

    // Soundboard: i suoni senza file restano fuori, con un avviso (la soundboard non ne mostra il pulsante).
    const auto suoni = cartella / "contenuti" / "suoni.csv";
    if (std::filesystem::exists(suoni)) {
        std::vector<Suono> letti = leggi_suoni(leggi_csv(leggi_file(suoni), "suoni.csv"), "suoni.csv", d.avvisi);
        for (Suono& s : letti) {
            const std::filesystem::path f = std::filesystem::path(s.file);
            const bool sicuro = !f.is_absolute() && f.filename() == f;
            if (!sicuro || !std::filesystem::is_regular_file(cartella / "suoni" / f)) {
                d.avvisi.push_back("suoni.csv: file \"" + s.file + "\" di \"" + s.nome + "\" non trovato in suoni/");
                continue;
            }
            d.suoni.push_back(std::move(s));
        }
    }

    const auto regole = cartella / "contenuti" / "regole.md";
    if (std::filesystem::exists(regole)) d.regole = leggi_regole(leggi_file(regole), d.avvisi);
    return d;
}

}  // namespace lascossa::server
