#!/usr/bin/env python3
"""Quick synthetic test for the per-cell threshold_kernel_2d.

The kernel has a fixed 16 range x 256 Doppler = 4096-cell patch input, so this
test feeds a made-up patch straight into the kernel's own PLIOs (temp_input6/7)
and reads its mask (temp_output6/7).  It does not run the range/Doppler FFT
pipeline.

Checks
------
1. Estimator (instant, no simulator):
   Take 4096 made-up powers, run the same two-pass coarse/fine histogram the
   kernel runs, and compare the estimated median with the true sample median.
   The histogram mode is printed as well (it is not used by this kernel; the
   old block-level estimator used it).

2. Kernel (x86sim, one run; skip with --no-run):
   Feed a synthetic 4096-cell patch, read the 4096-bit mask, and compare it
   with the Python model.  The powers are integers, so the comparison should
   be exact.

Only the Python standard library is used.
"""

from __future__ import annotations

import argparse
import math
import os
import random
import re
import shutil
import struct
import subprocess
import sys
from pathlib import Path

COMPONENT = Path(__file__).resolve().parent
DATA = COMPONENT / "data"
KERNEL_HEADER = COMPONENT / "src/threshold_kernel_2d.h"
OUTPUT_DIR = COMPONENT / "build/x86sim/x86simulator_output/data"

HIST_BINS = 64
AMBIGUOUS_BAND = 0.02  # +/- 2 % of the threshold


# ---------------------------------------------------------------------------
# fixed kernel parameters
# ---------------------------------------------------------------------------
def read_params() -> tuple[int, float]:
    text = KERNEL_HEADER.read_text()
    match = re.search(r"kMaxFrame\s*=\s*([0-9\s*+]+);", text)
    if not match:
        raise SystemExit(f"could not find kMaxFrame in {KERNEL_HEADER}")
    n = int(eval(match.group(1)))  # digits and '*' only

    match = re.search(r"_thr_db\s*=\s*([0-9.]+)f", text)
    if not match:
        raise SystemExit(f"could not find _thr_db in {KERNEL_HEADER}")
    return n, float(match.group(1))


N, THR_DB = read_params()
WORDS = (N + 31) // 32


# ---------------------------------------------------------------------------
# small numeric helpers (mirror the kernel where it matters)
# ---------------------------------------------------------------------------
def f32(x: float) -> float:
    return struct.unpack("f", struct.pack("f", x))[0]


def round_away(x: float) -> int:
    return math.floor(x + 0.5) if x >= 0 else math.ceil(x - 0.5)


def exp2_approx(x: float) -> float:
    """The kernel's 2^x approximation (error < 2e-4)."""
    x = max(-126.0, min(126.0, x))
    e = int(x)
    f = x - e
    if f < 0.0:
        f += 1.0
        e -= 1
    y = f * 0.6931471805599453
    p = 1.0 / 120.0
    p = p * y + 1.0 / 24.0
    p = p * y + 1.0 / 6.0
    p = p * y + 0.5
    p = p * y + 1.0
    p = p * y + 1.0
    scale = struct.unpack("f", struct.pack("I", (e + 127) << 23))[0]
    return p * scale


def thr_mult() -> float:
    return exp2_approx(THR_DB * 0.3321928094887362)


def histogram(values: list[float], span: float) -> tuple[float, list[int], int]:
    """Two-pass histogram median with the same binning as the kernel."""
    span = f32(span)
    if not span > 0.0:
        span = 1.0
    inv = f32(f32(float(HIST_BINS)) / span)

    counts = [0] * HIST_BINS
    for value in values:
        scaled = f32(f32(value) * inv)
        index = math.floor(scaled + 0.5)  # symmetric_inf / nearest, positive
        counts[min(HIST_BINS - 1, max(0, index))] += 1

    target = (len(values) * 50 + 50) // 100 if values else 1
    cumulative = 0
    for index, count in enumerate(counts):
        previous = cumulative
        cumulative += count
        if cumulative >= target:
            fraction = f32((target - previous) / count) if count else 0.0
            estimate = f32(f32(index + fraction) * f32(span / HIST_BINS))
            return estimate, counts, index
    return f32((HIST_BINS - 1) * span / HIST_BINS), counts, HIST_BINS - 1


def mode_of(counts: list[int], span: float) -> float:
    maximum = max(counts)
    tied = [i for i, c in enumerate(counts) if c == maximum]
    centre = 0.5 * (tied[0] + tied[-1])
    return f32((centre + 0.5) * (span / HIST_BINS))


def estimate(powers: list[float]) -> dict:
    total = 0.0
    for value in powers:
        total = f32(total + f32(value))
    mean = f32(total / len(powers)) if powers else 0.0
    m0, _, _ = histogram(powers, f32(4.0 * mean))
    span = f32(4.0 * m0)
    median, counts, median_bin = histogram(powers, span)
    threshold = f32(median * thr_mult())

    below = counts[: median_bin + 1] + [0] * (HIST_BINS - median_bin - 1)
    return {
        "mean": mean,
        "coarse": m0,
        "span": span,
        "median": median,
        "mode": mode_of(counts, span),
        "mode_below": mode_of(below, span),
        "threshold": threshold,
        "keep": [value > threshold for value in powers],
    }


# ---------------------------------------------------------------------------
# 1. estimator check on made-up powers
# ---------------------------------------------------------------------------
def unit_check(seed: int = 3) -> bool:
    rng = random.Random(seed)
    n_targets = N // 20
    powers = [rng.expovariate(1.0) for _ in range(N - n_targets)]
    powers += [50.0 + 450.0 * rng.random() for _ in range(n_targets)]
    rng.shuffle(powers)

    ordered = sorted(powers)
    true_median = 0.5 * (ordered[N // 2 - 1] + ordered[N // 2])
    got = estimate(powers)

    error = abs(got["median"] - true_median) / true_median
    print(f"[estimator] {N} made-up powers (95 % exponential noise, 5 % targets)")
    print(f"  true sample median : {true_median:.4f}")
    print(f"  histogram median   : {got['median']:.4f}  (rel. error {error * 100:.2f} %)")
    print(f"  histogram mode     : {got['mode']:.4f}  (all bins)")
    print(f"  mode below median  : {got['mode_below']:.4f}  (old estimator)")
    print(f"  threshold          : {got['threshold']:.4f}")
    print(f"  kept cells         : {sum(got['keep'])}/{N}")

    ok = error < 0.08
    print(f"  result             : {'PASS' if ok else 'FAIL'} (median within 8 %)")
    return ok


# ---------------------------------------------------------------------------
# 2. synthetic 16 x 256 patch for x86sim
# ---------------------------------------------------------------------------
def make_scene(seed: int = 7) -> list[complex]:
    """Noise plus a few strong cells, quantized to cint16."""
    rng = random.Random(seed)
    sigma = 40.0
    samples = [
        complex(round_away(rng.gauss(0.0, sigma)), round_away(rng.gauss(0.0, sigma)))
        for _ in range(N)
    ]
    # A handful of targets spread over the patch.
    for index, amplitude in ((37, 1800), (311, 1200), (1024, 2400), (2047, 900), (3901, 1500)):
        samples[index] += complex(amplitude, amplitude // 3)

    return [
        complex(
            max(-32768, min(32767, int(value.real))),
            max(-32768, min(32767, int(value.imag))),
        )
        for value in samples
    ]


def cell_powers(samples: list[complex]) -> list[float]:
    return [float(int(v.real) ** 2 + int(v.imag) ** 2) for v in samples]


def write_inputs(samples: list[complex]) -> None:
    DATA.mkdir(parents=True, exist_ok=True)
    # in0 gets cells 0,2,4,...; in1 gets 1,3,5,... (the kernel interleaves them)
    for port, parity in ((6, 0), (7, 1)):
        path = DATA / f"temp_input{port}.txt"
        with path.open("w") as stream:
            for value in samples[parity::2]:
                stream.write(f"{int(value.real)} {int(value.imag)}\n")
    # x86sim.sh only checks that data/input.txt exists.
    shutil.copyfile(DATA / "temp_input6.txt", DATA / "input.txt")
    print(f"wrote {N} cint16 cells total ({N // 2} per input stream)")


def run_x86sim() -> None:
    env = os.environ.copy()
    env["FFT_TEST"] = "0"  # do not let the helper overwrite our input
    result = subprocess.run(
        [str(COMPONENT / "x86sim.sh"), "run"],
        cwd=COMPONENT,
        env=env,
        text=True,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
    )
    if result.returncode:
        print(result.stdout[-12000:], file=sys.stderr)
        raise RuntimeError(f"x86sim exited with status {result.returncode}")
    print("x86sim: completed")


def build_graph() -> None:
    print("building graph...")
    subprocess.run([str(COMPONENT / "x86sim.sh"), "build"], cwd=COMPONENT, check=True)


def read_pairs(name: str) -> list[tuple[int, int]]:
    path = OUTPUT_DIR / name
    if not path.exists():
        raise SystemExit(f"simulator output not found: {path}")
    values = []
    for line in path.read_text().splitlines():
        fields = line.split()
        if fields:
            values.append((int(fields[0]), int(fields[1])))
    return values


def compare_mask(powers: list[float], model: dict) -> bool:
    out0 = read_pairs("temp_output6.txt")
    out1 = read_pairs("temp_output7.txt")
    if len(out0) < WORDS:
        raise SystemExit(f"mask stream too short: {len(out0)} < {WORDS} words")

    got: list[bool] = []
    for real, imag in out0[:WORDS]:
        word = (real & 0xFFFF) | ((imag & 0xFFFF) << 16)
        got.extend(bool((word >> bit) & 1) for bit in range(32))

    expected = model["keep"]
    threshold = model["threshold"]
    ambiguous = 0
    definite = 0
    for index, (g, e) in enumerate(zip(got, expected)):
        if g == e:
            continue
        if abs(powers[index] - threshold) <= AMBIGUOUS_BAND * threshold:
            ambiguous += 1
        else:
            definite += 1
            if definite <= 5:
                print(
                    f"  mismatch cell {index}: got {int(g)} expected {int(e)} "
                    f"power {powers[index]:.2f} threshold {threshold:.2f}"
                )

    zero_ok = all(real == 0 and imag == 0 for real, imag in out1[:WORDS])
    lengths_ok = len(out0) == WORDS and len(out1) == WORDS

    # The mask brackets the kernel's internal threshold: every rejected power
    # is at or below it, and every kept power is above it.  Dividing that
    # interval by thr_mult() brackets the median the kernel actually found.
    kept_powers = [p for p, keep in zip(powers, got) if keep]
    rejected_powers = [p for p, keep in zip(powers, got) if not keep]
    med_inside = True
    if kept_powers and rejected_powers:
        thr_lo, thr_hi = max(rejected_powers), min(kept_powers)
        mult = thr_mult()
        med_lo, med_hi = thr_lo / mult, thr_hi / mult
        med_inside = med_lo <= model["median"] <= med_hi
        print(f"  kernel threshold in [{thr_lo:.1f}, {thr_hi:.1f})")
        print(f"  implied median in   [{med_lo:.2f}, {med_hi:.2f})  model inside: {med_inside}")

    ordered = sorted(powers)
    true_median = 0.5 * (ordered[N // 2 - 1] + ordered[N // 2])
    bin_width = model["span"] / HIST_BINS
    median_error_bins = abs(model["median"] - true_median) / bin_width

    print("\n[kernel] x86sim mask vs Python model")
    print(f"  cell patch          : {N} cells ({N // 2} per stream) / {WORDS} mask words")
    print(f"  true sample median  : {true_median:.4f}")
    print(f"  histogram median    : {model['median']:.4f}  ({median_error_bins:.2f} bins off, bin={bin_width:.2f})")
    print(f"  histogram mode      : {model['mode']:.4f} (all bins; targets clamp into the top bin)")
    print(f"  mode below median   : {model['mode_below']:.4f} (old estimator)")
    print(f"  median / threshold  : {model['median']:.4f} / {threshold:.4f}")
    print(f"  kept cells          : got {sum(got)} / expected {sum(expected)}")
    print(f"  definite mismatches : {definite}")
    print(f"  ambiguous flips     : {ambiguous} (power within +/-{AMBIGUOUS_BAND*100:.0f} % of threshold)")
    print(f"  data1 zero / lengths: {zero_ok} / {lengths_ok}")
    ok = (
        definite == 0
        and zero_ok
        and lengths_ok
        and med_inside
        and median_error_bins <= 1.5
    )
    print(f"  result              : {'PASS' if ok else 'FAIL'}")
    return ok


def kernel_check() -> bool:
    samples = make_scene()
    powers = cell_powers(samples)
    model = estimate(powers)
    write_inputs(samples)
    run_x86sim()
    return compare_mask(powers, model)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--no-run", action="store_true", help="only run the estimator check")
    parser.add_argument("--build", action="store_true", help="rebuild the graph before running")
    args = parser.parse_args()

    print(
        f"threshold_kernel_2d: N={N} cells total ({N // 2} per stream), "
        f"fixed 16x256 patch, thr={THR_DB} dB"
    )
    ok = unit_check()
    if not args.no_run:
        if args.build:
            build_graph()
        ok = kernel_check() and ok
    print(f"\nOverall: {'PASS' if ok else 'FAIL'}")
    return 0 if ok else 1


if __name__ == "__main__":
    raise SystemExit(main())
