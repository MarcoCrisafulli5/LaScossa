// Proiezioni dello stato: ciò che ogni schermo può vedere.
//
// Il server calcola due viste dalla stessa Partita:
// - VistaPlancia: tutto, comprese soluzioni, eventi ammessi e dati di debug.
// - VistaPubblico: solo ciò che la sala può vedere.
//
// La separazione è garantita dai tipi: le struct del pubblico non hanno campi per la
// soluzione, quindi una soluzione non può arrivare al browser del pubblico per errore.
// La soluzione compare nel pubblico solo come stato di un'opzione già giudicata o rivelata.
#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "lascossa/ciclo_domanda.hpp"
#include "lascossa/duello.hpp"
#include "lascossa/esito.hpp"
#include "lascossa/eventi.hpp"
#include "lascossa/partita.hpp"

namespace lascossa {

// Stato grafico di un'opzione (regola giallo -> verde/rosso, RC-06).
enum class StatoOpzione {
    Neutra,
    Selezionata,  // giallo: scelta del concorrente, non ancora confermata
    Giusta,       // verde: confermata e corretta
    Sbagliata,    // rosso: confermata e sbagliata (resta rossa nelle modalità con riprova)
    Soluzione,    // rivelata dal conduttore senza risposta giusta
};

std::string_view nome(StatoOpzione s);

// Timer di gioco per i browser, che disegnano il conto alla rovescia da soli con l'ora del server:
// se corre, tempo che manca = scadenza_ms - ora; altrimenti residuo_ms. Il conto alla rovescia
// visibile è al massimo durata_ms; la parte iniziale (totale_ms - durata_ms) è il ritardo prima
// che parta (in ESA: gli indizi). Uguale per plancia e pubblico.
struct TimerVista {
    std::string stato;  // "spento", "corre", "pausa", "fermo", "scaduto"
    std::int64_t durata_ms = 0;
    std::int64_t totale_ms = 0;
    std::int64_t scadenza_ms = 0;  // ora del server; valida se stato == "corre"
    std::int64_t residuo_ms = 0;   // tempo che mancava alla scadenza, se non corre
};

// ---------------------------------------------------------------- pubblico

struct OpzionePubblico {
    std::string etichetta;
    StatoOpzione stato = StatoOpzione::Neutra;
};

struct EstasPubblico {
    std::string stato;      // stato della macchina Estas: decide quale schermata disegnare
    std::string categoria;  // vuota finché non si sceglie una categoria
    std::string oggetto;    // vuoto se nessun oggetto è in gioco
    std::vector<OpzionePubblico> opzioni;
    int attesa_esito_ms = 0;  // da config: quanto resta gialla un'opzione appena giudicata
};

// ESA: gli indizi arrivano tutti, li svela il browser uno ogni lettura_indizio_ms seguendo il timer.
// La frase c'è solo quando è stata indovinata o rivelata: allo scadere del tempo no (20/12).
struct EsaPubblico {
    std::string stato;  // stato della macchina ESA
    std::vector<std::string> indizi;  // vuoto in AttesaFrase e Finita
    std::string frase;                // vuota finché la soluzione non può essere mostrata
    std::string definizione;  // della frase in arrivo o in gioco (30/12): non è la soluzione, la sostituisce la frase
    TimerVista timer;
    std::int64_t lettura_indizio_ms = 0;
    std::int64_t risposta_ms = 0;  // durata del timer di risposta: prima della frase la barra è piena e ferma (29/12)
};

// Date: gli anni del round (con lo stato grafico) e la domanda in gioco. Nessun campo dice quale
// anno è giusto: lo si vede solo quando è giudicato (verde) o rivelato.
struct DatePubblico {
    std::string stato;  // stato della macchina Date
    std::vector<OpzionePubblico> anni;  // vuoto se nessun round è aperto
    std::string domanda;                // vuota finché la domanda non è in gioco
    std::int64_t apertura_round_ms = 0;  // ora del server: da qui gli anni compaiono uno alla volta
    int comparsa_anno_ms = 0;            // da config
    int attesa_esito_ms = 0;             // da config: quanto resta giallo un anno appena giudicato
};

// La Scossa: la domanda e, con il round in gioco, le 9 alternative. Nessun campo dice quale è la
// scossa: la si vede solo quando qualcuno la prende (sbagliata) o a round finito (soluzione).
struct LaScossaPubblico {
    std::string stato;        // stato della macchina LaScossa
    std::string stato_round;  // stato del ciclo del round (Aperto, Selezionata, Superato, Scossa, Rivelato)
    std::string domanda;      // vuota se nessun round è aperto
    std::vector<OpzionePubblico> alternative;  // vuoto finché le alternative non vanno in onda
    std::int64_t apertura_ms = 0;              // ora del server: da qui compaiono una alla volta
    int comparsa_alternativa_ms = 0;           // da config
    int attesa_esito_ms = 0;                   // da config
};

// Triello: la materia scelta con il valore della sua domanda e, con la domanda in onda, testo e 4
// alternative. Il valore va in onda con la materia, prima della domanda (29/12; fino ad allora solo con la
// domanda): non è una soluzione. La domanda c'è solo da quando va in onda.
// Nessun campo dice quale alternativa è giusta: la si vede solo quando è giudicata o rivelata.
struct MateriaPubblico {
    std::string nome;
    bool chiusa = false;
};

struct ValorePubblico {
    bool scossa = false;  // la scossa
    int punti = 0;        // valore in punti, se non è la scossa
};

struct DomandaTrielloPubblico {
    std::string testo;
    std::vector<OpzionePubblico> alternative;
};

struct TrielloPubblico {
    std::string stato;           // stato della macchina Triello
    std::string stato_domanda;   // stato del ciclo della domanda in onda, vuoto altrimenti
    std::vector<MateriaPubblico> materie;
    std::string materia;         // vuota se nessuna materia è scelta
    std::optional<ValorePubblico> valore;           // della domanda in arrivo (AttesaDomanda) o in onda
    std::optional<DomandaTrielloPubblico> domanda;  // solo da quando va in onda
    std::int64_t apertura_ms = 0;     // ora del server: da qui le alternative compaiono una alla volta
    int comparsa_alternativa_ms = 0;  // da config
    int attesa_esito_ms = 0;          // da config
};

// Centos: solo la domanda in onda e i due timer. Né la risposta né la domanda successiva hanno un
// campo: la sala vede una domanda alla volta e la risposta la dicono i conduttori.
struct CentosPubblico {
    std::string stato;                    // stato della macchina Centos
    std::optional<std::string> domanda;   // solo in InCorso
    int manche = 0;
    TimerVista timer_manche;
    TimerVista timer_tentativo;           // "spento" = pieno e fermo, in attesa dei conduttori
    std::int64_t tentativo_ms = 0;        // durata dei 5 s, per disegnarli pieni quando sono spenti
    int avvii = 0;                        // avvii dei 5 s sulla domanda in onda
    int avvii_per_domanda = 0;
};

// Ghigliottina: la coppia in onda e la colonna delle parole già trovate o rivelate (una per coppia
// conclusa). Nessun campo dice quale parola della coppia è giusta prima della conferma, né qual è la
// parola finale: `parola_finale` c'è solo dopo "Rivela la parola finale". Il montepremi è solo grafica (30/12).
struct GhigliottinaPubblico {
    std::string stato;          // stato della macchina Ghigliottina
    std::string stato_coppia;   // stato del ciclo della coppia in onda, vuoto altrimenti
    std::size_t numero_coppie = 0;  // caselle della colonna; 0 se nessun round è aperto
    std::size_t numero_coppia = 0;  // posizione della coppia in onda, da 1; 0 se nessuna
    std::vector<OpzionePubblico> coppia;   // le due parole in onda, vuoto fuori da CoppiaInGioco
    std::vector<OpzionePubblico> parole;   // colonna: giusta (scelta) o soluzione (rivelata)
    std::optional<std::string> parola_finale;  // solo in Rivelata
    TimerVista timer;
    std::int64_t timer_ms = 0;  // durata del timer, per disegnarlo pieno quando è spento
    int attesa_esito_ms = 0;    // da config
    std::int64_t apertura_coppia_ms = 0;  // ora del server: da qui entrano le due parole, una dopo l'altra
    int comparsa_parola_ms = 0;           // da config
    // In euro, già dimezzato per le parole sbagliate del round; nullopt se la plancia non l'ha impostato o
    // nessun round è aperto. `montepremi_prima` non conta la coppia in onda: resta a schermo fino al taglio.
    std::optional<std::int64_t> montepremi;
    std::int64_t montepremi_prima = 0;
};

struct VistaPubblico {
    bool blackout = false;
    bool riquadro_visibile = false;
    std::string riquadro_testo;
    std::optional<IdModalita> modalita;  // nullopt: schermata di attesa con il logo
    std::optional<EstasPubblico> estas;
    std::optional<EsaPubblico> esa;
    std::optional<DatePubblico> date;
    std::optional<LaScossaPubblico> lascossa;
    std::optional<TrielloPubblico> triello;
    std::optional<CentosPubblico> centos;
    std::optional<GhigliottinaPubblico> ghigliottina;
};

// ---------------------------------------------------------------- plancia

struct EventoAmmesso {
    TipoEvento tipo;
    int arg = -1;
};

struct ModalitaPlancia {
    IdModalita id;
    bool disponibile = false;  // macchina a stati implementata
    bool giocata = false;      // già giocata in questa serata
};

struct CategoriaPlancia {
    std::string nome;
    std::size_t totale = 0;
    std::size_t giocati = 0;
};

struct OpzionePlancia {
    std::string etichetta;
    StatoOpzione stato = StatoOpzione::Neutra;
    bool corretta = false;  // la plancia vede sempre la soluzione
};

struct EstasPlancia {
    std::string stato;  // stato della macchina Estas
    std::vector<CategoriaPlancia> categorie;
    int categoria_corrente = -1;
    std::optional<std::string> oggetto;
    std::optional<bool> oggetto_appartiene;
    // Il prossimo oggetto, solo per i conduttori: in AttesaOggetto quello di "Mostra oggetto", in
    // OggettoInGioco quello di "Prossimo oggetto" (assente sull'ultimo della categoria).
    std::optional<std::string> anteprima;
    std::optional<bool> anteprima_appartiene;
    std::string stato_domanda;  // vuoto se nessun oggetto è in gioco
    bool domanda_conclusa = false;
    std::vector<OpzionePlancia> opzioni;
    int attesa_esito_ms = 0;  // da config: la plancia blocca "prossimo" finché il pubblico non colora
};

struct FrasePlancia {
    std::vector<std::string> indizi;
    std::string soluzione;
    std::string definizione;  // facoltativa (30/12)
};

struct EsaPlancia {
    std::string stato;  // stato della macchina ESA
    std::size_t giocate = 0;
    std::size_t totale = 0;
    std::optional<FrasePlancia> frase;      // in gioco o appena conclusa
    std::optional<FrasePlancia> anteprima;  // in AttesaFrase: la prossima, solo per i conduttori
    TimerVista timer;
    std::int64_t lettura_indizio_ms = 0;
};

struct DomandaDatePlancia {
    std::string testo;
    std::string anno_corretto;
};

struct DatePlancia {
    std::string stato;  // stato della macchina Date
    std::vector<CategoriaPlancia> round;  // nome = i 4 anni; giocati = domande portate in gioco
    int round_corrente = -1;
    std::vector<OpzionePlancia> anni;  // del round corrente; `corretta` per la domanda in gioco o in arrivo
    std::optional<DomandaDatePlancia> domanda;    // in gioco
    std::optional<DomandaDatePlancia> anteprima;  // in AttesaDomanda: la prossima, solo per i conduttori
    std::string stato_domanda;  // vuoto se nessuna domanda è in gioco
    bool domanda_conclusa = false;
    int attesa_esito_ms = 0;
};

struct LaScossaPlancia {
    std::string stato;  // stato della macchina LaScossa
    std::vector<CategoriaPlancia> round;  // nome = la domanda; totale = 1, giocati = 0 o 1
    int round_corrente = -1;
    std::string domanda;  // del round aperto (in attesa o in gioco)
    // Del round aperto, anche in attesa: `corretta` è falso solo per la scossa.
    std::vector<OpzionePlancia> alternative;
    int scossa = -1;           // indice della scossa nel round aperto
    std::string stato_round;   // vuoto se il round non è in gioco
    bool round_concluso = false;
    int prese = 0;             // alternative giuste già trovate (su 8)
    int attesa_esito_ms = 0;
};

struct MateriaTrielloPlancia {
    std::string nome;
    std::size_t totale = 0;   // domande della materia
    std::size_t giocate = 0;  // domande già andate in onda
    bool chiusa = false;
    bool vinta = false;       // chiusa con la risposta giusta
};

struct DomandaTrielloPlancia {
    std::string testo;
    std::vector<OpzionePlancia> alternative;  // `corretta` vero per l'alternativa giusta
    bool scossa = false;
    int punti = 0;
    std::size_t numero = 0;  // posizione nella materia, da 1
};

struct TrielloPlancia {
    std::string stato;  // stato della macchina Triello
    std::vector<MateriaTrielloPlancia> materie;
    int materia_corrente = -1;
    std::optional<DomandaTrielloPlancia> domanda;    // in onda (in gioco o a materia appena chiusa)
    std::optional<DomandaTrielloPlancia> anteprima;  // in AttesaDomanda: la prossima, solo per i conduttori
    std::string stato_domanda;  // vuoto se nessuna domanda è in onda
    bool domanda_conclusa = false;
    int attesa_esito_ms = 0;
};

struct DomandaCentosPlancia {
    std::string testo;
    std::string risposta;  // vuota se il CSV non la riporta
    std::size_t numero = 0;  // posizione nel file, da 1
};

struct CentosPlancia {
    std::string stato;  // stato della macchina Centos
    std::size_t giocate = 0;
    std::size_t totale = 0;
    int manche = 0;
    std::optional<DomandaCentosPlancia> domanda;    // in onda
    std::optional<DomandaCentosPlancia> anteprima;  // la prossima, solo per i conduttori
    TimerVista timer_manche;
    TimerVista timer_tentativo;
    std::int64_t tentativo_ms = 0;
    int avvii = 0;
    int avvii_per_domanda = 0;
};

struct CoppiaGhigliottinaPlancia {
    std::vector<OpzionePlancia> parole;  // `corretta` vero per la parola giusta
    std::string stato;                   // stato del suo ciclo; vuoto se non è ancora andata in onda
};

struct GhigliottinaPlancia {
    std::string stato;  // stato della macchina Ghigliottina
    std::vector<CategoriaPlancia> round;  // nome dal CSV; totale = coppie, giocati = coppie andate in onda
    int round_corrente = -1;
    std::string parola_finale;  // del round aperto, anche in attesa
    std::vector<CoppiaGhigliottinaPlancia> coppie;  // tutte le coppie del round aperto
    int coppia_corrente = -1;     // indice della coppia in gioco
    bool coppia_conclusa = false;
    std::size_t parole_trovate = 0;
    TimerVista timer;
    std::int64_t timer_ms = 0;
    int attesa_esito_ms = 0;
    std::int64_t montepremi = 0;          // impostato dalla plancia (0 = nessuno), solo grafica (30/12)
    std::int64_t montepremi_attuale = 0;  // dimezzato per le parole sbagliate del round aperto
};

// Riepilogo dei contenuti caricati, mostrato in plancia prima di iniziare.
struct RiepilogoContenuti {
    std::size_t estas_categorie = 0;
    std::size_t estas_oggetti = 0;
    std::size_t esa_frasi = 0;
    std::size_t date_round = 0;
    std::size_t date_domande = 0;
    std::size_t lascossa_round = 0;
    std::size_t triello_materie = 0;
    std::size_t triello_domande = 0;
    std::size_t centos_domande = 0;
    std::size_t ghigliottina_round = 0;
    std::size_t duelli_parole = 0;  // partita a parte, contati qui per la Lobby
    std::size_t concorrenti = 0;
};

struct EventoRegistrato {
    std::size_t seq = 0;  // posizione nel registro, da 1
    Evento evento;
};

struct VistaPlancia {
    std::string stato_serata;
    bool pausa = false;
    bool blackout = false;
    bool riquadro_visibile = false;
    std::string riquadro_testo;
    int numero_concorrenti = 0;
    RiepilogoContenuti contenuti;
    std::vector<ModalitaPlancia> modalita;
    std::optional<IdModalita> modalita_attiva;
    std::string stato_modalita;
    std::optional<EstasPlancia> estas;
    std::optional<EsaPlancia> esa;
    std::optional<DatePlancia> date;
    std::optional<LaScossaPlancia> lascossa;
    std::optional<TrielloPlancia> triello;
    std::optional<CentosPlancia> centos;
    std::optional<GhigliottinaPlancia> ghigliottina;
    std::vector<EventoAmmesso> ammessi;

    // debug
    std::size_t lunghezza_registro = 0;
    std::vector<EventoRegistrato> ultimi_eventi;     // più recenti in fondo
    std::vector<EventoRifiutato> ultimi_rifiutati;   // più recenti in fondo
    std::vector<Transizione> ultime_transizioni;     // più recenti in fondo
};

// Eventi che la serata accetterebbe adesso, con gli argomenti possibili.
// Calcolati provando ogni evento su una copia della serata: la plancia abilita
// solo questi pulsanti, senza avere logica di gioco nel browser.
std::vector<EventoAmmesso> eventi_ammessi(const Partita& p);

VistaPlancia vista_plancia(const Partita& p, std::size_t quanti_debug = 20);
VistaPubblico vista_pubblico(const Partita& p);

// ---------------------------------------------------------------- duelli (partita a parte, 15/12)

// Orologio a scalare per i browser: se corre, resta min(residuo_ms, residuo_ms - (ora - partenza_ms));
// prima di partenza_ms (cambio parola) resta fermo su residuo_ms. Altrimenti residuo_ms.
struct OrologioVista {
    bool corre = false;
    std::int64_t residuo_ms = 0;
    std::int64_t partenza_ms = 0;
    std::int64_t durata_ms = 0;  // tempo pieno (da config), per la barra
};

struct DuellanteVista {
    std::string nome;
    std::string foto;  // nome del file in dati/foto/ (servito su /foto/), vuoto se manca
    OrologioVista orologio;
};

// L'ultima risposta o rivela. `parola` c'è solo per una parola già chiusa (giusta o rivelata).
struct EsitoDuelloVista {
    std::string tipo;  // "giusta", "sbagliata", "rivelata"
    int lato = -1;
    std::int64_t t_ms = 0;
    std::string parola;
};

// Una casella della parola sul pubblico: il carattere solo se è visibile (scoperto, non da indovinare
// o parola chiusa), altrimenti vuota. Il pubblico non riceve mai la parola intera prima della fine.
struct CasellaPubblico {
    std::string testo;
    bool lettera = true;  // falso per spazi, apostrofi e punteggiatura
};

struct DuelloPubblico {
    std::string stato;  // stato della macchina Duello
    bool pausa = false;
    std::optional<DuellanteVista> sinistra;
    std::optional<DuellanteVista> destra;
    int palla = -1;
    std::string definizione;  // vuota prima del "Via"
    std::vector<CasellaPubblico> caselle;
    std::optional<EsitoDuelloVista> ultimo_esito;
    int vincitore = -1;
    int cambio_parola_ms = 0;
};

struct CasellaPlancia {
    std::string testo;     // sempre il carattere: la plancia vede la parola intera
    bool lettera = true;
    bool scoperta = false;  // visibile sul pubblico
    bool prossima = false;  // la prossima lettera che si scoprirà
};

struct VistaPlanciaDuello {
    std::string stato;
    bool pausa = false;
    std::vector<Concorrente> concorrenti;
    std::optional<DuellanteVista> sinistra;
    std::optional<DuellanteVista> destra;
    int indice_sinistra = -1;  // in concorrenti
    int indice_destra = -1;
    int palla = -1;
    std::string parola;
    std::string definizione;
    std::vector<CasellaPlancia> caselle;
    std::size_t lettere = 0;   // da indovinare
    std::size_t scoperte = 0;
    OrologioVista lettera;     // conto alla prossima lettera
    std::optional<EsitoDuelloVista> ultimo_esito;
    int vincitore = -1;
    std::size_t parole_totali = 0;   // nel CSV
    std::size_t parole_giocate = 0;  // in questa partita
    int orologio_ms = 0;
    int seconda_lettera_ms = 0;
    int lettera_ms = 0;
    int cambio_parola_ms = 0;
    std::vector<EventoAmmesso> ammessi;

    // debug
    std::size_t lunghezza_registro = 0;
    std::vector<EventoRegistrato> ultimi_eventi;
    std::vector<EventoRifiutato> ultimi_rifiutati;
    std::vector<Transizione> ultime_transizioni;
};

// Come eventi_ammessi() per la serata. Per gli eventi che mettono in onda una parola (MOSTRA_DOMANDA,
// CONFERMA_GIUSTA, RIVELA) la prova usa una parola ancora disponibile, come farebbe il server.
std::vector<EventoAmmesso> eventi_ammessi(const PartitaDuello& p);

VistaPlanciaDuello vista_plancia(const PartitaDuello& p, std::size_t quanti_debug = 20);
DuelloPubblico vista_pubblico(const PartitaDuello& p);

}  // namespace lascossa
