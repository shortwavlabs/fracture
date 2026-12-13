# Vendored upstream: Beads DSP and stmlib

Byte-identical copies of the files FRACTURE compiles, nothing else. Do not edit
files here: FRACTURE's modifications live in `src/engine/overlay/` and are listed
in [docs/UPSTREAM-MODIFICATIONS.md](../../docs/UPSTREAM-MODIFICATIONS.md).

| | Repository | Revision |
|---|---|---|
| Beads | https://github.com/pichenettes/eurorack | `f4cfa7697095a28d292bff758beb51deb49b5a86` (master, fetched 2026-12-13; last change to `beads/`: `d8f473915232af74347762b6365202bfd26f73f6`, 2026-10-12) |
| stmlib | https://github.com/pichenettes/stmlib | `e3bd7c9cc00e4364166f9905c0509b6ffd0535ec` (the gitlink recorded by the eurorack revision above) |

## License

- Beads and stmlib code: MIT, copyright Emilie Gillet. Every vendored source file
  carries its MIT notice. `README.md` is upstream's own licensing statement
  ("Code (STM32F projects): MIT license"); `stmlib/LICENSE` is stmlib's.
- Upstream asks derivative works not to use the "Mutable Instruments" name, a
  registered trademark, and recommends not reusing module names. FRACTURE follows
  that: the product is not called Beads, and the name appears only as factual credit.

## What is here and why

The dependency closure of `beads::Processor`, found with `clang++ -MM -DTEST` on
`beads/dsp/{processor,delay_clock,delay_controller,trigger_generator,mu_law}.cc`,
`beads/resources.cc`, `stmlib/utils/random.cc` and `stmlib/dsp/units.cc`.
`beads/resources.cc` is upstream's generated table file and is kept whole; its
wavetable data is only used by the synth mode, which FRACTURE does not build.
`beads/gain_control.{h,cc}` (added in P1 for AUTO GAIN) is the firmware's input gain
stage; the overlay adapts it to float input, since it includes the codec driver.

Deliberately not vendored: hardware drivers, `beads.cc` firmware, UI, calibration,
settings/flash storage, CV reading, normalization detection,
the wavetable synth (`synth.cc`, `wavetable_*`), bootloader, factory test, test
harness, CAD and panel files.

## Verify

`SHA256SUMS` lists every file. Check the copy locally, or against a fresh fetch of
both pinned revisions:

```bash
cd third_party/eurorack && shasum -a 256 -c SHA256SUMS
scripts/verify-upstream.sh
```
