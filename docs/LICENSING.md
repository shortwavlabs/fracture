# Licensing and provenance
Status: proposed outbound license; upstream notices must be preserved. Repository is public; public visibility alone does not grant an open-source license. Unchanged at the 2026-12-13 consolidation: AGPL-3.0-only remains a proposal, not a decision, until the owner confirms it.

- Intended free and open-source software, source and binaries, no licensing service.
- Recommendation: AGPL-3.0-only for original FRACTURE application code and combined JUCE-based application on the open-source licensing path. Obtain owner confirmation and add the complete license before contributor/release distribution; do not label an unlicensed code drop as licensed. Reason: [JUCE license](https://github.com/juce-framework/JUCE/blob/master/LICENSE.md) states dual AGPLv3/commercial licensing. Verify the exact pinned JUCE version, SDKs, formats and bundled third-party obligations. This is a proposed engineering/licensing choice, not legal advice.
- Beads upstream [README](https://github.com/pichenettes/eurorack/blob/master/README.md) and inspected MIT headers grant broad reuse subject to notice retention. Preserve every original file's notices, including credit to Émilie Gillet and named contributors where present (Frédéric Meslin and Oliver Rockstedt in beads.cc). MIT portions remain MIT; do not relabel them as original Shortwav Labs code. A combined distribution must meet applicable terms of all components.
- Audit the exact Beads/stmlib dependency closure and generated tables/resources before committing copied code. Firmware hardware design is irrelevant to desktop port and subject to separate terms; don't vendor CAD, golden firmware, bootloaders or unrelated modules, samples, docs or trademarks. The upstream README gives separate hardware and software licensing categories.
- Original FRACTURE visual identity; do not use the Mutable Instruments name/logo as product branding, nor original module name as product name. Factual credit in documentation/third-party notices is appropriate; no endorsement implied.
- Independently authored graphics and presets are to be published under a documented compatible open licence after checking source rights. The Blender master and the production pedal asset are **not** published, separately or otherwise, without the owner's explicit authorization (P5 review below). The Shortwav Labs name and symbol are excluded: they are reserved separately ([branding](../BRANDING.md)). No pasted private-project code, third-party product artwork, proprietary IRs, paid assets, guitar recordings without distribution permission, secrets, or private agent transcripts. Use self-generated test stimuli.
- Before release: exact revision manifest + SPDX identifiers, license texts and attribution in source/binary package, corresponding source and build scripts for distributed binaries, dependency/asset inventory, documented changes to upstream, release candidate source tag and artifact checksums. Include applicable plugin SDK licenses.
- Owner approves outbound license and final publication; tests and public repo existence do not constitute approval.

## P5 licensing review (2026-12-17): recommendation and open decisions

A review of what a FRACTURE package actually carries, for the owner's decision. Engineering analysis, not legal
advice; nothing below is adopted.

**What is distributed.** The plug-in binary compiles FRACTURE's code, the vendored Beads and stmlib sources (MIT),
JUCE 9.0.3 and the libraries it vendors and compiles (zlib, HarfBuzz, SheenBidi, LunaSVG, PlutoVG, libpng, libjpeg,
libwebp, FLAC, libogg, libvorbis, Opus, opusfile; the VST3 SDK, MIT; on macOS the AudioUnitSDK, Apache-2.0; on
Windows the WebView2 loader, statically linked), and the editor page: three.js 0.187.0 (MIT), the Doto font (OFL-1.1)
and, in the production build, the pedal asset. [THIRD_PARTY_NOTICES.md](../THIRD_PARTY_NOTICES.md) lists them;
`packaging/assemble-notices.py` puts every licence text into each package.

**Compatibility.** MIT, BSD, Zlib, IJG, libpng and ISC terms are compatible with the AGPLv3; Apache-2.0 is compatible
with (A)GPLv3; the OFL allows bundling the font with software (the font stays under the OFL); the HDRI is CC0. None
requires activation, an account or a notice beyond the texts shipped. No component found restricts free
distribution.

**Recommendation for FRACTURE's code: AGPL-3.0-only**, as proposed since P0. FRACTURE uses JUCE under its AGPLv3
option (not the JUCE EULA), so the distributed plug-in must be offered under AGPLv3 terms with its complete
corresponding source: the tagged commit, its submodule and pinned dependencies, and the build scripts
(`CMakeLists.txt`, `web/`, `packaging/`, the workflows). Add the licence as `LICENSE` (the AGPLv3 text) and SPDX
headers to FRACTURE's own files only; the upstream files keep their notices unchanged. No activation, key, account,
DRM or feature restriction: none exists in the code.

**The pedal asset is the decision that gates the release.** The GLB, its two maps and the HDRI are compiled into
every production binary, so whoever receives the plug-in receives them in extractable form, and under the AGPLv3 the
files compiled into the work plausibly belong to the corresponding source its recipients may ask for. Options, for
the owner:

1. **Publish the four runtime files with the source** (for example in the repository or attached to each release)
   under a licence the owner chooses for them (the AGPLv3 with the code, or a Creative Commons licence such as
   CC BY-SA 4.0; the HDRI stays CC0). Simplest for the public build and CI; whether the Blender master is also needed
   as their "preferred form for modification" is a judgment for the owner, and publishing the master stays a
   separate, explicit authorization.
2. **Keep them private** and ship the production binaries anyway: not recommended while JUCE is used under the
   AGPLv3, for the reason above.
3. **Ship the flat public editor** instead: not authorized by the owner; the production editor is the approved
   product.

The Shortwav Labs name and symbol are trademarks reserved separately in every case ([BRANDING.md](../BRANDING.md));
a copyright licence on the symbol's file grants no trademark right.

**Open decisions (owner):** the outbound licence and adding `LICENSE`; the asset's licence and publication (option
above) and the release workflow's asset source; the first public version (1.0.0 proposed) and tag (`v1.0.0`); the
supported platforms for this release, given that the 3D editor has not been seen in a host on Windows or Linux.
