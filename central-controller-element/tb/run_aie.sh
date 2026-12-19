#!/usr/bin/env bash
#
# Bridge between the HLS testbench and the AI Engine simulator.
#
#   tb/work/windowed{0,1}.txt  --interleave per chirp-->  fft_accelerator_component/data/temp_input0.txt
#   x86sim (one run per chirp) ->  tb/work/aie0.txt (concatenated, chirp order)
#
# Usage: run_aie.sh [chirps]
#
#   AIE_SIM=x86sim (default)  x86 functional simulator, build/x86sim
#   AIE_SIM=aiesim            AI Engine hardware simulator, build/hw
#
# aiesim is the AIE hardware simulation: it uses the archive compiled with
# -DVITIS_TARGET=hw, runs cycle-ish and is roughly two orders of magnitude
# slower than x86sim, so it is meant for a few chirps, not a whole 256-chirp
# frame.
#
# The AIE-ML range FFT has a single 32-bit stream in and out, so one chirp is
# 2048 natural-order samples: x[0], x[1], ... x[2047].  The HLS front end still
# writes the even and odd samples to windowed0/1.txt for the Python model, so
# the two files are interleaved here before the simulator run.

set -eo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
WORK="$HERE/work"
AIE="$ROOT/fft_accelerator_component"
CHIRPS="${1:-1}"
LINES=1024

# AIE simulator selection:
#   x86sim  (default) x86 functional simulator on build/x86sim
#   aiesim            AI Engine hardware simulator on the hw archive
#                     (build/hw, compiled with -DVITIS_TARGET=hw)
AIE_SIM="${AIE_SIM:-x86sim}"
case "$AIE_SIM" in
    x86sim)
        BUILD="$AIE/build/x86sim"
        SIMOUT="$BUILD/x86simulator_output/data"
        SIM_CMD=(x86simulator --pkg-dir=./Work --i=../../)
        ;;
    aiesim)
        BUILD="$AIE/build/hw"
        SIMOUT="$BUILD/aiesimulator_output/data"
        SIM_CMD=(aiesimulator --pkg-dir=./Work -i ../.. -o aiesimulator_output)
        ;;
    *)
        echo "run_aie: unknown AIE_SIM='$AIE_SIM' (x86sim|aiesim)" >&2
        exit 2
        ;;
esac

mkdir -p "$AIE/data" "$SIMOUT"

for f in windowed0 windowed1; do
    [ -f "$WORK/$f.txt" ] || { echo "run_aie: missing $WORK/$f.txt" >&2; exit 1; }
done

if [ ! -d "$BUILD/Work" ]; then
    echo "run_aie: $BUILD/Work missing -- build fft_accelerator_component for $AIE_SIM" >&2
    exit 1
fi

# The simulator is only on PATH after the Vitis environment is sourced.
# hls.sh normally does this; fall back to the installed Vitis settings here.
if ! command -v "${SIM_CMD[0]}" >/dev/null 2>&1; then
    for settings in \
        "$HOME/FPGA/2026.1/Vitis/settings64.sh" \
        "$HOME/amd/2026.1/Vitis/settings64.sh"; do
        if [ -f "$settings" ]; then
            # shellcheck disable=SC1090
            source "$settings" >/dev/null 2>&1 || true
            break
        fi
    done
fi
if ! command -v "${SIM_CMD[0]}" >/dev/null 2>&1; then
    echo "run_aie: ${SIM_CMD[0]} not found (source settings64.sh)" >&2
    exit 1
fi

# Slice the concatenated windowed streams into one chirp per chunk.
SPLIT="$(mktemp -d "$WORK/aie_split.XXXXXX")"
trap 'rm -rf "$SPLIT"' EXIT
split -l "$LINES" -d -a 4 "$WORK/windowed0.txt" "$SPLIT/w0_"
split -l "$LINES" -d -a 4 "$WORK/windowed1.txt" "$SPLIT/w1_"

: >"$WORK/aie0.txt"

for ((c = 0; c < CHIRPS; c++)); do
    f0="$(printf '%s/w0_%04d' "$SPLIT" "$c")"
    f1="$(printf '%s/w1_%04d' "$SPLIT" "$c")"
    [ -f "$f0" ] && [ -f "$f1" ] || {
        echo "run_aie: missing split chunk for chirp $c" >&2
        exit 1
    }

    # windowed0 is x[0], x[2], ... and windowed1 is x[1], x[3], ...; the
    # single AIE stream wants natural order.
    awk 'NR == FNR { even[NR] = $0; next } { print even[FNR]; print }' \
        "$f0" "$f1" >"$AIE/data/temp_input0.txt"

    rm -f "$SIMOUT/temp_output0.txt"
    if ! ( cd "$BUILD" && "${SIM_CMD[@]}" ) \
            >"$WORK/aie_chirp$c.log" 2>&1; then
        echo "run_aie: $AIE_SIM failed on chirp $c, see $WORK/aie_chirp$c.log" >&2
        tail -20 "$WORK/aie_chirp$c.log" >&2
        exit 1
    fi

    [ -f "$SIMOUT/temp_output0.txt" ] || {
        echo "run_aie: missing $SIMOUT/temp_output0.txt (chirp $c)" >&2
        exit 1
    }
    cat "$SIMOUT/temp_output0.txt" >>"$WORK/aie0.txt"

    if [ $((c % 32)) -eq 31 ]; then
        echo "run_aie: $((c + 1))/$CHIRPS chirps"
    fi
done

echo "run_aie: $CHIRPS chirps done -> tb/work/aie0.txt"
