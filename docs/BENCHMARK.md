# Steady pointer replay benchmark

Run at the repository root in a Release build. No Qt, input permissions or real pointer events are involved.

```sh
cmake -S . -B build-core -DCORE_ONLY=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build-core --target steady_benchmark
./build-core/steady_benchmark > replay.json
```

To replay the **same harness** against the original shared device settings on macOS, build the current test source against the original engine header.

```sh
mkdir -p build-core/original/core
git show e2227c5:core/engine.h > build-core/original/core/engine.h
clang++ -O3 -DNDEBUG -std=c++20 -DSTEADY_BASELINE -Ibuild-core/original \
  tests/benchmark.cpp -o build-core/original/replay
./build-core/original/replay > original.json
```

## Protocol 1

Each preset receives the same synthetic coordinates and timestamps through `steady::Pointer::step`. The generator restarts with MT19937 seed 20261229 for each task and preset. Coordinates use abstract pointer units. Each hold and target combines one sample rate (60, 125, 250 or 1000 Hz), frequency (3, 5, 7, 9 or 11 Hz) and amplitude (2, 5 or 10). A random phase shifts an elliptical oscillation with 60% vertical amplitude. Uniform noise adds up to one unit on each axis.

- **Hold** measures 480 two-second traces, eight per combination, including startup. RMS is the square root of the equally weighted mean of per-trace mean squared distances to the fixed center. Reduction is relative to raw RMS.
- **Target** measures 17,280 independent first presses, 32 per combination of signal, radius (4, 8 or 16) and dwell (0, 80 or 200 ms, rounded to a sample). A 400 ms smoothstep approaches from 240 units away in a random direction, aiming within ±3 units per axis of center. The press uses the final raw coordinate. A hit lands on or inside the circle. Compare assisted and raw hits in percentage points. Gained and lost count flips in both directions.
- **Abrupt clicks** repeat the 5,760 zero-dwell cases with a straight, constant-speed approach (about 600 units/s) and no slowdown before the press. The initial position, endpoint, oscillation and noise match each corresponding smooth trial. This separate stress case tests the cost of filter lag. It does not contribute to the 17,280-trial hit rate.
- **Stationary release** counts presses where the delivered release differs from the delivered press by more than 0.000001 units. Raw coordinates stay identical for the 200 ms press with no movement events. This checks alignment independently of target hits.
- **Sweep lag** divides mean along-axis position error by speed for the second half of clean one-second horizontal sweeps. Each speed (120, 480 or 960 units/s) averages both directions and all four sample rates.
- **Engine timing** uses 31 batches of 32,768 precomputed movement events after two warmups. Median and nearest-rank p95 describe batch averages. The timed loop includes timestamp arithmetic, engine processing and a checksum. Repeat on an idle machine and report the build and hardware.

The benchmark exercises the pointer engine in isolation. Simulation results cannot establish user accuracy, device behavior, operating-system callback latency or visible delay. For physical validation see [the checklist](../VALIDATION.md).
