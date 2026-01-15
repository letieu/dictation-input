#!/usr/bin/env bash
set -e

AUDIO="/tmp/dictation.wav"
PID="/tmp/dictation.pid"
TEXT="/tmp/dictation.txt"
TIMER_PID="/tmp/dictation-timer.pid"

# Overlay config
OVERLAY_PID="/tmp/dictation-overlay.pid"
RECORD_APP="$HOME/code/personal/dictation-overlay/dictation-overlay"
TRANSCRIBE_APP="$HOME/code/personal/dictation-overlay/transcribe-overlay"

WHISPER="$HOME/.whisper/build/bin/whisper-cli"
MODEL="$HOME/.whisper/models/ggml-base.en-q5_1.bin"
export LD_LIBRARY_PATH="$HOME/.local/lib:$LD_LIBRARY_PATH"

notify() {
  notify-send \
    -a "Dictation" \
    -t 1200 \
    "$1"
}

stop_process() {
    local pid_file="$1"
    local name="$2"

    if [ -f "$pid_file" ]; then
        local pid
        pid=$(cat "$pid_file")
        if kill -0 "$pid" 2>/dev/null; then
            kill -SIGINT "$pid" 2>/dev/null || true
            local running=true
            for i in {1..10}; do
                if ! kill -0 "$pid" 2>/dev/null; then
                    running=false
                    break
                fi
                sleep 0.1
            done
            if [ "$running" = true ]; then
                 kill -9 "$pid" 2>/dev/null || true
            fi
        fi
        rm -f "$pid_file"
    fi
}

stop_timer() {
    if [ -f "$TIMER_PID" ]; then
        local tpid
        tpid=$(cat "$TIMER_PID")
        if kill -0 "$tpid" 2>/dev/null; then
            kill "$tpid" 2>/dev/null || true
        fi
        rm -f "$TIMER_PID"
    fi
}

case "$1" in
  start)
    pkill -f "dictation-overlay" || true
    pkill -f "transcribe-overlay" || true
    pkill -f "pw-record.*dictation.wav" || true
    stop_timer
    
    stop_process "$PID" "Recording"
    stop_process "$OVERLAY_PID" "Overlay"

    if [ -x "$RECORD_APP" ]; then
        "$RECORD_APP" >/dev/null 2>&1 &
        echo $! > "$OVERLAY_PID"
    fi

    notify "🎙 Recording… (release to transcribe)"
    pw-record "$AUDIO" --channels 1 --rate 16000 &
    echo $! > "$PID"

    SCRIPT_PATH=$(realpath "$0")
    (sleep 60 && "$SCRIPT_PATH" stop) >/dev/null 2>&1 &
    echo $! > "$TIMER_PID"
    ;;
  stop)
    stop_timer
    
    # Stop Recording first
    stop_process "$PID" "Recording"
    
    # Stop Recording Overlay
    stop_process "$OVERLAY_PID" "Overlay"
    
    # Start Transcribing Overlay
    if [ -x "$TRANSCRIBE_APP" ]; then
        "$TRANSCRIBE_APP" >/dev/null 2>&1 &
        echo $! > "$OVERLAY_PID"
    fi

    notify "🧠 Transcribing…"
    sync

    if [ ! -f "$AUDIO" ]; then
        stop_process "$OVERLAY_PID" "Overlay"
        notify "❌ Error: Audio file missing"
        exit 1
    fi

    # Transcribe
    set +e
    "$WHISPER" \
      -m "$MODEL" \
      -f "$AUDIO" \
      -otxt \
      -of /tmp/dictation \
      -l auto \
      --no-timestamps
    set -e

    # Stop Transcribing Overlay
    stop_process "$OVERLAY_PID" "Overlay"

    if [[ -s "$TEXT" ]]; then
      wtype "$(cat "$TEXT")"
      notify "✅ Dictation inserted"
    else
      notify "⚠️ No speech detected"
    fi
    ;;
esac
