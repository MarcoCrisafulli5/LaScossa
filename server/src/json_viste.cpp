#include "json_viste.hpp"

#include <string>

namespace lascossa::server {

using nlohmann::json;

namespace {

std::string s(std::string_view v) { return std::string(v); }

json modalita(IdModalita m) { return {{"id", static_cast<int>(m)}, {"nome", s(nome(m))}}; }

json evento(const Evento& e) {
    return {{"evento", s(nome(e.tipo))}, {"arg", e.arg}, {"testo", e.testo}, {"t", e.t_ms}};
}

json estas(const EstasPlancia& e) {
    json categorie = json::array();
    for (const auto& c : e.categorie) {
        categorie.push_back({{"nome", c.nome}, {"totale", c.totale}, {"giocati", c.giocati}});
    }
    json opzioni = json::array();
    for (const auto& o : e.opzioni) {
        opzioni.push_back({{"etichetta", o.etichetta}, {"stato", s(nome(o.stato))}, {"corretta", o.corretta}});
    }
    return {
        {"stato", e.stato},
        {"categorie", categorie},
        {"categoriaCorrente", e.categoria_corrente},
        {"oggetto", e.oggetto ? json(*e.oggetto) : json(nullptr)},
        {"oggettoAppartiene", e.oggetto_appartiene ? json(*e.oggetto_appartiene) : json(nullptr)},
        {"anteprima", e.anteprima ? json(*e.anteprima) : json(nullptr)},
        {"anteprimaAppartiene", e.anteprima_appartiene ? json(*e.anteprima_appartiene) : json(nullptr)},
        {"statoDomanda", e.stato_domanda},
        {"domandaConclusa", e.domanda_conclusa},
        {"opzioni", opzioni},
        {"attesaEsitoMs", e.attesa_esito_ms},
    };
}

json estas(const EstasPubblico& e) {
    json opzioni = json::array();
    for (const auto& o : e.opzioni) {
        opzioni.push_back({{"etichetta", o.etichetta}, {"stato", s(nome(o.stato))}});
    }
    return {{"stato", e.stato},
            {"categoria", e.categoria},
            {"oggetto", e.oggetto},
            {"opzioni", opzioni},
            {"attesaEsitoMs", e.attesa_esito_ms}};
}

json timer(const TimerVista& t) {
    return {{"stato", t.stato},
            {"durataMs", t.durata_ms},
            {"totaleMs", t.totale_ms},
            {"scadenzaMs", t.scadenza_ms},
            {"residuoMs", t.residuo_ms}};
}

json frase(const FrasePlancia& f) {
    return {{"indizi", f.indizi}, {"soluzione", f.soluzione}, {"definizione", f.definizione}};
}

json esa(const EsaPlancia& e) {
    return {
        {"stato", e.stato},
        {"giocate", e.giocate},
        {"totale", e.totale},
        {"frase", e.frase ? frase(*e.frase) : json(nullptr)},
        {"anteprima", e.anteprima ? frase(*e.anteprima) : json(nullptr)},
        {"timer", timer(e.timer)},
        {"letturaIndizioMs", e.lettura_indizio_ms},
    };
}

json esa(const EsaPubblico& e) {
    return {
        {"stato", e.stato},
        {"indizi", e.indizi},
        {"frase", e.frase},
        {"definizione", e.definizione},
        {"timer", timer(e.timer)},
        {"letturaIndizioMs", e.lettura_indizio_ms},
        {"rispostaMs", e.risposta_ms},
    };
}

json date(const DatePlancia& d) {
    json round = json::array();
    for (const auto& r : d.round) {
        round.push_back({{"nome", r.nome}, {"totale", r.totale}, {"giocate", r.giocati}});
    }
    json anni = json::array();
    for (const auto& o : d.anni) {
        anni.push_back({{"etichetta", o.etichetta}, {"stato", s(nome(o.stato))}, {"corretta", o.corretta}});
    }
    const auto domanda = [](const std::optional<DomandaDatePlancia>& x) {
        return x ? json{{"testo", x->testo}, {"annoCorretto", x->anno_corretto}} : json(nullptr);
    };
    return {
        {"stato", d.stato},
        {"round", round},
        {"roundCorrente", d.round_corrente},
        {"anni", anni},
        {"domanda", domanda(d.domanda)},
        {"anteprima", domanda(d.anteprima)},
        {"statoDomanda", d.stato_domanda},
        {"domandaConclusa", d.domanda_conclusa},
        {"attesaEsitoMs", d.attesa_esito_ms},
    };
}

json date(const DatePubblico& d) {
    json anni = json::array();
    for (const auto& o : d.anni) anni.push_back({{"etichetta", o.etichetta}, {"stato", s(nome(o.stato))}});
    return {
        {"stato", d.stato},
        {"anni", anni},
        {"domanda", d.domanda},
        {"aperturaRoundMs", d.apertura_round_ms},
        {"comparsaAnnoMs", d.comparsa_anno_ms},
        {"attesaEsitoMs", d.attesa_esito_ms},
    };
}

json lascossa(const LaScossaPlancia& l) {
    json round = json::array();
    for (const auto& r : l.round) round.push_back({{"domanda", r.nome}, {"giocato", r.giocati > 0}});
    json alternative = json::array();
    for (const auto& o : l.alternative) {
        alternative.push_back({{"etichetta", o.etichetta}, {"stato", s(nome(o.stato))}, {"corretta", o.corretta}});
    }
    return {
        {"stato", l.stato},
        {"round", round},
        {"roundCorrente", l.round_corrente},
        {"domanda", l.domanda},
        {"alternative", alternative},
        {"scossa", l.scossa},
        {"statoRound", l.stato_round},
        {"roundConcluso", l.round_concluso},
        {"prese", l.prese},
        {"attesaEsitoMs", l.attesa_esito_ms},
    };
}

json lascossa(const LaScossaPubblico& l) {
    json alternative = json::array();
    for (const auto& o : l.alternative) alternative.push_back({{"etichetta", o.etichetta}, {"stato", s(nome(o.stato))}});
    return {
        {"stato", l.stato},
        {"statoRound", l.stato_round},
        {"domanda", l.domanda},
        {"alternative", alternative},
        {"aperturaMs", l.apertura_ms},
        {"comparsaAlternativaMs", l.comparsa_alternativa_ms},
        {"attesaEsitoMs", l.attesa_esito_ms},
    };
}

json valore(bool scossa, int punti) { return {{"scossa", scossa}, {"punti", punti}}; }

json triello(const std::optional<DomandaTrielloPlancia>& d) {
    if (!d) return nullptr;
    json alternative = json::array();
    for (const auto& o : d->alternative) {
        alternative.push_back({{"etichetta", o.etichetta}, {"stato", s(nome(o.stato))}, {"corretta", o.corretta}});
    }
    return {
        {"testo", d->testo},
        {"alternative", alternative},
        {"valore", valore(d->scossa, d->punti)},
        {"numero", d->numero},
    };
}

json triello(const TrielloPlancia& t) {
    json materie = json::array();
    for (const auto& m : t.materie) {
        materie.push_back({{"nome", m.nome},
                           {"totale", m.totale},
                           {"giocate", m.giocate},
                           {"chiusa", m.chiusa},
                           {"vinta", m.vinta}});
    }
    return {
        {"stato", t.stato},
        {"materie", materie},
        {"materiaCorrente", t.materia_corrente},
        {"domanda", triello(t.domanda)},
        {"anteprima", triello(t.anteprima)},
        {"statoDomanda", t.stato_domanda},
        {"domandaConclusa", t.domanda_conclusa},
        {"attesaEsitoMs", t.attesa_esito_ms},
    };
}

json triello(const TrielloPubblico& t) {
    json materie = json::array();
    for (const auto& m : t.materie) materie.push_back({{"nome", m.nome}, {"chiusa", m.chiusa}});
    json domanda = nullptr;
    if (t.domanda) {
        json alternative = json::array();
        for (const auto& o : t.domanda->alternative) {
            alternative.push_back({{"etichetta", o.etichetta}, {"stato", s(nome(o.stato))}});
        }
        domanda = {
            {"testo", t.domanda->testo},
            {"alternative", alternative},
        };
    }
    return {
        {"stato", t.stato},
        {"statoDomanda", t.stato_domanda},
        {"materie", materie},
        {"materia", t.materia},
        {"valore", t.valore ? valore(t.valore->scossa, t.valore->punti) : json(nullptr)},
        {"domanda", domanda},
        {"aperturaMs", t.apertura_ms},
        {"comparsaAlternativaMs", t.comparsa_alternativa_ms},
        {"attesaEsitoMs", t.attesa_esito_ms},
    };
}

json centos(const std::optional<DomandaCentosPlancia>& d) {
    if (!d) return nullptr;
    return {{"testo", d->testo}, {"risposta", d->risposta}, {"numero", d->numero}};
}

json centos(const CentosPlancia& c) {
    return {
        {"stato", c.stato},
        {"giocate", c.giocate},
        {"totale", c.totale},
        {"manche", c.manche},
        {"domanda", centos(c.domanda)},
        {"anteprima", centos(c.anteprima)},
        {"timerManche", timer(c.timer_manche)},
        {"timerTentativo", timer(c.timer_tentativo)},
        {"tentativoMs", c.tentativo_ms},
        {"avvii", c.avvii},
        {"avviiPerDomanda", c.avvii_per_domanda},
    };
}

json centos(const CentosPubblico& c) {
    return {
        {"stato", c.stato},
        {"domanda", c.domanda ? json(*c.domanda) : json(nullptr)},
        {"manche", c.manche},
        {"timerManche", timer(c.timer_manche)},
        {"timerTentativo", timer(c.timer_tentativo)},
        {"tentativoMs", c.tentativo_ms},
        {"avvii", c.avvii},
        {"avviiPerDomanda", c.avvii_per_domanda},
    };
}

json opzioni(const std::vector<OpzionePubblico>& v) {
    json a = json::array();
    for (const auto& o : v) a.push_back({{"etichetta", o.etichetta}, {"stato", s(nome(o.stato))}});
    return a;
}

json ghigliottina(const GhigliottinaPlancia& g) {
    json round = json::array();
    for (const auto& r : g.round) round.push_back({{"nome", r.nome}, {"totale", r.totale}, {"giocati", r.giocati}});
    json coppie = json::array();
    for (const auto& c : g.coppie) {
        json parole = json::array();
        for (const auto& o : c.parole) {
            parole.push_back({{"etichetta", o.etichetta}, {"stato", s(nome(o.stato))}, {"corretta", o.corretta}});
        }
        coppie.push_back({{"parole", parole}, {"stato", c.stato}});
    }
    return {
        {"stato", g.stato},
        {"round", round},
        {"roundCorrente", g.round_corrente},
        {"parolaFinale", g.parola_finale},
        {"coppie", coppie},
        {"coppiaCorrente", g.coppia_corrente},
        {"coppiaConclusa", g.coppia_conclusa},
        {"paroleTrovate", g.parole_trovate},
        {"timer", timer(g.timer)},
        {"timerMs", g.timer_ms},
        {"attesaEsitoMs", g.attesa_esito_ms},
        {"montepremi", g.montepremi},
        {"montepremiAttuale", g.montepremi_attuale},
    };
}

json ghigliottina(const GhigliottinaPubblico& g) {
    return {
        {"stato", g.stato},
        {"statoCoppia", g.stato_coppia},
        {"numeroCoppie", g.numero_coppie},
        {"numeroCoppia", g.numero_coppia},
        {"coppia", opzioni(g.coppia)},
        {"parole", opzioni(g.parole)},
        {"parolaFinale", g.parola_finale ? json(*g.parola_finale) : json(nullptr)},
        {"timer", timer(g.timer)},
        {"timerMs", g.timer_ms},
        {"attesaEsitoMs", g.attesa_esito_ms},
        {"aperturaCoppiaMs", g.apertura_coppia_ms},
        {"comparsaParolaMs", g.comparsa_parola_ms},
        {"montepremi", g.montepremi ? json(*g.montepremi) : json(nullptr)},
        {"montepremiPrima", g.montepremi_prima},
    };
}

}  // namespace

json a_json(const VistaPlancia& v) {
    json mod = json::array();
    for (const auto& m : v.modalita) {
        json x = modalita(m.id);
        x["disponibile"] = m.disponibile;
        x["giocata"] = m.giocata;
        mod.push_back(std::move(x));
    }
    json ammessi = json::array();
    for (const auto& a : v.ammessi) ammessi.push_back({{"evento", s(nome(a.tipo))}, {"arg", a.arg}});

    json eventi = json::array();
    for (const auto& e : v.ultimi_eventi) {
        json x = evento(e.evento);
        x["seq"] = e.seq;
        eventi.push_back(std::move(x));
    }
    json rifiutati = json::array();
    for (const auto& r : v.ultimi_rifiutati) {
        json x = evento(r.evento);
        x["motivo"] = r.motivo;
        rifiutati.push_back(std::move(x));
    }
    json transizioni = json::array();
    for (const auto& t : v.ultime_transizioni) {
        transizioni.push_back({{"macchina", s(t.macchina)}, {"da", s(t.da)}, {"evento", s(nome(t.evento))}, {"a", s(t.a)}});
    }

    return {
        {"statoSerata", v.stato_serata},
        {"pausa", v.pausa},
        {"blackout", v.blackout},
        {"riquadro", {{"visibile", v.riquadro_visibile}, {"testo", v.riquadro_testo}}},
        {"numeroConcorrenti", v.numero_concorrenti},
        {"contenuti",
         {{"estasCategorie", v.contenuti.estas_categorie},
          {"estasOggetti", v.contenuti.estas_oggetti},
          {"esaFrasi", v.contenuti.esa_frasi},
          {"dateRound", v.contenuti.date_round},
          {"dateDomande", v.contenuti.date_domande},
          {"lascossaRound", v.contenuti.lascossa_round},
          {"trielloMaterie", v.contenuti.triello_materie},
          {"trielloDomande", v.contenuti.triello_domande},
          {"centosDomande", v.contenuti.centos_domande},
          {"ghigliottinaRound", v.contenuti.ghigliottina_round},
          {"duelliParole", v.contenuti.duelli_parole},
          {"concorrenti", v.contenuti.concorrenti}}},
        {"modalita", mod},
        {"modalitaAttiva", v.modalita_attiva ? modalita(*v.modalita_attiva) : json(nullptr)},
        {"statoModalita", v.stato_modalita},
        {"estas", v.estas ? estas(*v.estas) : json(nullptr)},
        {"esa", v.esa ? esa(*v.esa) : json(nullptr)},
        {"date", v.date ? date(*v.date) : json(nullptr)},
        {"lascossa", v.lascossa ? lascossa(*v.lascossa) : json(nullptr)},
        {"triello", v.triello ? triello(*v.triello) : json(nullptr)},
        {"centos", v.centos ? centos(*v.centos) : json(nullptr)},
        {"ghigliottina", v.ghigliottina ? ghigliottina(*v.ghigliottina) : json(nullptr)},
        {"ammessi", ammessi},
        {"debug",
         {{"lunghezzaRegistro", v.lunghezza_registro},
          {"ultimiEventi", eventi},
          {"ultimiRifiutati", rifiutati},
          {"ultimeTransizioni", transizioni}}},
    };
}

json a_json(const VistaPubblico& v) {
    return {
        {"blackout", v.blackout},
        {"riquadro", {{"visibile", v.riquadro_visibile}, {"testo", v.riquadro_testo}}},
        {"modalita", v.modalita ? modalita(*v.modalita) : json(nullptr)},
        {"estas", v.estas ? estas(*v.estas) : json(nullptr)},
        {"esa", v.esa ? esa(*v.esa) : json(nullptr)},
        {"date", v.date ? date(*v.date) : json(nullptr)},
        {"lascossa", v.lascossa ? lascossa(*v.lascossa) : json(nullptr)},
        {"triello", v.triello ? triello(*v.triello) : json(nullptr)},
        {"centos", v.centos ? centos(*v.centos) : json(nullptr)},
        {"ghigliottina", v.ghigliottina ? ghigliottina(*v.ghigliottina) : json(nullptr)},
    };
}

// ------------------------------------------------------------ Duelli

namespace {

json orologio(const OrologioVista& o) {
    return {{"corre", o.corre}, {"residuoMs", o.residuo_ms}, {"partenzaMs", o.partenza_ms}, {"durataMs", o.durata_ms}};
}

json duellante(const std::optional<DuellanteVista>& d) {
    if (!d) return nullptr;
    return {{"nome", d->nome}, {"foto", d->foto}, {"orologio", orologio(d->orologio)}};
}

json esito_duello(const std::optional<EsitoDuelloVista>& e) {
    if (!e) return nullptr;
    return {{"tipo", e->tipo}, {"lato", e->lato}, {"t", e->t_ms}, {"parola", e->parola}};
}

json eventi_debug(const std::vector<EventoRegistrato>& ultimi) {
    json eventi = json::array();
    for (const auto& e : ultimi) {
        json x = evento(e.evento);
        x["seq"] = e.seq;
        eventi.push_back(std::move(x));
    }
    return eventi;
}

}  // namespace

json a_json(const VistaPlanciaDuello& v) {
    json concorrenti = json::array();
    for (const auto& c : v.concorrenti) concorrenti.push_back({{"nome", c.nome}, {"foto", c.foto}});
    json caselle = json::array();
    for (const auto& c : v.caselle) {
        caselle.push_back({{"testo", c.testo}, {"lettera", c.lettera}, {"scoperta", c.scoperta}, {"prossima", c.prossima}});
    }
    json ammessi = json::array();
    for (const auto& a : v.ammessi) ammessi.push_back({{"evento", s(nome(a.tipo))}, {"arg", a.arg}});
    json rifiutati = json::array();
    for (const auto& r : v.ultimi_rifiutati) {
        json x = evento(r.evento);
        x["motivo"] = r.motivo;
        rifiutati.push_back(std::move(x));
    }
    json transizioni = json::array();
    for (const auto& t : v.ultime_transizioni) {
        transizioni.push_back({{"macchina", s(t.macchina)}, {"da", s(t.da)}, {"evento", s(nome(t.evento))}, {"a", s(t.a)}});
    }
    return {
        {"stato", v.stato},
        {"pausa", v.pausa},
        {"concorrenti", concorrenti},
        {"sinistra", duellante(v.sinistra)},
        {"destra", duellante(v.destra)},
        {"indiceSinistra", v.indice_sinistra},
        {"indiceDestra", v.indice_destra},
        {"palla", v.palla},
        {"parola", v.parola},
        {"definizione", v.definizione},
        {"caselle", caselle},
        {"lettere", v.lettere},
        {"scoperte", v.scoperte},
        {"lettera", orologio(v.lettera)},
        {"ultimoEsito", esito_duello(v.ultimo_esito)},
        {"vincitore", v.vincitore},
        {"paroleTotali", v.parole_totali},
        {"paroleGiocate", v.parole_giocate},
        {"orologioMs", v.orologio_ms},
        {"secondaLetteraMs", v.seconda_lettera_ms},
        {"letteraMs", v.lettera_ms},
        {"cambioParolaMs", v.cambio_parola_ms},
        {"ammessi", ammessi},
        {"debug",
         {{"lunghezzaRegistro", v.lunghezza_registro},
          {"ultimiEventi", eventi_debug(v.ultimi_eventi)},
          {"ultimiRifiutati", rifiutati},
          {"ultimeTransizioni", transizioni}}},
    };
}

json a_json(const DuelloPubblico& v) {
    json caselle = json::array();
    for (const auto& c : v.caselle) caselle.push_back({{"testo", c.testo}, {"lettera", c.lettera}});
    return {
        {"stato", v.stato},
        {"pausa", v.pausa},
        {"sinistra", duellante(v.sinistra)},
        {"destra", duellante(v.destra)},
        {"palla", v.palla},
        {"definizione", v.definizione},
        {"caselle", caselle},
        {"ultimoEsito", esito_duello(v.ultimo_esito)},
        {"vincitore", v.vincitore},
        {"cambioParolaMs", v.cambio_parola_ms},
    };
}

}  // namespace lascossa::server
