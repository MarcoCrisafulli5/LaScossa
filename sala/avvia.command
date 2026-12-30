#!/bin/bash
# Avvio della serata sul Mac della sala: doppio clic in Finder.
#
# 1. apre Docker Desktop, ricostruisce l'immagine se il codice è cambiato (docker compose build: con la cache di
#    Docker, a codice invariato bastano pochi secondi) e avvia il server (docker compose up -d);
# 2. apre plancia e soundboard nel Firefox di tutti i giorni;
# 3. apre gli schermi del pubblico (serata e duello, in due schede) in un Firefox a parte, con un profilo
#    suo in cui l'audio può partire senza clic (media.autoplay.default = 0 nel suo user.js). In sala si
#    passa dall'uno all'altro cambiando scheda.
#
# Rilanciarlo non fa danni: il server già avviato resta com'è e la partita continua dal registro.

set -u

PORTA=8080                        # la stessa di docker-compose.yml
INDIRIZZO="http://localhost:$PORTA"
PROFILO="$HOME/.lascossa-firefox" # profilo del Firefox del proiettore, separato da quello di tutti i giorni
ATTESA_DOCKER_S=120
ATTESA_SERVER_S=180               # margine largo: dopo la build il server parte in pochi secondi

# Schermo intero senza barre (modalità kiosk) sul monitor indicato, contando da 0: per esempio 1 per il
# proiettore come secondo schermo. Vuoto = finestra normale, da portare a schermo intero con Ctrl+Cmd+F.
# Da provare in sala: dal kiosk si esce solo chiudendo Firefox (Cmd+Q).
MONITOR_KIOSK=""

# Aperto dal Finder il Terminale non sempre ha nel PATH il comando docker di Docker Desktop.
export PATH="$PATH:/usr/local/bin:/opt/homebrew/bin:$HOME/.docker/bin"

errore() {
  echo
  echo "ERRORE: $1"
  echo "Premi Invio per chiudere."
  read -r
  exit 1
}

aspetta() { # aspetta <secondi> <comando...>: vero appena il comando riesce, falso allo scadere
  local limite=$1
  shift
  for ((i = 0; i < limite; i++)); do
    "$@" >/dev/null 2>&1 && return 0
    sleep 1
  done
  return 1
}

# Indirizzi con cui gli altri dispositivi della stessa rete raggiungono il server: l'IP del Mac sull'interfaccia
# della rotta predefinita (Wi-Fi o cavo) e il nome .local che macOS annuncia da solo (Bonjour), che resta
# valido anche se il router cambia l'IP. Stampa un testo pronto da mostrare.
indirizzi_rete() {
  local interfaccia ip nome
  interfaccia=$(route -n get default 2>/dev/null | awk '/interface:/ {print $2}')
  ip=""
  [ -n "$interfaccia" ] && ip=$(ipconfig getifaddr "$interfaccia" 2>/dev/null)
  [ -z "$ip" ] && ip=$(ipconfig getifaddr en0 2>/dev/null || ipconfig getifaddr en1 2>/dev/null)
  nome=$(scutil --get LocalHostName 2>/dev/null)

  echo "Da un altro dispositivo sulla stessa rete (porta $PORTA aperta nel firewall del Mac):"
  if [ -n "$ip" ]; then
    echo "  Pubblico:    http://$ip:$PORTA/pubblico"
    echo "  Duello:      http://$ip:$PORTA/pubblico-duello"
    echo "  Plancia:     http://$ip:$PORTA/plancia"
    if [ -n "$nome" ]; then
      echo "  Oppure, con il nome del Mac: http://$nome.local:$PORTA/pubblico (e le altre pagine)"
    fi
  else
    echo "  il Mac non è collegato a nessuna rete: gli schermi funzionano solo qui."
  fi
}

# Preferenze del profilo del proiettore, riscritte a ogni avvio: Firefox legge user.js quando parte.
scrivi_preferenze() {
  mkdir -p "$PROFILO" || errore "non riesco a creare il profilo $PROFILO"
  cat >"$PROFILO/user.js" <<'PREFERENZE'
// Scritto da sala/avvia.command a ogni avvio: le modifiche a mano si perdono.
// Audio senza clic: 0 = consenti audio e video, anche Web Audio (il motore dei suoni del pubblico).
user_pref("media.autoplay.default", 0);
user_pref("media.autoplay.blocking_policy", 0);
user_pref("media.autoplay.block-webaudio", false);
// Niente pagine di benvenuto, avvisi o ripristini davanti alla sala.
user_pref("browser.shell.checkDefaultBrowser", false);
user_pref("browser.aboutwelcome.enabled", false);
user_pref("startup.homepage_welcome_url", "");
user_pref("startup.homepage_welcome_url.additional", "");
user_pref("browser.startup.homepage_override.mstone", "ignore");
user_pref("datareporting.policy.dataSubmissionPolicyBypassNotification", true);
user_pref("browser.sessionstore.resume_from_crash", false);
user_pref("browser.tabs.warnOnClose", false);
user_pref("browser.warnOnQuit", false);
PREFERENZE
}

cd "$(dirname "$0")/.." || errore "cartella del progetto non trovata"
[ -f docker-compose.yml ] || errore "docker-compose.yml non è nella cartella sopra sala/ ($(pwd))"

command -v docker >/dev/null || errore "Docker non è installato (serve Docker Desktop)"
open -Ra Firefox 2>/dev/null || errore "Firefox non è installato"

echo "Avvio Docker Desktop..."
open -a Docker
aspetta "$ATTESA_DOCKER_S" docker info || errore "Docker Desktop non ha risposto entro $ATTESA_DOCKER_S secondi"

# La cache di Docker rifà solo i passaggi i cui file sono cambiati: dopo un git pull o una modifica senza
# rilascio (stesso tag) l'immagine si aggiorna da sola. Se la build fallisce si parte con l'immagine che c'è.
echo "Controllo l'immagine (se il codice è cambiato la ricostruisco: qualche minuto)..."
if ! docker compose build; then
  echo
  echo "ATTENZIONE: la ricostruzione non è riuscita, avvio l'immagine che c'è già (il codice potrebbe essere vecchio)."
  echo
fi

echo "Avvio il server..."
# Se l'immagine è cambiata compose ricrea il container; altrimenti lo lascia acceso e la partita continua.
docker compose up -d --no-build || errore "docker compose up non è riuscito (vedi sopra)"
aspetta "$ATTESA_SERVER_S" curl -fs "$INDIRIZZO/plancia" ||
  errore "il server non risponde su $INDIRIZZO (docker compose logs per vedere perché)"

# Con il Firefox del proiettore già aperto non si apre nulla: "open -a Firefox" potrebbe mandare la plancia
# proprio lì, sul proiettore.
if pgrep -f "lascossa-firefox" >/dev/null; then
  echo "Il Firefox del proiettore è già aperto: lascio le finestre come sono."
else
  echo "Apro plancia e soundboard..."
  open -a Firefox "$INDIRIZZO/plancia" "$INDIRIZZO/plancia-suoni"

  echo "Apro gli schermi del pubblico..."
  scrivi_preferenze
  kiosk=()
  [ -n "$MONITOR_KIOSK" ] && kiosk=(--kiosk --kiosk-monitor "$MONITOR_KIOSK")
  # ${kiosk[@]+...}: con set -u la bash 3.2 del Mac rifiuta un array vuoto scritto "${kiosk[@]}".
  open -na Firefox --args -no-remote -profile "$PROFILO" ${kiosk[@]+"${kiosk[@]}"} \
    "$INDIRIZZO/pubblico" \
    "$INDIRIZZO/pubblico-duello"
fi

cat <<FINE

Pronto.
  Plancia:     $INDIRIZZO/plancia
  Soundboard:  $INDIRIZZO/plancia-suoni
  Duelli:      $INDIRIZZO/plancia-duello
  Pubblico:    la seconda finestra di Firefox; trascinala sul proiettore e mettila a schermo intero
               (Ctrl+Cmd+F); Ctrl+Tab cambia tra serata e duello.

$(indirizzi_rete)

Questa finestra si può chiudere: il server continua in Docker (docker compose down per fermarlo).
FINE
