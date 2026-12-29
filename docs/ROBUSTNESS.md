# Independent pointer replays

Protocol `robustness-1` is a second, fixed synthetic workload. It probes irregular input timing, different movement patterns, deliberate direction changes and early clicks. The [development benchmark](BENCHMARK.md) uses a different sample grid and task design. Neither measures people or physical devices.

## Reproduction

Run at the repository root. Freeze the candidate engine and record the source hashes **before** reading its scores. Keep the first results, including regressions. If a result informs a change, describe subsequent runs on this grid as regression tests. A fresh holdout needs a new protocol.

```sh
shasum -a 256 tests/robustness.cpp core/engine.h
cmake -S . -B build-core -DCORE_ONLY=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build-core --target steady_robustness
./build-core/steady_robustness > robustness.json

mkdir -p build-core/original/core
git show e2227c5:core/engine.h > build-core/original/core/engine.h
clang++ -O3 -DNDEBUG -std=c++20 -DSTEADY_BASELINE -Ibuild-core/original \
  tests/robustness.cpp -o build-core/original/robustness
./build-core/original/robustness > original-robustness.json
```

Each preset receives identical raw coordinates and timestamps through `Pointer::step`. MT19937 seeds 318271, 318272 and 318273 generate the three tasks. Units are abstract pointer coordinates. Nominal rates are 75, 120, 240 and 500 Hz. Intervals vary uniformly by ±32% of one period, with an extra period every 31st interval. The last interval is clipped at each measurement boundary. Scalar amplitude levels are 1.5, 4, 8 and 12. Base frequencies are 2.75, 4.75, 7.25 and 10.25 Hz.

## Holds

Each of 2,048 traces lasts 2.5 seconds. The grid crosses four rates, four amplitudes, four base frequencies and eight rotations in 45° increments with four signal families. Each trace has a random starting phase.

| Signal | Motion before scaling and rotation |
| --- | --- |
| Axis | Single sine wave on one axis |
| Chirp | Sine and 0.55 × cosine on perpendicular axes. Frequency increases linearly from 70% to 130% of the base. |
| Mixed | Sine plus a 0.35-amplitude tone at 1.6 × the base, a perpendicular 0.55-amplitude component at 0.73 × the base, and independent uniform noise of up to 0.2 per axis |
| Broadband | Independent uniform noise of up to 1 per axis. The four frequency slots serve as separate random repetitions. |

Integrate squared distance from the fixed center by trapezoids, including startup. Average each trace's mean square equally, then take the square root. Reduction compares assisted and raw RMS. Better and worse count traces whose mean square changes by more than 10⁻⁹. Report the aggregate and the signal and rate splits.

## Intentional movement

The 640 clean paths cross five speeds (10, 40, 120, 400 and 800 units/s), four rates, eight headings and four independent timing repetitions. Each moves out, back and out for one second per leg. Sample every midpoint and turn exactly.

- Path RMS measures time-weighted position error throughout each path.
- Steady lag divides the time-weighted, signed along-path position error by speed over each leg's last half-second. Turn error is the distance to the intended position at the exact turn.
- Extra turn time runs from the first raw sample after reversal to the first filtered step advancing over 10⁻⁹ units in the new direction. If no reversal occurs, count it and use the remaining leg duration as a lower bound. Include both the mean and maximum across all 1,280 turns, grouped by speed.

These timing measures come from simulated coordinates and timestamps. They exclude callback cost, hardware and display latency.

## Continuous target sequences

The grid crosses rate, base frequency and amplitude with three reach durations (300, 470, 730 ms), three press times (90%, 100%, 120% of reach duration) and three rectangular target sizes (12 × 12, 20 × 16, 32 × 24). Each of 1,728 sequences keeps one pointer state across 12 presses. Centers advance 150° around a circle of radius 110, with randomized initial orientation and traversal direction.

The intended path uses a half-cosine ramp toward a point within ±4 units per axis of the center, then stays there. The next reach starts wherever the last one ended. Add the mixed signal with the chirp's frequency drift over the entire sequence. Send a press 0.1 ms after the last movement and a release at the same raw coordinate 45 ms later. Advance even after misses. There are no retries or feedback adjustments.

Count a first press on or inside the rectangle as a hit. Compare assisted hits with the same raw presses in percentage points. Gained and lost count conversions in both directions. Endpoint RMS uses distance from each target center. Report **all 20,736 presses** and the timing and size splits. Presses within one sequence share history. This total counts replayed events. No participants were involved.
