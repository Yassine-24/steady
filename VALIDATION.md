# Steady validation

The automated tests cover logic and in-window interactions. The following checks require external evidence before a public release. Record the build, device, macOS version, screen refresh rate, active profile, and pass or failure for every run.

## Automated coverage and limits

- The Mac native event suite uses Core Graphics events in memory. It checks click locations, repeat and drag handling, cancellation order, self-generated event exclusion, and the blocked-posting path. It never installs a tap or posts events. Its timing covers the translation and filter stage only.
- The keyboard test uses a virtual screen and a test input adapter. It traverses the real interface with Tab, Space and arrows, skips the physical hold, completes 18 targets, saves B and checks pause, resume and persistence. It separately simulates missing and revoked permissions. The test binary has no native input adapter.
- The test suite for mouse interactions uses the production views, both resting holds and all five task types. The app launches in a disposable test session without global input.
- Package once with `STEADY_SIGN_IDENTITY` unset and once with a named signing identity. Verify `codesign -dv Steady.app` reports `org.steadyapp.Steady.adhoc` for the disposable package and `org.steadyapp.Steady` for the signed package. The build tree uses `org.steadyapp.Steady.development` in Info.plist. Compare the designated requirement from `codesign -d -r- Steady.app` across two signed builds and recheck permissions after updating.

## Input safety

- Start with no permissions. Check that the Lab works, denial leaves input untouched, and the trial turns off after 30 seconds. Repeat after granting access, revoking it, and quitting.
- In Finder and TextEdit, verify the same visible location for hover and click. Exercise both devices, switch between them, cross display edges, scroll, use gestures, sleep, wake, and reconnect the mouse.
- Verify small slips during clicks, deliberate short drags, valid double clicks and unwanted repeats. Check Dwell and trackpad drag lock separately.
- Drag a disposable file over the wrong folder. Pause before pickup, during the drag, and after dropping. Check that cancellation keeps the original file in place, that the next click is normal, and no press remains held. Gate unsupported applications if cancellation proves unreliable.
- Check one eligible timeout retry, no retry after a manual stop or during a drag, and a visible paused state on failure.

## Timing and usability

Run a release build on the development Mac and older Apple Silicon, preferably a base M1. Include Sonoma 14.4, both devices, slow aiming, fast sweeps and reversals with the dashboard open and closed.

1. Measure callback entry to corrected event ready for return. Require every valid sample below 1 ms. Record count, median, p95, maximum, and breaches. The Activity view shows counts, peak, breaches and percentile bounds in 1 µs buckets. It groups values at or above 1 ms together.
2. Film physical input and visible pointer motion together at high frame rate. Compare matched movements with assistance on and off. Added delay must be under 25 ms. Recheck borderline measurements with better time resolution. Lab estimates alone cannot verify this.
3. Target over 70% reduction of simulated periodic motion, under 2% average CPU and under 100 MB of memory. Report the filter and input parameters. A notch matched to a simulation does not establish performance on other trajectories.
4. With consenting testers, compare the selected profile and assistance off on fresh targets. Record misses, completion time, successful drops, comfort and preference. Check keyboard navigation, VoiceOver, larger text, reduced motion and contrast.
5. Run offline, then observe process network activity separately. Confirm no requests. Check fresh installation without Qt installed, upgrade, relaunch and removal. Sign with Developer ID and notarize before distributing a public Mac binary.

Keep untested conditions marked unverified. Never substitute engine timing or target completion time for visible delay.
