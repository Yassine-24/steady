"""Emit the fixed confirmation-1 replay source. Use from the repository root.

    panel=$(mktemp -d)
    python3 docs/confirmation.py > "$panel/confirmation.cpp"
    shasum -a 256 "$panel/confirmation.cpp" core/engine.h
    clang++ -std=c++20 -O3 -DNDEBUG -I. "$panel/confirmation.cpp" -o "$panel/current"
    "$panel/current" > confirmation.json

    mkdir -p "$panel/original/core"
    git show e2227c5:core/engine.h > "$panel/original/core/engine.h"
    clang++ -std=c++20 -O3 -DNDEBUG -DSTEADY_BASELINE -I"$panel/original" \
        "$panel/confirmation.cpp" -o "$panel/baseline"
    "$panel/baseline" > original-confirmation.json

The panel retains the tasks, amplitudes, sizes, trial counts per grid cell and
scoring rules of ROBUSTNESS.md. Seeds are 907101, 907102 and 907103. Rates,
tones and speeds change as listed below. All signal and path headings receive
an extra 22.5 degrees, leaving rectangular target edges axis aligned.

Freeze the engine before comparing results. Include the full panel alongside
the first holdout and any regression results. The two panels share a simulator
and test different parameter values. Neither evaluates human performance.
"""
import hashlib
from pathlib import Path
import sys


SOURCE_HASH = "10d41e29a6c14af30795bc9e66ddf74938411860b730894bd320343d53dfe09a"
SUBSTITUTIONS = (
    ("robustness-1", "confirmation-1"),
    ("seed = 318271", "seed = 907101"),
    ("{75, 120, 240, 500}", "{80, 132, 225, 480}"),
    ("{2.75, 4.75, 7.25, 10.25}", "{2.5, 5., 7.5, 9.75}"),
    ("{10, 40, 120, 400, 800}", "{12, 45, 110, 420, 760}"),
    ("direction(double angle) {", "direction(double angle) { angle += pi / 8;"),
)


def main():
    source = Path(__file__).resolve().parents[1] / "tests" / "robustness.cpp"
    data = source.read_bytes()
    if hashlib.sha256(data).hexdigest() != SOURCE_HASH:
        raise SystemExit("Expected the frozen robustness-1 harness. Check its SHA-256.")
    code = data.decode("utf-8")
    for before, after in SUBSTITUTIONS:
        if code.count(before) != 1:
            raise SystemExit(f"Expected one instance of {before!r}")
        code = code.replace(before, after)
    sys.stdout.buffer.write(code.encode("utf-8"))


if __name__ == "__main__":
    main()
