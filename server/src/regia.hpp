// Regia: il protocollo client-server senza la rete.
//
// Riceve i messaggi JSON dei client (identificati da un numero) e restituisce i messaggi da
// inviare. Possiede le due partite (serata e duelli, deciso il 15/12) e i loro registri su file.
// Il codice di rete (main.cpp, Crow) si limita a consegnare i messaggi: così il protocollo si testa
// senza aprire socket.
//
// Messaggi (vedi documento di architettura, "Protocollo tra client e server"):
//   client -> server  hello {ruolo, pin?}   event {id, evento, arg?, testo?}   ping
//   server -> client  snapshot / update {seq, oraServer, vista}   ack {id} / reject {id, motivo}   pong
// Ruoli: plancia e pubblico (serata), plancia-duello e pubblico-duello (duelli). Solo le plance
// inviano eventi, ognuna alla sua partita. I pubblici ricevono solo la propria vista.
#pragma once

#include <cstdint>
#include <deque>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

#include <nlohmann/json.hpp>

#include "dati.hpp"
#include "lascossa/duello.hpp"
#include "lascossa/partita.hpp"
#include "registro_file.hpp"

namespace lascossa::server {

using IdClient = std::uint64_t;

struct Uscita {
    IdClient destinatario;
    std::string testo;
};

// Comando gestito dal server fuori dalle macchine a stati: ricarica i dati e apre un registro nuovo.
// Ammesso solo nella lobby o a serata chiusa, per non perdere una partita con un clic sbagliato.
inline constexpr std::string_view kNuovaPartita = "NUOVA_PARTITA";

class Regia {
public:
    // Carica i dati e riprende l'ultima partita non chiusa, con i suoi duelli (a meno che nuova = true).
    // Lancia ErroreDati se i dati non sono validi.
    Regia(std::filesystem::path cartella_dati, bool nuova);

    void connesso(IdClient c);
    void disconnesso(IdClient c);
    std::vector<Uscita> messaggio(IdClient c, std::string_view testo, std::int64_t ora_ms);

    // Timer di gioco di entrambe le partite. Il server richiama scadenza() quando arriva l'ora di
    // prossima_scadenza(): ogni timer davvero scaduto entra come TIMER_SCADUTO (registro, poi viste a tutti).
    std::optional<std::int64_t> prossima_scadenza() const;
    std::vector<Uscita> scadenza(std::int64_t ora_ms);

    const Partita& partita() const { return *partita_; }
    const PartitaDuello& partita_duello() const { return *duello_; }
    const std::vector<std::string>& avvisi() const { return avvisi_; }
    std::filesystem::path file_registro() const { return registro_->file(); }
    const std::filesystem::path& file_registro_duelli() const { return file_duelli_; }
    const std::filesystem::path& file_parole_usate() const { return file_usate_; }

private:
    enum class Ruolo { Nessuno, Plancia, Pubblico, PlanciaDuello, PubblicoDuello };

    void apri_partita(DatiSerata dati, bool nuova);
    void apri_duelli(bool riprendi);
    std::vector<Uscita> su_hello(IdClient c, const nlohmann::json& m, std::int64_t ora);
    std::vector<Uscita> su_evento(IdClient c, const nlohmann::json& m, std::int64_t ora);
    std::vector<Uscita> su_nuova_partita(IdClient c, const std::string& id, std::int64_t ora);
    // Scrive nell'evento del duello la parola nuova (a caso tra quelle mai usate) e il seme delle lettere.
    // Restituisce un motivo di rifiuto, o una stringa vuota.
    std::string prepara_evento_duello(Evento& e);
    // Aggiunge allo storico le parole andate in onda che non ci sono ancora (anche dopo un crash).
    void brucia_parole();
    std::vector<std::string> parole_disponibili() const;
    bool serata_timer_corre() const { return partita_->serata().prossima_scadenza().has_value(); }
    RegistroSuFile& registro_duelli();

    nlohmann::json vista(Ruolo r) const;
    std::string messaggio_vista(std::string_view tipo, Ruolo r, std::int64_t ora) const;
    std::vector<Uscita> a_tutti(std::int64_t ora);
    bool gia_visto(const std::string& id) const;
    void ricorda(const std::string& id);
    std::string stato_corrente() const;
    std::string stato_duello() const;

    std::filesystem::path cartella_dati_;
    Impostazioni impostazioni_;
    std::unique_ptr<Partita> partita_;
    std::optional<RegistroSuFile> registro_;
    std::unique_ptr<PartitaDuello> duello_;
    std::filesystem::path file_duelli_;
    std::optional<RegistroSuFile> registro_duelli_;  // si crea al primo evento del duello
    std::filesystem::path file_usate_;
    std::vector<std::string> usate_;  // storico delle parole dei duelli (dati/duelli/usate.csv)
    std::mt19937 caso_{std::random_device{}()};
    std::vector<std::string> avvisi_;
    std::map<IdClient, Ruolo> client_;
    std::uint64_t seq_ = 0;  // versione della vista, cresce a ogni aggiornamento
    std::deque<std::string> id_recenti_;
    std::unordered_set<std::string> id_visti_;
};

}  // namespace lascossa::server
