# Host acceptance checklist: Windows and Linux candidates (1.0.0)

**Status for 1.0.0 (2026-12-23): not performed.** The owner decided to release the Windows and Linux builds without
these checks. The README and the release notes say so, and `ops/releases/1.0.0/release.json` records the four gates
(`win-host`, `win-installer`, `linux-host`, `linux-installer`) as not run. Results recorded here later apply to the
bytes they ran on.

For a person at a real machine, with the exact candidate file (check its SHA-256 against [RELEASE.md](RELEASE.md)
first). Automated validation already passed on the build machines; this is what it cannot show. Record the machine
(OS version, GPU, host and its version), then PASS, FAIL or NOT CHECKED per line. A FAIL on 1 to 3 or on audio stops
the release of that platform.

| # | Check | Windows 10/11 x64 | Linux x86-64 |
|---|---|---|---|
| 1 | **Install.** Windows: unzip, copy `FRACTURE.vst3` to `C:\Program Files\Common Files\VST3`; the DLL's Properties show a valid digital signature (Stephane Pericat). Linux: `./install.sh` (to `~/.vst3`). The host finds FRACTURE after a rescan | | |
| 2 | **Editor appears.** The 3D pedal is on screen; note the seconds from opening the editor to the pedal (expected: a few seconds; over 10 s is a FAIL) | | |
| 3 | **Editor responsiveness.** Drag a large knob for ten seconds, rotate the view, switch the four views, reset: movement follows the pointer without stalls. Note anything jerky (Linux renders without GPU acceleration: say how it feels) | | |
| 4 | **DSP.** With a guitar or any audio: wet signal after about 2 s at the defaults; the four quality modes, FREEZE, SEED / TAP, AUTO GAIN and bypass do what the README says; no clicks, dropouts or runaway level | | |
| 5 | **Automation.** Record a knob movement, play it back: the sound and the pedal's knob follow; moving a knob in the editor writes automation | | |
| 6 | **Presets.** Step through the ten factory presets; Save As, Rename and Delete a user preset; the display shows the name | | |
| 7 | **State recall.** Save the project with a changed preset and two instances, close the host, reopen: both instances return as saved | | |
| 8 | **Lifecycle.** Open and close the editor ten times, with audio running; remove the plug-in; the host stays stable | | |
| 9 | **Uninstall and reinstall.** Remove the bundle, reinstall: user presets are still there | | |

Windows only: the editor needs the Microsoft Edge WebView2 Runtime (part of Windows 11); note whether it was already
present. Distribution of the Windows package also waits for the licensing clarification in
[LICENSING.md](LICENSING.md), whatever this checklist's result.
