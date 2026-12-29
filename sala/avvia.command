#!/bin/bash
# Avvio della serata sul Mac della sala: doppio clic in Finder.
#
# 1. apre Docker Desktop e avvia il server (docker compose up -d, l'immagine dev'essere già pronta);
# 2. apre plancia e soundboard nel Chrome di tutti i giorni;
# 3. apre gli schermi del pubblico (serata e duello, in due schede) in un Chrome a parte, con un profilo
#    suo e l'audio libero di partire senza clic (--autoplay-policy). In sala si passa dall'uno all'altro
#    cambiando scheda, per questo non è una finestra --app senza schede.
#
# Rilanciarlo non fa danni: il server già avviato resta com'è e la partita continua dal registro.

set -u

INDIRIZZO="http://localhost:8080"
PROFILO="$HOME/.lascossa-chrome" # profilo del Chrome del proiettore, separato da quello di tutti i giorni
ATTESA_DOCKER_S=120
ATTESA_SERVER_S=180              # la prima volta, senza immagine, compose la costruisce: ci vuole di più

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

cd "$(dirname "$0")/.." || errore "cartella del progetto non trovata"
[ -f docker-compose.yml ] || errore "docker-compose.yml non è nella cartella sopra sala/ ($(pwd))"

command -v docker >/dev/null || errore "Docker non è installato (serve Docker Desktop)"
open -Ra "Google Chrome" 2>/dev/null || errore "Google Chrome non è installato"

echo "Avvio Docker Desktop..."
open -a Docker
aspetta "$ATTESA_DOCKER_S" docker info || errore "Docker Desktop non ha risposto entro $ATTESA_DOCKER_S secondi"

echo "Avvio il server..."
docker compose up -d || errore "docker compose up non è riuscito (vedi sopra)"
aspetta "$ATTESA_SERVER_S" curl -fs "$INDIRIZZO/plancia" ||
  errore "il server non risponde su $INDIRIZZO (docker compose logs per vedere perché)"

echo "Apro plancia e soundboard..."
open -a "Google Chrome" "$INDIRIZZO/plancia" "$INDIRIZZO/plancia-suoni"

if pgrep -f -- "--user-data-dir=$PROFILO" >/dev/null; then
  echo "Il Chrome del proiettore è già aperto: lo lascio com'è."
else
  echo "Apro gli schermi del pubblico..."
  open -na "Google Chrome" --args \
    --user-data-dir="$PROFILO" \
    --autoplay-policy=no-user-gesture-required \
    --no-first-run \
    --no-default-browser-check \
    --start-fullscreen \
    "$INDIRIZZO/pubblico" \
    "$INDIRIZZO/pubblico-duello"
fi

cat <<FINE

Pronto.
  Plancia:     $INDIRIZZO/plancia
  Soundboard:  $INDIRIZZO/plancia-suoni
  Duelli:      $INDIRIZZO/plancia-duello
  Pubblico:    la finestra a schermo intero; trascinala sul proiettore se si è aperta qui
               (Ctrl+Cmd+F esce ed entra dallo schermo intero, Ctrl+Tab cambia tra serata e duello).

Questa finestra si può chiudere: il server continua in Docker (docker compose down per fermarlo).
FINE
