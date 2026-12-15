// Caricamento e validazione dei dati della serata dalla cartella dati/:
//   config.json               parametri di gioco
//   contenuti/mod1_estas.csv  categoria;oggetto;appartiene
//   contenuti/mod2_esa.csv    indizio1;indizio2;indizio3;soluzione (facoltativo: senza, ESA non ha frasi)
//   contenuti/mod3_date.csv   anno1;anno2;anno3;anno4;domanda;anno_corretto (facoltativo)
//   contenuti/mod4_lascossa.csv  domanda;alt1;…;alt9;sbagliata (facoltativo)
//   contenuti/mod5_triello.csv   materia;domanda;a;b;c;d;corretta;valore (facoltativo)
//   contenuti/mod6_centos.csv    domanda;risposta (facoltativo; anche la colonna risposta è facoltativa)
//   contenuti/mod7_ghigliottina.csv  round;parola_a;parola_b;corretta;soluzione_finale (facoltativo)
//   contenuti/mod8_duelli.csv    parola;definizione (facoltativo: senza, i Duelli non hanno parole)
//   contenuti/concorrenti.csv    nome;foto (facoltativo; foto = nome del file in dati/foto/, anche vuoto)
// Lo storico delle parole dei duelli (dati/duelli/usate.csv) non è un contenuto ma uno stato tra serate:
// lo leggono e lo scrivono leggi_parole_usate() e aggiungi_parola_usata().
// Un errore blocca l'avvio con un messaggio che indica file e riga.
#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "csv.hpp"
#include "lascossa/serata.hpp"

namespace lascossa::server {

// Impostazioni che riguardano il server e non le macchine a stati.
struct Impostazioni {
    std::optional<std::string> pin;  // PIN della plancia; nullopt = nessun PIN (default)
};

struct DatiSerata {
    Configurazione configurazione;
    Contenuti contenuti;
    Impostazioni impostazioni;
    std::vector<std::string> avvisi;  // problemi che non bloccano (es. categoria con pochi oggetti)
};

// Legge config.json. Campi sconosciuti ignorati (servono alle modalità future).
void leggi_config(std::string_view testo, Configurazione& cfg, Impostazioni& imp);

// Colonne: categoria;oggetto;appartiene (si/sì/no). Le categorie seguono l'ordine del file.
std::vector<CategoriaEstas> leggi_estas(const TabellaCsv& t, std::string_view nome_file,
                                        std::vector<std::string>& avvisi);

// Colonne: indizio1;indizio2;indizio3;soluzione, tutte obbligatorie. Le frasi seguono l'ordine del file.
std::vector<FraseEsa> leggi_esa(const TabellaCsv& t, std::string_view nome_file, std::vector<std::string>& avvisi);

// Colonne: anno1;anno2;anno3;anno4;domanda;anno_corretto. Le righe con gli stessi 4 anni, nello
// stesso ordine, formano un round (il nome del round sono i suoi anni). Round nell'ordine del file.
std::vector<RoundDate> leggi_date(const TabellaCsv& t, std::string_view nome_file, std::vector<std::string>& avvisi);

// Colonne: domanda;alt1;…;alt9;sbagliata (numero 1-9 dell'alternativa sbagliata, la scossa).
// Una riga = un round, nell'ordine del file; le alternative restano nell'ordine delle colonne.
std::vector<RoundScossa> leggi_lascossa(const TabellaCsv& t, std::string_view nome_file,
                                        std::vector<std::string>& avvisi);

// Colonne: materia;domanda;a;b;c;d;corretta (a-d);valore (intero positivo o SCOSSA). Le righe con la
// stessa materia formano un round, nell'ordine in cui la materia compare; domande nell'ordine del file.
std::vector<MateriaTriello> leggi_triello(const TabellaCsv& t, std::string_view nome_file,
                                         std::vector<std::string>& avvisi);

// Colonne: domanda (obbligatoria); risposta (facoltativa, anche come colonna: la vede solo la plancia).
// Domande nell'ordine del file.
std::vector<DomandaCentos> leggi_centos(const TabellaCsv& t, std::string_view nome_file,
                                        std::vector<std::string>& avvisi);

// Colonne: round;parola_a;parola_b;corretta (a/b);soluzione_finale. Le righe con lo stesso round
// formano un round (una riga = una coppia, nell'ordine del file); la soluzione finale va ripetuta su
// ogni riga e deve essere la stessa. Round nell'ordine in cui compaiono.
std::vector<RoundGhigliottina> leggi_ghigliottina(const TabellaCsv& t, std::string_view nome_file,
                                                  std::vector<std::string>& avvisi);

// Colonne: parola;definizione, entrambe obbligatorie. Una parola ripetuta è scartata con un avviso
// (lo storico le distingue per testo); una parola senza lettere da indovinare è un errore.
std::vector<ParolaDuello> leggi_duelli(const TabellaCsv& t, std::string_view nome_file,
                                       std::vector<std::string>& avvisi);

// Colonne: nome (obbligatorio); foto (facoltativa, anche come colonna: nome del file in dati/foto/).
std::vector<Concorrente> leggi_concorrenti(const TabellaCsv& t, std::string_view nome_file,
                                           std::vector<std::string>& avvisi);

// Carica config e contenuti. Le foto dei concorrenti che non esistono in cartella/foto/ sono tolte
// con un avviso (il pubblico mostra le iniziali).
DatiSerata carica_dati(const std::filesystem::path& cartella);

// Storico delle parole dei duelli: un file CSV modificabile a mano (parola;data), valido tra serate.
// Si legge solo la prima colonna; l'intestazione "parola" e le righe vuote si saltano. File assente = vuoto.
std::vector<std::string> leggi_parole_usate(const std::filesystem::path& file);
// Aggiunge una parola in fondo (crea cartella e file con l'intestazione se mancano) e svuota su disco.
void aggiungi_parola_usata(const std::filesystem::path& file, const std::string& parola, std::string_view data);

std::string leggi_file(const std::filesystem::path& p);

}  // namespace lascossa::server
