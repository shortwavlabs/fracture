# Consolidation into `main`: validation record (2026-12-13)

Scope: merging PRs #1 (P0), #2 (P1) and #3 (factory presets) into `main`, authorized by
the owner, with no DSP, preset or dependency change. The owner's audition results and
decisions are in [ROADMAP.md](../ROADMAP.md#status-2026-12-13-p0-p1-and-the-factory-presets-approved).
This page holds automated verification only.

This record is committed on `p1/presets` before the merges. The PRs are merged with merge
commits, in order, so `main`'s tree equals the head of `p1/presets`. The build and tests
below ran on `d11d36f`, which differs from that head only in documents: this page and two
lines of the roadmap.

## Build

Clean configure in a fresh build directory, not the incremental `build/`:

```bash
cmake -S . -B <fresh dir> -DCMAKE_BUILD_TYPE=Release
cmake --build <fresh dir> -j 8
(cd <fresh dir> && ctest -V)
```

Source `d11d36f`, clean tree. macOS arm64, Release, Apple clang 21.0.0, CMake 4.5.1, JUCE
9.0.3 (`be29c814`, unchanged). Built 2026-12-13 22:30:35–22:31:24Z, under the storage
guard.

## Results (all executed on this machine; all passed)

| Check | Result |
|---|---|
| `ctest`, 5 suites | 5 of 5 pass |
| Upstream DSP equivalence (`engine_tests`) | All renders `identical` to the unmodified upstream oracle (bit-exact, native cadence) |
| P0 regression (`p0_reference`) | Passes: with AUTO GAIN off, renders bit-identical to the frozen P0 reference |
| Factory preset regression (`engine_tests`) | All ten pass level, peak, tail, idle, onset and recall checks; results identical to [presets-r2.txt](presets-r2.txt) (below) |
| State (`plugin_tests`) | State round trip, a P0 state restores, state excludes captured audio, preset recall and selector |
| Real time (`engine_tests`) | One allocation the first time each new audio thread runs the engine, then none: the documented `thread_local` RNG first touch ([P1-verification.md](P1-verification.md), C2). Unchanged |
| auval `aufx Frct SwLb` | AU VALIDATION SUCCEEDED, version 0.3.1 |
| pluginval 1.0.4, strictness 10, AU | SUCCESS, v0.3.1 |
| pluginval 1.0.4, strictness 10, VST3 | SUCCESS, v0.3.1 |

auval and the AU run of pluginval used the installed AU. Its whole tree is identical to
this build's AU (`2b7b2ae81538…`), so they validated these exact bytes, and the
owner-approved installation was not replaced. The VST3 was validated from the fresh
build directory.

## Merge and cross-platform CI

The three PRs were merged into `main` on 2026-12-13 with merge commits, in order, at
the heads that passed CI. No branch was deleted and nothing was force-pushed.

| PR | Merged head | Merge commit | CI on the merged head |
|---|---|---|---|
| #1 (P0) | `587e363` | `8e88019` | No CI checks existed at P0 |
| #2 (P1) | `817981d` | `53cc3cf` | Linux, Windows, macOS: 6 of 6 passed |
| #3 (presets) | `90be983` | `917266f` | Linux, Windows, macOS: 6 of 6 passed (runs 49173667584, 49173665397) |

`main` is `917266f`. Its tree is identical to `90be983`'s, and `p0/beads-juce`,
`p1/qualification` and `p1/presets` are all ancestors of it. `main`'s own CI run on
`917266f`, run 49175585889: Linux, Windows and macOS all passed.

## Comparison with the approved candidate 0.3.1-presets

The candidate was built from `b95d28c` ([PRESETS.md](../PRESETS.md#candidate-031-presets)).

- **Source.** Outside documents and release records, `git diff b95d28c d11d36f` changes
  only `tests/engine_tests.cpp`: one printed header and one comment, both text.
  `third_party/`, `src/`, `CMakeLists.txt` and the JUCE pin are unchanged.
- **Test output.** The factory-preset and onset sections are identical, line for line, to
  the candidate's record, apart from that corrected header. The whole `engine_tests`
  output (155 lines) is identical between this fresh build and `build/`.
- **AU.** Byte-identical: executable `ad866918a83d5e5d…`, whole tree `2b7b2ae81538…`.
- **VST3.** The code is identical: the first 5,142,528 bytes of the executable, everything
  before its code signature, match. The ad-hoc signature differs, in 32 bytes. The
  candidate's build was incremental, so `Resources/moduleinfo.json` already existed when
  the linker signed and was sealed. A first build signs before JUCE writes that file,
  so it seals nothing. The bundles otherwise hold the same files with the same content.

Conclusion: the consolidated source reproduces the approved candidate's DSP and presets.
No discrepancy was found and nothing was changed.

## Observed, not caused by the consolidation

`codesign --verify --deep --strict` fails on every audition bundle since P0, and on this
build. For the AU: "code has no resources but signature indicates they must be present".
For the VST3: "a sealed resource is missing or invalid". The bundles carry only the
linker's ad-hoc signature, and the bundle's resources are not sealed. auval, pluginval and
Logic Pro accept them. This belongs to release signing
([ROADMAP.md](../ROADMAP.md#outstanding-items-for-later-milestones), item 11).

## Approved baseline and archive

- Approved candidate: 0.3.1-presets, record
  [ops/releases/0.3.1-presets/manifest.json](../../ops/releases/0.3.1-presets/manifest.json),
  checked against its committed tree listings and executable digests on 2026-12-13.
- Local archive: extended with a supplement holding 0.3.1-presets, verified by
  restoring both archives and comparing every bundle and the whole tree
  ([PRESETS.md](../PRESETS.md#candidate-031-presets)). **A verified local archive on the
  same disk, not an independent off-device backup.** Nothing was uploaded.
