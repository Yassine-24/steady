# Steady 0.2.0 | Benchmark and writing notes

**All performance results below come from simulated input.** The comparison uses the same C++ test code against Steady 0.1.0 (e2227c5) and the updated engine, built on an Apple M5 Pro with macOS 27.2.1. No outside participants or clinical testing were involved.

## Résumé options

- Built a C++20 and Qt pointer-assistance app with separate mouse and trackpad settings. Reduced missed targets by **21.5%** versus the previous engine across **20,736 simulated first clicks** using the default mouse preset.
- Developed a self-tuning notch filter that reduced **RMS pointer jitter by 73.4%** on 144 fresh synthetic replays and rejected all 144 unreliable calibration samples.
- Built automated stress tests for **57,600 simulated clicks and 57,600 deliberate drags** across five input rates. Fixed a release-position bug that appeared 230 times in a separate 17,280-click replay and zero times after the fix.

## An essay angle

A steady-looking cursor can still miss a button. My first filter reduced average jitter, but when I tested individual paths, I found that it amplified motion in 90 of 2,048 simulated holds. I adjusted how quickly the filter changes its smoothing and tested again. That count fell to two. On a fresh set of 2,048 holds, the mouse preset reduced jitter on every trace. Timing still mattered. Clicking before the pointer reached a target showed almost no benefit, while allowing a short pause improved first-click accuracy by 8.6 percentage points. That distinction shaped the interface. People can compare two settings, see both speed and accuracy, and keep whichever feels better.

## Final confirmation on new inputs

This panel used different frequencies, sample rates, motion directions and random seeds after the filter was fixed. It shares a simulator with the development tests. Each preset saw the same 1,728 sequences of 12 targets. The table counts the first press on each target.

| Measurement | Unfiltered | Previous engine | Mouse | Trackpad |
|---|---:|---:|---:|---:|
| First-click accuracy | 77.32% | 76.63% | 81.66% | 81.35% |
| Misses out of 20,736 | 4,702 | 4,847 | 3,803 | 3,868 |
| RMS jitter on 2,048 holds | 6.009 | 4.863 | 2.766 | 2.917 |
| Jitter reduction vs unfiltered | — | 19.1% | 54.0% | 51.5% |

The mouse preset prevented 1,044 misses compared with the previous version, or 21.5%. Compared with unfiltered input it prevented 899 misses, or 19.1%. The accuracy gain over unfiltered input was 4.34 percentage points. The trackpad preset amplified jitter on 11 of 2,048 traces. Neither preset won every click.

On the smallest 12 × 12 targets, mouse accuracy rose from 57.84% unfiltered to 63.92%. Across all sizes, the improvement was 0.03 percentage points for early clicks, 4.40 for on-time clicks and 8.58 after a short dwell. Each timing group had 6,912 presses. Slow, clean movement at 12 units/s showed more simulated lag than before, rising from 12.4 to 17.5 ms. At 760 units/s, lag fell from 5.73 to 0.24 ms. These figures describe modeled position error, not screen latency.

## Tuned notch

Each reduction below is relative to unfiltered RMS within that condition. The old filter was a Lab option. The update makes a reliable measured frequency available in Stabilization, with Adaptive still the default.

| Synthetic condition | Previous | Updated |
|---|---:|---:|
| Fresh noisy replay after estimation, 144 traces | 68.7% | **73.4%** |
| Exact frequency supplied, mouse strength | 82.8% | 88.0% |
| Exact frequency supplied, trackpad strength | 65.8% | 86.2% |
| Frequency off by 0.35 Hz | 58.6% | 67.5% |
| Frequency drifts by ±0.7 Hz | 59.5% | 67.7% |
| Mixed tones and noise | 69.7% | 73.3% |

The five supplied-frequency conditions each included 384 six-second traces with irregular timing. Mean absolute frequency error fell from 0.0365 to 0.00328 Hz on 144 synthetic holds. Both versions detected all 144 intended tones. Unreliable holds receiving a frequency estimate dropped from 54 of 144 to zero. The updated estimator checks the two halves of the resting exercise separately. It can decline to suggest a frequency.

## Verification

All eight Mac test suites passed in 47.62 seconds. Three portable suites also passed under AddressSanitizer and UndefinedBehaviorSanitizer. The Apple Development-signed preview passed signature checks, native window reopen tests and a launch check after ZIP extraction. The app starts paused. Physical mouse and trackpad behavior in other apps, Windows desktop use, screen readers and comfort for older adults still need hands-on testing.

The evidence archive includes the source, test logs, original C++ headers and JSON results. The development target task and the first irregular-input panel informed changes. Use confirmation.json and before-confirmation.json for the final comparison. See docs/NOTCH.md for the notch method.
