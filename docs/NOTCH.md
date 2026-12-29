# Calibration and notch benchmark

From the source root with a C++20 compiler, compare the same generated inputs on both versions. No Qt, input access or hardware is required.

```sh
mkdir -p build-core/previous/core
for header in profile engine; do
    git show e2227c5:core/$header.h > build-core/previous/core/$header.h
done
clang++ -std=c++20 -O3 -DNDEBUG -DSTEADY_BASELINE -Ibuild-core/previous tests/notch.cpp -o build-core/before
clang++ -std=c++20 -O3 -DNDEBUG -I. tests/notch.cpp -o build-core/after
build-core/before > before-notch.json
build-core/after > notch.json
```

The notch reduces motion around one frequency. Adaptive and notch are separate choices. Their reductions cannot be added together.

Each supplied-frequency condition uses 384 six-second traces including startup. The simulation crosses four rates from 60 to 1,000 Hz with 20% interval variation, eight frequencies from 2.5 to 11.2 Hz, three movement directions and four phases. Mouse and trackpad strengths are 55% and 42%. The offset test shifts the input by 0.35 Hz. Drift sweeps through ±0.7 Hz. Mixed input adds a second frequency and noise. Each trace contributes its mean square equally before taking the square root. Jitter reduction is 100 × (1 − filtered RMS / raw RMS).

The calibration test uses 144 synthetic 10-second holds at three rates, eight non-round frequencies, two amplitudes and three phases. Both axes include noise and slow drift. Each detected frequency is rounded to 0.01 Hz, then used on another noisy six-second trace with the same underlying tone, a different phase and fresh timing. A separate set of 144 controls includes noise, linear drift, low amplitude, competing and changing tones, partial oscillation and steps. A false positive means an unreliable trace received a nonzero frequency estimate. The older estimator reported peaks but the old app only offered notch filtering in its Lab.

This measures the C++ pipeline on synthetic data. Real input and display latency, usability and accuracy with people require separate study.
