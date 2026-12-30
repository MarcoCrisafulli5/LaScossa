#include "lascossa/viste.hpp"

#include <algorithm>
#include <array>

#include "lascossa/centos.hpp"
#include "lascossa/date.hpp"
#include "lascossa/esa.hpp"
#include "lascossa/estas.hpp"
#include "lascossa/ghigliottina.hpp"
#include "lascossa/lascossa.hpp"
#include "lascossa/triello.hpp"

namespace lascossa {

namespace {

constexpr std::array<std::string_view, 2> kEtichetteEstas = {"Estas", "Non Estas"};

// Stato grafico di ogni opzione di una domanda, uguale per plancia e pubblico.
StatoOpzione stato_opzione(const CicloDomanda& d, int i) {
    if (d.bruciata(i)) {
        return StatoOpzione::Sbagliata;
    }
    switch (d.stato()) {
        case CicloDomanda::Stato::Mostrata: return StatoOpzione::Neutra;
        case CicloDomanda::Stato::Selezionata:
            return i == d.selezionata() ? StatoOpzione::Selezionata : StatoOpzione::Neutra;
        case CicloDomanda::Stato::Giusta:
            return i == d.selezionata() ? StatoOpzione::Giusta : StatoOpzione::Neutra;
        case CicloDomanda::Stato::Sbagliata: return StatoOpzione::Neutra;  // la sbagliata è già bruciata
        case CicloDomanda::Stato::Rivelata:
            return i == d.corretta() ? StatoOpzione::Soluzione : StatoOpzione::Neutra;
    }
    return StatoOpzione::Neutra;
}

const Estas* come_estas(const Modalita* m) {
    return m != nullptr && m->id() == IdModalita::Estas ? dynamic_cast<const Estas*>(m) : nullptr;
}

// ------------------------------------------------------------ Estas

EstasPubblico estas_pubblico(const Estas& m) {
    EstasPubblico v;
    v.stato = std::string(m.nome_stato());
    if (m.categoria() >= 0) {
        v.categoria = m.categorie()[static_cast<std::size_t>(m.categoria())].nome;
    }
    const OggettoEstas* o = m.oggetto_corrente();
    const CicloDomanda* d = m.domanda();
    if (o != nullptr && d != nullptr) {
        v.oggetto = o->nome;
        for (int i = 0; i < d->num_opzioni(); ++i) {
            v.opzioni.push_back({std::string(kEtichetteEstas[static_cast<std::size_t>(i)]), stato_opzione(*d, i)});
        }
    }
    return v;
}

EstasPlancia estas_plancia(const Estas& m) {
    EstasPlancia v;
    v.stato = std::string(m.nome_stato());
    for (std::size_t i = 0; i < m.categorie().size(); ++i) {
        const CategoriaEstas& c = m.categorie()[i];
        v.categorie.push_back({c.nome, c.oggetti.size(), m.giocati(static_cast<int>(i))});
    }
    v.categoria_corrente = m.categoria();
    if (const OggettoEstas* p = m.prossimo_oggetto()) {
        v.anteprima = p->nome;
        v.anteprima_appartiene = p->appartiene;
    }
    const OggettoEstas* o = m.oggetto_corrente();
    const CicloDomanda* d = m.domanda();
    if (o != nullptr && d != nullptr) {
        v.oggetto = o->nome;
        v.oggetto_appartiene = o->appartiene;
        v.stato_domanda = std::string(CicloDomanda::nome(d->stato()));
        v.domanda_conclusa = d->conclusa();
        for (int i = 0; i < d->num_opzioni(); ++i) {
            v.opzioni.push_back(
                {std::string(kEtichetteEstas[static_cast<std::size_t>(i)]), stato_opzione(*d, i), i == d->corretta()});
        }
    }
    return v;
}

const Esa* come_esa(const Modalita* m) {
    return m != nullptr && m->id() == IdModalita::Esa ? dynamic_cast<const Esa*>(m) : nullptr;
}

TimerVista timer_vista(const TimerGioco& t) {
    return {std::string(TimerGioco::nome(t.stato())), t.durata_ms(), t.totale_ms(), t.scadenza_ms(), t.residuo_ms()};
}

FrasePlancia frase_plancia(const FraseEsa& f) {
    return {std::vector<std::string>(f.indizi.begin(), f.indizi.end()), f.soluzione, f.definizione};
}

// ------------------------------------------------------------ ESA

EsaPubblico esa_pubblico(const Esa& m) {
    EsaPubblico v;
    v.stato = std::string(m.nome_stato());
    if (const FraseEsa* f = m.frase_corrente()) {
        v.indizi.assign(f->indizi.begin(), f->indizi.end());
        v.definizione = f->definizione;
        if (m.frase_rivelata()) v.frase = f->soluzione;
    } else if (const FraseEsa* p = m.prossima_frase()) {
        v.definizione = p->definizione;  // in AttesaFrase la definizione c'è già, gli indizi no (30/12)
    }
    v.timer = timer_vista(m.timer());
    v.lettura_indizio_ms = m.lettura_indizio_ms();
    v.risposta_ms = m.timer_risposta_ms();
    return v;
}

EsaPlancia esa_plancia(const Esa& m) {
    EsaPlancia v;
    v.stato = std::string(m.nome_stato());
    v.giocate = m.giocate();
    v.totale = m.totale();
    if (const FraseEsa* f = m.frase_corrente()) v.frase = frase_plancia(*f);
    if (const FraseEsa* f = m.prossima_frase()) v.anteprima = frase_plancia(*f);
    v.timer = timer_vista(m.timer());
    v.lettura_indizio_ms = m.lettura_indizio_ms();
    return v;
}

// ------------------------------------------------------------ Date

const Date* come_date(const Modalita* m) {
    return m != nullptr && m->id() == IdModalita::Date ? dynamic_cast<const Date*>(m) : nullptr;
}

const RoundDate* round_aperto(const Date& m) {
    if (m.round_corrente() < 0) return nullptr;
    return &m.round()[static_cast<std::size_t>(m.round_corrente())];
}

DatePubblico date_pubblico(const Date& m) {
    DatePubblico v;
    v.stato = std::string(m.nome_stato());
    v.apertura_round_ms = m.apertura_round_ms();
    const RoundDate* r = round_aperto(m);
    const bool anni_visibili = m.stato() == Date::Stato::AttesaDomanda || m.stato() == Date::Stato::DomandaInGioco;
    if (r == nullptr || !anni_visibili) return v;
    const CicloDomanda* d = m.domanda();
    for (std::size_t i = 0; i < kAnniDate; ++i) {
        v.anni.push_back({r->anni[i], d != nullptr ? stato_opzione(*d, static_cast<int>(i)) : StatoOpzione::Neutra});
    }
    if (const DomandaDate* q = m.domanda_corrente()) v.domanda = q->testo;
    return v;
}

DatePlancia date_plancia(const Date& m) {
    DatePlancia v;
    v.stato = std::string(m.nome_stato());
    for (std::size_t i = 0; i < m.round().size(); ++i) {
        const RoundDate& r = m.round()[i];
        v.round.push_back({nome_round(r), r.domande.size(), m.giocate(static_cast<int>(i))});
    }
    v.round_corrente = m.round_corrente();
    const RoundDate* r = round_aperto(m);
    const DomandaDate* q = m.domanda_corrente();
    const DomandaDate* p = m.prossima_domanda();
    const CicloDomanda* d = m.domanda();
    if (r != nullptr) {
        const DomandaDate* di_riferimento = q != nullptr ? q : p;
        for (std::size_t i = 0; i < kAnniDate; ++i) {
            const int k = static_cast<int>(i);
            v.anni.push_back({r->anni[i], d != nullptr ? stato_opzione(*d, k) : StatoOpzione::Neutra,
                              di_riferimento != nullptr && di_riferimento->corretta == k});
        }
        const auto anno = [&](const DomandaDate& x) { return r->anni[static_cast<std::size_t>(x.corretta)]; };
        if (q != nullptr) v.domanda = DomandaDatePlancia{q->testo, anno(*q)};
        if (p != nullptr) v.anteprima = DomandaDatePlancia{p->testo, anno(*p)};
    }
    if (q != nullptr && d != nullptr) {
        v.stato_domanda = std::string(CicloDomanda::nome(d->stato()));
        v.domanda_conclusa = d->conclusa();
    }
    return v;
}

// ------------------------------------------------------------ La Scossa

const LaScossa* come_lascossa(const Modalita* m) {
    return m != nullptr && m->id() == IdModalita::LaScossa ? dynamic_cast<const LaScossa*>(m) : nullptr;
}

// Stato grafico di un'alternativa: verde se già trovata; la scossa rossa se presa, "soluzione" se
// il round è finito senza che nessuno la prendesse (8 su 8 o rivelato).
StatoOpzione stato_alternativa(const CicloScossa& c, int i) {
    if (c.presa(i)) return StatoOpzione::Giusta;
    switch (c.stato()) {
        case CicloScossa::Stato::Aperto: return StatoOpzione::Neutra;
        case CicloScossa::Stato::Selezionata:
            return i == c.selezionata() ? StatoOpzione::Selezionata : StatoOpzione::Neutra;
        case CicloScossa::Stato::Scossa: return i == c.scossa() ? StatoOpzione::Sbagliata : StatoOpzione::Neutra;
        case CicloScossa::Stato::Superato:
        case CicloScossa::Stato::Rivelato: return i == c.scossa() ? StatoOpzione::Soluzione : StatoOpzione::Neutra;
    }
    return StatoOpzione::Neutra;
}

LaScossaPubblico lascossa_pubblico(const LaScossa& m) {
    LaScossaPubblico v;
    v.stato = std::string(m.nome_stato());
    v.apertura_ms = m.apertura_ms();
    const RoundScossa* r = m.round_aperto();
    if (r == nullptr) return v;
    v.domanda = r->domanda;
    if (const CicloScossa* c = m.ciclo()) {
        v.stato_round = std::string(CicloScossa::nome(c->stato()));
        for (std::size_t i = 0; i < kAlternativeScossa; ++i) {
            v.alternative.push_back({r->alternative[i], stato_alternativa(*c, static_cast<int>(i))});
        }
    }
    return v;
}

LaScossaPlancia lascossa_plancia(const LaScossa& m) {
    LaScossaPlancia v;
    v.stato = std::string(m.nome_stato());
    for (std::size_t i = 0; i < m.round().size(); ++i) {
        v.round.push_back({m.round()[i].domanda, 1, m.giocato(static_cast<int>(i)) ? std::size_t{1} : 0});
    }
    v.round_corrente = m.round_corrente();
    const RoundScossa* r = m.round_aperto();
    if (r == nullptr) return v;
    v.domanda = r->domanda;
    v.scossa = r->scossa;
    const CicloScossa* c = m.ciclo();
    for (std::size_t i = 0; i < kAlternativeScossa; ++i) {
        const int k = static_cast<int>(i);
        v.alternative.push_back(
            {r->alternative[i], c != nullptr ? stato_alternativa(*c, k) : StatoOpzione::Neutra, k != r->scossa});
    }
    if (c != nullptr) {
        v.stato_round = std::string(CicloScossa::nome(c->stato()));
        v.round_concluso = c->concluso();
        v.prese = c->prese();
    }
    return v;
}

// ------------------------------------------------------------ Triello

const Triello* come_triello(const Modalita* m) {
    return m != nullptr && m->id() == IdModalita::Triello ? dynamic_cast<const Triello*>(m) : nullptr;
}

TrielloPubblico triello_pubblico(const Triello& m) {
    TrielloPubblico v;
    v.stato = std::string(m.nome_stato());
    v.apertura_ms = m.apertura_ms();
    for (std::size_t i = 0; i < m.materie().size(); ++i) {
        v.materie.push_back({m.materie()[i].nome, m.chiusa(static_cast<int>(i))});
    }
    if (const MateriaTriello* mat = m.materia_aperta()) v.materia = mat->nome;
    const DomandaTriello* q = m.domanda_in_onda();
    // Il valore va in onda con la materia, prima della domanda (29/12): non è una soluzione.
    if (const DomandaTriello* con_valore = q != nullptr ? q : m.prossima_domanda()) {
        v.valore = ValorePubblico{con_valore->valore.scossa, con_valore->valore.punti};
    }
    const CicloDomanda* d = m.domanda();
    if (q == nullptr || d == nullptr) return v;
    v.stato_domanda = std::string(CicloDomanda::nome(d->stato()));
    DomandaTrielloPubblico p;
    p.testo = q->testo;
    for (std::size_t i = 0; i < kAlternativeTriello; ++i) {
        p.alternative.push_back({q->alternative[i], stato_opzione(*d, static_cast<int>(i))});
    }
    v.domanda = std::move(p);
    return v;
}

DomandaTrielloPlancia domanda_triello_plancia(const DomandaTriello& q, const CicloDomanda* d, std::size_t numero) {
    DomandaTrielloPlancia v;
    v.testo = q.testo;
    for (std::size_t i = 0; i < kAlternativeTriello; ++i) {
        const int k = static_cast<int>(i);
        v.alternative.push_back({q.alternative[i], d != nullptr ? stato_opzione(*d, k) : StatoOpzione::Neutra,
                                 k == q.corretta});
    }
    v.scossa = q.valore.scossa;
    v.punti = q.valore.punti;
    v.numero = numero;
    return v;
}

TrielloPlancia triello_plancia(const Triello& m) {
    TrielloPlancia v;
    v.stato = std::string(m.nome_stato());
    for (std::size_t i = 0; i < m.materie().size(); ++i) {
        const int k = static_cast<int>(i);
        v.materie.push_back({m.materie()[i].nome, m.materie()[i].domande.size(), m.giocate(k), m.chiusa(k),
                             m.vinta(k)});
    }
    v.materia_corrente = m.materia_corrente();
    const int c = m.materia_corrente();
    if (const DomandaTriello* q = m.domanda_in_onda()) {
        const CicloDomanda* d = m.domanda();
        v.domanda = domanda_triello_plancia(*q, d, m.giocate(c));
        v.stato_domanda = std::string(CicloDomanda::nome(d->stato()));
        v.domanda_conclusa = d->conclusa();
    }
    if (const DomandaTriello* p = m.prossima_domanda()) {
        v.anteprima = domanda_triello_plancia(*p, nullptr, m.giocate(c) + 1);
    }
    return v;
}

// ------------------------------------------------------------ Centos

const Centos* come_centos(const Modalita* m) {
    return m != nullptr && m->id() == IdModalita::Centos ? dynamic_cast<const Centos*>(m) : nullptr;
}

CentosPubblico centos_pubblico(const Centos& m) {
    CentosPubblico v;
    v.stato = std::string(m.nome_stato());
    if (const DomandaCentos* q = m.domanda_in_onda()) v.domanda = q->testo;
    v.manche = m.manche();
    v.timer_manche = timer_vista(m.timer_manche());
    v.timer_tentativo = timer_vista(m.timer_tentativo());
    v.tentativo_ms = m.tentativo_ms();
    v.avvii = m.avvii();
    v.avvii_per_domanda = m.avvii_per_domanda();
    return v;
}

CentosPlancia centos_plancia(const Centos& m) {
    CentosPlancia v;
    v.stato = std::string(m.nome_stato());
    v.giocate = m.giocate();
    v.totale = m.totale();
    v.manche = m.manche();
    if (const DomandaCentos* q = m.domanda_in_onda()) v.domanda = DomandaCentosPlancia{q->testo, q->risposta, m.giocate()};
    if (const DomandaCentos* p = m.prossima_domanda()) {
        v.anteprima = DomandaCentosPlancia{p->testo, p->risposta, m.giocate() + 1};
    }
    v.timer_manche = timer_vista(m.timer_manche());
    v.timer_tentativo = timer_vista(m.timer_tentativo());
    v.tentativo_ms = m.tentativo_ms();
    v.avvii = m.avvii();
    v.avvii_per_domanda = m.avvii_per_domanda();
    return v;
}

// ------------------------------------------------------------ Ghigliottina

const Ghigliottina* come_ghigliottina(const Modalita* m) {
    return m != nullptr && m->id() == IdModalita::Ghigliottina ? dynamic_cast<const Ghigliottina*>(m) : nullptr;
}

// Come le altre modalità a scelta, ma dopo una scelta sbagliata la parola giusta si rivela subito
// (serve nella colonna): diventa "soluzione" come con "Rivela".
StatoOpzione stato_parola(const CicloDomanda& d, int i) {
    if (d.stato() == CicloDomanda::Stato::Sbagliata && i == d.corretta()) return StatoOpzione::Soluzione;
    return stato_opzione(d, i);
}

// Montepremi della Ghigliottina (30/12), solo grafica: quello impostato dalla plancia, dimezzato (per difetto,
// all'euro) a ogni parola sbagliata del round aperto. Con `senza_in_gioco` non conta la coppia in onda: è il
// valore che il pubblico mostra finché la parola scelta non "taglia" il riquadro.
std::int64_t montepremi_attuale(std::int64_t base, const Ghigliottina& m, bool senza_in_gioco) {
    std::size_t sbagliate = 0;
    const std::vector<CicloDomanda>& cicli = m.coppie_giocate();
    const std::size_t contate = senza_in_gioco && m.coppia() != nullptr ? cicli.size() - 1 : cicli.size();
    for (std::size_t i = 0; i < contate; ++i) sbagliate += cicli[i].stato() == CicloDomanda::Stato::Sbagliata ? 1 : 0;
    return sbagliate >= 63 ? 0 : base >> sbagliate;
}

GhigliottinaPubblico ghigliottina_pubblico(const Ghigliottina& m) {
    GhigliottinaPubblico v;
    v.stato = std::string(m.nome_stato());
    v.timer = timer_vista(m.timer());
    v.timer_ms = m.timer_ms();
    const RoundGhigliottina* r = m.round_aperto();
    if (r == nullptr) return v;
    v.numero_coppie = r->coppie.size();
    const std::vector<CicloDomanda>& cicli = m.coppie_giocate();
    for (std::size_t i = 0; i < cicli.size(); ++i) {
        const CicloDomanda& d = cicli[i];
        if (!d.conclusa()) continue;
        const std::string& parola = r->coppie[i].parole[static_cast<std::size_t>(d.corretta())];
        v.parole.push_back({parola, d.stato() == CicloDomanda::Stato::Giusta ? StatoOpzione::Giusta : StatoOpzione::Soluzione});
    }
    if (const CicloDomanda* d = m.coppia()) {
        v.stato_coppia = std::string(CicloDomanda::nome(d->stato()));
        v.numero_coppia = cicli.size();
        const CoppiaGhigliottina& c = r->coppie[cicli.size() - 1];
        for (int i = 0; i < 2; ++i) v.coppia.push_back({c.parole[static_cast<std::size_t>(i)], stato_parola(*d, i)});
    }
    if (m.parola_finale_rivelata()) v.parola_finale = r->parola_finale;
    v.apertura_coppia_ms = m.apertura_coppia_ms();
    return v;
}

GhigliottinaPlancia ghigliottina_plancia(const Ghigliottina& m) {
    GhigliottinaPlancia v;
    v.stato = std::string(m.nome_stato());
    for (std::size_t i = 0; i < m.round().size(); ++i) {
        const RoundGhigliottina& r = m.round()[i];
        const bool aperto = static_cast<int>(i) == m.round_corrente() && m.round_aperto() != nullptr;
        const std::size_t giocate = m.giocato(static_cast<int>(i))
                                        ? (aperto ? m.coppie_giocate().size() : r.coppie.size())
                                        : 0;
        v.round.push_back({r.nome, r.coppie.size(), giocate});
    }
    v.round_corrente = m.round_corrente();
    v.timer = timer_vista(m.timer());
    v.timer_ms = m.timer_ms();
    const RoundGhigliottina* r = m.round_aperto();
    if (r == nullptr) return v;
    v.parola_finale = r->parola_finale;
    const std::vector<CicloDomanda>& cicli = m.coppie_giocate();
    for (std::size_t i = 0; i < r->coppie.size(); ++i) {
        const CoppiaGhigliottina& c = r->coppie[i];
        CoppiaGhigliottinaPlancia cp;
        for (int k = 0; k < 2; ++k) {
            const StatoOpzione st = i < cicli.size() ? stato_parola(cicli[i], k) : StatoOpzione::Neutra;
            cp.parole.push_back({c.parole[static_cast<std::size_t>(k)], st, k == c.corretta});
        }
        if (i < cicli.size()) cp.stato = std::string(CicloDomanda::nome(cicli[i].stato()));
        v.coppie.push_back(std::move(cp));
    }
    if (const CicloDomanda* d = m.coppia()) {
        v.coppia_corrente = static_cast<int>(cicli.size()) - 1;
        v.coppia_conclusa = d->conclusa();
    }
    v.parole_trovate = m.parole_trovate();
    return v;
}

// Argomenti da provare per gli eventi che ne hanno uno, in base alla modalità attiva.
std::vector<int> argomenti(TipoEvento t, const Serata& s) {
    std::vector<int> args;
    const Estas* estas = come_estas(s.modalita());
    const Date* date = come_date(s.modalita());
    const LaScossa* scossa = come_lascossa(s.modalita());
    const Triello* triello = come_triello(s.modalita());
    const Ghigliottina* ghigliottina = come_ghigliottina(s.modalita());
    switch (t) {
        case TipoEvento::ScegliModalita:
            for (IdModalita m : kTutteLeModalita) args.push_back(static_cast<int>(m));
            break;
        case TipoEvento::ScegliCategoria:
            if (estas != nullptr) {
                for (std::size_t i = 0; i < estas->categorie().size(); ++i) args.push_back(static_cast<int>(i));
            }
            if (date != nullptr) {
                for (std::size_t i = 0; i < date->round().size(); ++i) args.push_back(static_cast<int>(i));
            }
            if (scossa != nullptr) {
                for (std::size_t i = 0; i < scossa->round().size(); ++i) args.push_back(static_cast<int>(i));
            }
            if (triello != nullptr) {
                for (std::size_t i = 0; i < triello->materie().size(); ++i) args.push_back(static_cast<int>(i));
            }
            if (ghigliottina != nullptr) {
                for (std::size_t i = 0; i < ghigliottina->round().size(); ++i) args.push_back(static_cast<int>(i));
            }
            break;
        case TipoEvento::Seleziona:
            if (estas != nullptr && estas->domanda() != nullptr) {
                for (int i = 0; i < estas->domanda()->num_opzioni(); ++i) args.push_back(i);
            }
            if (date != nullptr && date->domanda() != nullptr) {
                for (int i = 0; i < date->domanda()->num_opzioni(); ++i) args.push_back(i);
            }
            if (scossa != nullptr && scossa->ciclo() != nullptr) {
                for (int i = 0; i < static_cast<int>(kAlternativeScossa); ++i) args.push_back(i);
            }
            if (triello != nullptr && triello->domanda() != nullptr) {
                for (int i = 0; i < triello->domanda()->num_opzioni(); ++i) args.push_back(i);
            }
            if (ghigliottina != nullptr && ghigliottina->coppia() != nullptr) {
                for (int i = 0; i < ghigliottina->coppia()->num_opzioni(); ++i) args.push_back(i);
            }
            break;
        case TipoEvento::AvviaSerata:
        case TipoEvento::FineModalita:
        case TipoEvento::ChiudiSerata:
        case TipoEvento::PausaGenerale:
        case TipoEvento::RiprendiGenerale:
        case TipoEvento::BlackoutOn:
        case TipoEvento::BlackoutOff:
        case TipoEvento::MostraRiquadro:
        case TipoEvento::NascondiRiquadro:
        case TipoEvento::AggiornaRiquadro:
        case TipoEvento::RicaricaContenuti:
        case TipoEvento::MostraDomanda:
        case TipoEvento::ProssimaDomanda:
        case TipoEvento::Conferma:
        case TipoEvento::ConfermaGiusta:
        case TipoEvento::ConfermaSbagliata:
        case TipoEvento::Rivela:
        case TipoEvento::PassaTurno:
        case TipoEvento::AvviaTimer:
        case TipoEvento::TimerScaduto:
        case TipoEvento::PausaTimer:
        case TipoEvento::RiprendiTimer:
        case TipoEvento::MostraElenco:
        case TipoEvento::Annulla: args.push_back(-1); break;
        case TipoEvento::ImpostaMontepremi: args.push_back(0); break;  // l'importo lo scrive la plancia
    }
    return args;
}

template <typename T>
std::vector<T> ultimi(const std::vector<T>& v, std::size_t n) {
    const std::size_t da = v.size() > n ? v.size() - n : 0;
    return std::vector<T>(v.begin() + static_cast<std::ptrdiff_t>(da), v.end());
}

}  // namespace

std::string_view nome(StatoOpzione s) {
    switch (s) {
        case StatoOpzione::Neutra: return "neutra";
        case StatoOpzione::Selezionata: return "selezionata";
        case StatoOpzione::Giusta: return "giusta";
        case StatoOpzione::Sbagliata: return "sbagliata";
        case StatoOpzione::Soluzione: return "soluzione";
    }
    return "?";
}

std::vector<EventoAmmesso> eventi_ammessi(const Partita& p) {
    std::vector<EventoAmmesso> ammessi;
    for (TipoEvento t : kTuttiGliEventi) {
        if (t == TipoEvento::TimerScaduto) continue;  // lo genera solo il server, mai la plancia
        if (t == TipoEvento::Annulla) {
            if (!p.registro().empty()) ammessi.push_back({t, -1});
            continue;
        }
        for (int arg : argomenti(t, p.serata())) {
            Serata prova(p.serata());
            if (prova.gestisci(Evento{t, arg}, nullptr)) {
                ammessi.push_back({t, arg});
            }
        }
    }
    return ammessi;
}

VistaPubblico vista_pubblico(const Partita& p) {
    const Serata& s = p.serata();
    VistaPubblico v;
    v.blackout = s.blackout();
    v.riquadro_visibile = s.riquadro_visibile();
    v.riquadro_testo = s.riquadro_testo();
    if (s.stato() == Serata::Stato::InGioco && s.modalita() != nullptr) {
        v.modalita = s.modalita()->id();
        if (const Estas* e = come_estas(s.modalita())) {
            v.estas = estas_pubblico(*e);
            v.estas->attesa_esito_ms = s.configurazione().estas.attesa_esito_ms;
        }
        if (const Esa* e = come_esa(s.modalita())) v.esa = esa_pubblico(*e);
        if (const Date* d = come_date(s.modalita())) {
            v.date = date_pubblico(*d);
            v.date->comparsa_anno_ms = s.configurazione().date.comparsa_anno_ms;
            v.date->attesa_esito_ms = s.configurazione().date.attesa_esito_ms;
        }
        if (const LaScossa* m = come_lascossa(s.modalita())) {
            v.lascossa = lascossa_pubblico(*m);
            v.lascossa->comparsa_alternativa_ms = s.configurazione().lascossa.comparsa_alternativa_ms;
            v.lascossa->attesa_esito_ms = s.configurazione().lascossa.attesa_esito_ms;
        }
        if (const Triello* m = come_triello(s.modalita())) {
            v.triello = triello_pubblico(*m);
            v.triello->comparsa_alternativa_ms = s.configurazione().triello.comparsa_alternativa_ms;
            v.triello->attesa_esito_ms = s.configurazione().triello.attesa_esito_ms;
        }
        if (const Centos* m = come_centos(s.modalita())) v.centos = centos_pubblico(*m);
        if (const Ghigliottina* m = come_ghigliottina(s.modalita())) {
            v.ghigliottina = ghigliottina_pubblico(*m);
            v.ghigliottina->attesa_esito_ms = s.configurazione().ghigliottina.attesa_esito_ms;
            v.ghigliottina->comparsa_parola_ms = s.configurazione().ghigliottina.comparsa_parola_ms;
            if (s.montepremi() > 0 && m->round_aperto() != nullptr) {
                v.ghigliottina->montepremi = montepremi_attuale(s.montepremi(), *m, false);
                v.ghigliottina->montepremi_prima = montepremi_attuale(s.montepremi(), *m, true);
            }
        }
    }
    return v;
}

VistaPlancia vista_plancia(const Partita& p, std::size_t quanti_debug) {
    const Serata& s = p.serata();
    VistaPlancia v;
    v.stato_serata = std::string(Serata::nome(s.stato()));
    v.pausa = s.in_pausa();
    v.blackout = s.blackout();
    v.riquadro_visibile = s.riquadro_visibile();
    v.riquadro_testo = s.riquadro_testo();
    v.numero_concorrenti = s.configurazione().numero_concorrenti;

    v.contenuti.estas_categorie = s.contenuti().estas.size();
    for (const CategoriaEstas& c : s.contenuti().estas) v.contenuti.estas_oggetti += c.oggetti.size();
    v.contenuti.esa_frasi = s.contenuti().esa.size();
    v.contenuti.date_round = s.contenuti().date.size();
    for (const RoundDate& r : s.contenuti().date) v.contenuti.date_domande += r.domande.size();
    v.contenuti.lascossa_round = s.contenuti().lascossa.size();
    v.contenuti.triello_materie = s.contenuti().triello.size();
    for (const MateriaTriello& m : s.contenuti().triello) v.contenuti.triello_domande += m.domande.size();
    v.contenuti.centos_domande = s.contenuti().centos.size();
    v.contenuti.ghigliottina_round = s.contenuti().ghigliottina.size();
    v.contenuti.duelli_parole = s.contenuti().duelli.size();
    v.contenuti.concorrenti = s.contenuti().concorrenti.size();

    for (IdModalita m : kTutteLeModalita) {
        const bool giocata = std::find(s.giocate().begin(), s.giocate().end(), m) != s.giocate().end();
        v.modalita.push_back({m, Serata::disponibile(m), giocata});
    }
    if (s.modalita() != nullptr) {
        v.modalita_attiva = s.modalita()->id();
        v.stato_modalita = std::string(s.modalita()->nome_stato());
        if (const Estas* e = come_estas(s.modalita())) {
            v.estas = estas_plancia(*e);
            v.estas->attesa_esito_ms = s.configurazione().estas.attesa_esito_ms;
        }
        if (const Esa* e = come_esa(s.modalita())) v.esa = esa_plancia(*e);
        if (const Date* d = come_date(s.modalita())) {
            v.date = date_plancia(*d);
            v.date->attesa_esito_ms = s.configurazione().date.attesa_esito_ms;
        }
        if (const LaScossa* m = come_lascossa(s.modalita())) {
            v.lascossa = lascossa_plancia(*m);
            v.lascossa->attesa_esito_ms = s.configurazione().lascossa.attesa_esito_ms;
        }
        if (const Triello* m = come_triello(s.modalita())) {
            v.triello = triello_plancia(*m);
            v.triello->attesa_esito_ms = s.configurazione().triello.attesa_esito_ms;
        }
        if (const Centos* m = come_centos(s.modalita())) v.centos = centos_plancia(*m);
        if (const Ghigliottina* m = come_ghigliottina(s.modalita())) {
            v.ghigliottina = ghigliottina_plancia(*m);
            v.ghigliottina->attesa_esito_ms = s.configurazione().ghigliottina.attesa_esito_ms;
            v.ghigliottina->montepremi = s.montepremi();
            v.ghigliottina->montepremi_attuale = montepremi_attuale(s.montepremi(), *m, false);
        }
    }
    v.ammessi = eventi_ammessi(p);

    v.lunghezza_registro = p.registro().size();
    const std::size_t da = p.registro().size() > quanti_debug ? p.registro().size() - quanti_debug : 0;
    for (std::size_t i = da; i < p.registro().size(); ++i) {
        v.ultimi_eventi.push_back({i + 1, p.registro()[i]});
    }
    v.ultimi_rifiutati = ultimi(p.rifiutati(), quanti_debug);
    v.ultime_transizioni = ultimi(p.traccia(), quanti_debug);
    return v;
}

// ------------------------------------------------------------ Duelli

namespace {

OrologioVista orologio_vista(const OrologioDuello& o, int durata_ms) {
    return {o.corre(), o.residuo_ms(), o.partenza_ms(), durata_ms};
}

std::optional<DuellanteVista> duellante_vista(const Duello& d, int lato) {
    const int i = d.duellante(lato);
    if (i < 0) return std::nullopt;
    const Concorrente& c = d.concorrenti()[static_cast<std::size_t>(i)];
    return DuellanteVista{c.nome, c.foto, orologio_vista(d.orologio(lato), d.configurazione().orologio_ms)};
}

std::optional<EsitoDuelloVista> esito_vista(const Duello& d) {
    if (!d.ultimo_esito()) return std::nullopt;
    const Duello::UltimoEsito& u = *d.ultimo_esito();
    return EsitoDuelloVista{std::string(nome(u.tipo)), u.lato, u.t_ms, u.parola};
}

}  // namespace

std::vector<EventoAmmesso> eventi_ammessi(const PartitaDuello& p) {
    const Duello& d = p.duello();
    const std::string parola = d.parola_disponibile();
    std::vector<EventoAmmesso> ammessi;
    for (TipoEvento t : kTuttiGliEventi) {
        if (t == TipoEvento::TimerScaduto) continue;  // lo genera solo il server
        if (t == TipoEvento::Annulla) {
            if (!p.registro().empty()) ammessi.push_back({t, -1});
            continue;
        }
        std::vector<int> args{-1};
        if (t == TipoEvento::ScegliCategoria) {
            args.clear();
            for (std::size_t i = 0; i < d.concorrenti().size(); ++i) args.push_back(static_cast<int>(i));
        }
        const bool con_parola =
            t == TipoEvento::MostraDomanda || t == TipoEvento::ConfermaGiusta || t == TipoEvento::Rivela;
        for (int arg : args) {
            Duello prova(d);
            Evento e{t, arg};
            if (con_parola) e.testo = parola;
            if (prova.gestisci(e, nullptr)) ammessi.push_back({t, arg});
        }
    }
    return ammessi;
}

DuelloPubblico vista_pubblico(const PartitaDuello& p) {
    const Duello& d = p.duello();
    DuelloPubblico v;
    v.stato = std::string(d.nome_stato());
    v.pausa = d.in_pausa();
    v.sinistra = duellante_vista(d, 0);
    v.destra = duellante_vista(d, 1);
    v.palla = d.palla();
    v.vincitore = d.vincitore();
    v.cambio_parola_ms = d.configurazione().cambio_parola_ms;
    v.ultimo_esito = esito_vista(d);
    if (const ParolaDuello* parola = d.parola()) {
        v.definizione = parola->definizione;
        for (std::size_t i = 0; i < d.caratteri().size(); ++i) {
            const std::string& c = d.caratteri()[i];
            v.caselle.push_back({d.visibile(i) ? c : std::string(), da_indovinare(c)});
        }
    }
    return v;
}

VistaPlanciaDuello vista_plancia(const PartitaDuello& p, std::size_t quanti_debug) {
    const Duello& d = p.duello();
    VistaPlanciaDuello v;
    v.stato = std::string(d.nome_stato());
    v.pausa = d.in_pausa();
    v.concorrenti = d.concorrenti();
    v.sinistra = duellante_vista(d, 0);
    v.destra = duellante_vista(d, 1);
    v.indice_sinistra = d.duellante(0);
    v.indice_destra = d.duellante(1);
    v.palla = d.palla();
    v.vincitore = d.vincitore();
    v.ultimo_esito = esito_vista(d);
    if (const ParolaDuello* parola = d.parola()) {
        v.parola = parola->parola;
        v.definizione = parola->definizione;
        const int prossima = d.prossima_lettera();
        for (std::size_t i = 0; i < d.caratteri().size(); ++i) {
            const std::string& c = d.caratteri()[i];
            v.caselle.push_back({c, da_indovinare(c), d.visibile(i), static_cast<int>(i) == prossima});
        }
    }
    v.lettere = d.lettere();
    v.scoperte = d.scoperte();
    v.lettera = orologio_vista(d.timer_lettera(), d.configurazione().lettera_ms);
    v.parole_totali = d.parole().size();
    v.parole_giocate = d.giocate().size();
    v.orologio_ms = d.configurazione().orologio_ms;
    v.seconda_lettera_ms = d.configurazione().seconda_lettera_ms;
    v.lettera_ms = d.configurazione().lettera_ms;
    v.cambio_parola_ms = d.configurazione().cambio_parola_ms;
    v.ammessi = eventi_ammessi(p);

    v.lunghezza_registro = p.registro().size();
    const std::size_t da = p.registro().size() > quanti_debug ? p.registro().size() - quanti_debug : 0;
    for (std::size_t i = da; i < p.registro().size(); ++i) v.ultimi_eventi.push_back({i + 1, p.registro()[i]});
    v.ultimi_rifiutati = ultimi(p.rifiutati(), quanti_debug);
    v.ultime_transizioni = ultimi(p.traccia(), quanti_debug);
    return v;
}

}  // namespace lascossa
