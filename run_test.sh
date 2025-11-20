#!/usr/bin/env bash
set -euo pipefail

# --- CONFIG ---
PROJ_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CONFIG_H="$PROJ_DIR/include/config.h"
BACKUP_H="$PROJ_DIR/include/config.h.bak"
TEST_DIR="$PROJ_DIR/test"

# Porte e baudrate
AVR_PORT="/dev/ttyACM0"
AVR_BAUD=115200    # per upload via avrdude
SERIAL_BAUD=9600   # per il kernel (UART_BAUD)

# Durate
SIZE_CMD="make -C \"$PROJ_DIR\" size"
DELAY_AFTER_UPLOAD=3   # s per Arduino reset
DURATION=20            # s di log seriale

# Definizione dei test
declare -A TESTS=(
  
  #
  ## 1) Test base e configurazioni processi
  
  ["base"]="DEBUG_ABILITATO=1 PROFILING_ABILITATO=1"
  
  ["min_processi"]="MAX_PROCESSI=1 MAX_THREADS_PER_PROC=1"
  
  ["max_processi"]="MAX_PROCESSI=4 MAX_THREADS_PER_PROC=2"
  
  ["zero_processi"]="MAX_PROCESSI=0"
  
  ["overflow_thread"]="MAX_PROCESSI=1 MAX_THREADS_PER_PROC=8"  # test overflow bitmap thread

 #
 ## 2) Test IPC e sincronizzazione
  
  ["mailbox_off"]="MAILBOX_ABILITATA=0"
  
  ["mailbox_on"]="MAILBOX_ABILITATA=1 MAX_PROCESSI=2"
  
  ["multi_sem"]="MAX_SEMAFORI=4 MAX_PROCESSI=2"
  
  ["sem_stress"]="MAX_SEMAFORI=8 MAX_PROCESSI=4 MAX_THREADS_PER_PROC=2"

 #
 ## 3) Test gestione memoria e stack
  
  ["slab_off"]="SLAB_BUF_ABILITATO=0 SLAB_STACK_ABILITATO=0"
  
  ["slab_buf"]="SLAB_BUF_ABILITATO=1 SLAB_STACK_ABILITATO=0"
  
  ["slab_stack"]="SLAB_BUF_ABILITATO=0 SLAB_STACK_ABILITATO=1"
  
  ["slab_both"]="SLAB_BUF_ABILITATO=1 SLAB_STACK_ABILITATO=1"
  
  ["stack_tiny"]="DIM_STACK=32 DIM_STACK_FRAME=16"
  
  ["stack_huge"]="DIM_STACK=128 DIM_STACK_FRAME=64"

 #
 ## 4) Test risparmio energetico
  
  ["power_save_off"]="GESTIONE_ENERGIA_ABILITATA=0"
  
  ["power_save_on"]="GESTIONE_ENERGIA_ABILITATA=1 DEEP_SLEEP_MS=10"
  
  ["power_save_max"]="GESTIONE_ENERGIA_ABILITATA=1 DEEP_SLEEP_MS=5 SISTEMA_IDLE_MS=2"
  
  ["watchdog_off"]="USA_WATCHDOG_CHECK=0"
  
  ["watchdog_on"]="USA_WATCHDOG_CHECK=1 RISVEGLIO_RIPOSO_WDT=1"

 #
 ## 5) Test debug e profiling
  
  ["debug_full"]="DEBUG_ABILITATO=1 UART_DEBUG=1 SCHEDULER_DEBUG=1 THREAD_DEBUG=1"
  
  ["debug_min"]="DEBUG_ABILITATO=1 SHORT_DEBUG=1 ULTRA_SHORT_DEBUG=1"
  
  ["debug_off"]="DEBUG_ABILITATO=0"
  
  ["prof_on"]="PROFILING_ABILITATO=1 PROFILING_REPORT_TICK=25"
  
  ["prof_off"]="PROFILING_ABILITATO=0"

 #
 ## 6) Test scheduling e priorità
  
  ["prio_on"]="MAX_PRIORITA=1 MAX_PROCESSI=0 CICLI_CAMBIO_PRIO_MIN=2 CICLI_CAMBIO_PRIO_MAX=4"
  
  ["prio_off"]="MAX_PRIORITA=0 MAX_PROCESSI=0"
  
  ["tick_fast"]="TICK_MS=100 USA_TIMER1_TICK=1"
  
  ["tick_slow"]="TICK_MS=500 USA_TIMER1_TICK=1"

 #
 ## 7) Test configurazioni miste "stress"
  
  ["min_risorse"]="MAX_PROCESSI=1 MAX_THREADS_PER_PROC=2 MAILBOX_ABILITATA=0 SLAB_BUF_ABILITATO=0 USA_WATCHDOG_CHECK=0"
  
  ["max_risorse"]="MAX_PROCESSI=4 MAX_THREADS_PER_PROC=4 MAILBOX_ABILITATA=1 SLAB_BUF_ABILITATO=1 SLAB_STACK_ABILITATO=1"
  
  ["real_time"]="TICK_MS=50 MAX_PRIORITA=3 PROFILING_ABILITATO=1 MAILBOX_ABILITATA=1"
  
  ["low_power"]="GESTIONE_ENERGIA_ABILITATA=1 DEEP_SLEEP_MS=5 SISTEMA_IDLE_MS=2 TICK_MS=500"
)

# --- PREPARAZIONE ---
mkdir -p "$TEST_DIR"
[[ -f "$BACKUP_H" ]] || cp "$CONFIG_H" "$BACKUP_H"

# --- CICLO TEST ---
for name in "${!TESTS[@]}"; do
  echo "=== Lancio test: $name ==="

  # 1) Ripristina config.h e applica modifiche
  cp "$BACKUP_H" "$CONFIG_H"
  params="${TESTS[$name]}"
  changed_list=()
  for asg in $params; do
    macro="${asg%%=*}"
    val="${asg#*=}"
    sed -i -E "s|^#define[[:space:]]+$macro[[:space:]].*|#define $macro $val|" "$CONFIG_H"
    changed_list+=("$asg")
  done
  changed_str="${changed_list[*]}"

  # 2) Compila e carica
  make -C "$PROJ_DIR" clean all upload \
       PORT="$AVR_PORT" BAUDRATE="$AVR_BAUD"

  # 3) Prepara file di output
  out="$TEST_DIR/${name}.txt"
  {
    echo "# Test:        $name"
    echo "# Modifiche:   $changed_str"
    echo "# Timestamp:   $(date '+%Y-%m-%d %H:%M:%S')"
    echo
    echo "## Size & Memory Usage"
    # make size (output già formattato)
    eval "$SIZE_CMD"
    echo
    echo "## Serial Log (durata ${DURATION}s @ ${SERIAL_BAUD} baud)"
    echo "(inizio cattura tra ${DELAY_AFTER_UPLOAD}s…)"
  } > "$out" 2>&1

  # 4) Attendi reset Arduino
  sleep "$DELAY_AFTER_UPLOAD"

  # 5) Configura la seriale in raw e cattura
  stty -F "$AVR_PORT" "$SERIAL_BAUD" cs8 -cstopb -parenb -ixon -ixoff raw
  timeout "${DURATION}s" cat "$AVR_PORT" >> "$out" 2>&1 || true

  # 6) Ripristina terminale host (solo sicurezza)
  stty sane

  echo "→ Output completo in $out"
done

echo "✅ Tutti i test sono terminati."
