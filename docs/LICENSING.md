# Licensing and provenance

**Status (2026-12-18): FRACTURE's own code and pedal artwork are licensed under the GNU Affero General Public License,
version 3 only (AGPL-3.0-only),** the owner's decision for the first public release (1.0.0). The full text is in
[LICENSE](../LICENSE) (the FSF's `agpl-3.0.txt`); FRACTURE's own source files carry
`SPDX-License-Identifier: AGPL-3.0-only`. FRACTURE's patches to the upstream MIT files are MIT. FRACTURE is free
software with no activation, licence key, account, DRM, network service or feature restriction; none exists in the
code.

This is an engineering record of licences and obligations, not legal advice. Facts, interpretations and open
questions are kept apart below. The WebView2 loader question, which concerns the Windows binary only, is closed by the owner's distribution decision
(2026-12-23), below.

## What each part is licensed under

| Part | Licence | Where |
|---|---|---|
| FRACTURE's own code: `src/plugin`, `src/engine` (except the overlay and the adaptations below), `web/`, `tests/`, `tools/`, `scripts/`, `packaging/`, `CMakeLists.txt`, the workflows | AGPL-3.0-only | SPDX identifiers in the source files; [LICENSE](../LICENSE) for every file without one |
| FRACTURE's pedal artwork: `assets/pedal` (the HDRI excepted) and the editable Blender source | AGPL-3.0-only (owner's decision) | [assets/pedal/README.md](../assets/pedal/README.md), [ASSET-SOURCE.md](ASSET-SOURCE.md) |
| `tools/glb/pbr_bake.py`, the texture-bake script that made the pedal's maps | AGPL-3.0-only (owner's decision, 2026-12-18) | its header; provenance below |
| Beads DSP and stmlib by Émilie Gillet (`third_party/eurorack`, byte-identical) | MIT, upstream notices unchanged | each file; [THIRD_PARTY_NOTICES.md](../THIRD_PARTY_NOTICES.md) |
| The overlay: upstream Beads and stmlib files with narrow FRACTURE patches (`src/engine/overlay`, listed in [UPSTREAM-MODIFICATIONS.md](UPSTREAM-MODIFICATIONS.md)) | MIT: the upstream notice unchanged, FRACTURE's modifications under the same terms (owner's decision, 2026-12-18) | `SPDX-License-Identifier: MIT` and a modification notice in each file |
| `src/engine/overlay/beads/fracture_block_size.h`, FRACTURE's one-constant header that three overlay files include | AGPL-3.0-only (owner's decision, 2026-12-18) | its header |
| FRACTURE's adaptations of upstream code: `src/engine/engine.cpp`, `src/engine/pot_laws.h` | `AGPL-3.0-only AND MIT`: the adapted upstream code keeps its MIT notice, verbatim | the file headers |
| JUCE 9.0.3 (`third_party/JUCE`, commit `be29c814`) and the libraries it vendors | JUCE under its AGPLv3 option (not its EULA); vendored libraries under their own licences | [THIRD_PARTY_NOTICES.md](../THIRD_PARTY_NOTICES.md) |
| three.js 0.187.0, Doto font, Poly Haven HDRI, WebView2 SDK | MIT; OFL-1.1; CC0-1.0; BSD-3-Clause | [THIRD_PARTY_NOTICES.md](../THIRD_PARTY_NOTICES.md) |
| The Shortwav Labs name and symbol | trademarks, reserved separately | [BRANDING.md](../BRANDING.md) |

**Compatibility.** MIT, BSD-3-Clause, Zlib, IJG, libpng, ISC and CC0 terms permit combination with an AGPLv3 work
when their notices are kept; the Apache License 2.0 (AudioUnitSDK, SheenBidi) is compatible with the GPLv3 family in
that direction (the FSF's published position); the OFL allows bundling a font with software if the font keeps its
licence and is not sold by itself. JUCE requires an AGPLv3 work to be distributed under the AGPLv3 with its
corresponding source, which this choice satisfies. Every package carries `LICENSE` and `THIRD-PARTY-NOTICES.txt`
with every licence text (`packaging/assemble-notices.py`).

The Shortwav Labs name and symbol are not licensed by the AGPL or any other licence here: the copyright licence of
the files that contain the symbol (`web/assets/shortwav-labs-logo.svg`, `packaging/macos/Resources`) grants no
trademark right to suggest that a work comes from or is endorsed by Shortwav Labs. "Mutable Instruments" is a
trademark of its owner; FRACTURE is an independent adaptation, not affiliated with or endorsed by it.

## Corresponding source, per distributed artifact

| Artifact | Corresponding source |
|---|---|
| macOS AU and VST3, Windows VST3, Linux VST3 (all built the same way) | The tagged commit (`v<version>`): FRACTURE's source; `third_party/JUCE` (submodule, public); `third_party/eurorack` (vendored); `web/` with `web/package-lock.json` (three.js and esbuild from npm by exact version and integrity hash); `assets/pedal`; `CMakeLists.txt`, `packaging/`, `.github/workflows/` (the build and packaging scripts) |
| The pedal's GLB and light maps, in `assets/pedal` and embedded in those binaries | Their preferred form for modification: the editable Blender file, in the source archive `FRACTURE-<version>-pedal-source.zip` attached to the same GitHub release (its sha256 is recorded in [ASSET-SOURCE.md](ASSET-SOURCE.md) at the tagged commit), plus `tools/glb` at that commit (the scripts that make the runtime files from it, `pbr_bake.py` included). Blender 5.2.1 is a generally available program used unmodified. [ASSET-SOURCE.md](ASSET-SOURCE.md) says how to obtain and use them |
| Windows: the statically linked WebView2 loader | Microsoft distributes it as a binary library under BSD-3-Clause: see the owner's decision below |

Every package's `THIRD-PARTY-NOTICES.txt` names the source repository and the release's tag.

**Why the Blender file is not in the repository.** It is 39 MB and changes rarely; the owner preferred a release
attachment to growing the repository's history with binary revisions. Here the archive sits beside the binaries, on the
same release page. The AGPLv3 asks for "equivalent access to the Corresponding Source in the same way through the
same place", allows it on a different server only with "clear directions next to the object code saying where to find
the Corresponding Source", and requires it to stay available "for as long as needed to satisfy these requirements"
(section 6(d)). Hence, as release
obligations (gate `editable-source`, [RELEASE.md](RELEASE.md)): the archive is attached to the draft before it is
published, its hash matches the one recorded at the tag, the release notes say where it is, and it stays attached as
long as that release's binaries are. The repository's `main` carries the runtime files from the merge of P5 on; the
first release and its archive should follow that merge without a long gap.

## The licensing questions for 1.0.0 (2026-12-18)

### 1. The overlay patches: MIT (settled)

The owner approved MIT for FRACTURE's contributions to the upstream MIT files. Each overlay file keeps Émilie Gillet's
copyright line and the full MIT permission text unchanged, adds `SPDX-License-Identifier: MIT`, and states that the
modifications (each marked `FRACTURE MODIFICATION`, Copyright 2026 Shortwav Labs) are under the same MIT terms.
Every commit that touched the overlay is the owner's. **Not covered by the approval:** `beads/fracture_block_size.h`,
FRACTURE's one-constant header that three of those files include as part of the same portability patch, stays
AGPL-3.0-only by the owner's decision (2026-12-18); reusing the overlay elsewhere under MIT means supplying that one
constant.

### 2. The editable artwork source: published as a release attachment (settled)

The preferred form for modifying the pedal's artwork is the Blender file, not the optimized GLB. A sanitized,
self-contained copy of the approved master is the published source; the private design libraries it was built from
(other components, other products' parts, development notes) are not in it ([ASSET-SOURCE.md](ASSET-SOURCE.md)). It
is AGPL-3.0-only like the runtime files. It contains two third-party resources, both packed in the file and both free
to redistribute: the *Studio Small 09* HDRI (Poly Haven, CC0-1.0) and the Doto font (OFL-1.1, used for the display's
lettering; its licence text travels with the archive). Blender's built-in font is not in the file (item 4).

### 3. The bake script: AGPL-3.0-only (settled)

`tools/glb/pbr_bake.py` is the exact file that baked the approved maps: `skills/guitar-gear-materials/scripts/pbr_bake.py`
of `shortwavlabs/agent-skills` at commit `619afbc3cd` (sha256 `b8261282…73ee`; the skill folder's recorded install
hash `a302f6d3` is that commit's tree), unchanged below a five-line header. That repository has no licence file, so it
grants no one else a right to redistribute; the rights are the owner's: the file's only revision before FRACTURE's
bakes came from one pull request whose five commits were all made by the owner's account, and it contains no
third-party code (it imports Python's standard library and Blender's `bpy` only). The repository belongs to
Shortwav Labs and the file's whole history is the owner's own account's: the rights are Shortwav Labs', and its owner
directed this copy's publication under AGPL-3.0-only (2026-12-18). Running it in Blender (GPL-3.0-or-later) is a GPLv3/AGPLv3 combination both
licences permit (section 13 of each). Nothing else of that repository is used or relicensed.

### 4. The legend font: Blender's own font; no obligation found (settled)

The printed legends are geometry made by Blender's text tool from its built-in font, "Bfont" (Type 1, `Bfont 001.001`;
the font has no copyright or notice field). Its history in Blender's own repository:

- Blender 5.2.1 carries the font byte-identical (25,181 bytes, sha256 `a33954fd…56c6`) to the font in Blender's first
  public source release: `source/blender/src/Bfont.c` at `12315f4d0e` (2002-10-12), a generated file ("DataToC output
  of file <Bfont>") whose header is Blender's GPL/BL dual-licence block, "The Original Code is Copyright (C) 2001-2002
  by NaN Holding BV. … The Original Code is: all of this file." The header became GPL-2.0-or-later only in 2008
  (`5e3cffc64a`); the data became `release/datafiles/bfont.pfb` in 2012 (`b97fc46abc`); Blender's `main` holds the
  same bytes (git blob `8faffc39`).
- It is not the DejaVu-based `bfont.ttf` (another file, Blender's former interface font). Who designed the typeface
  is not documented in Blender's repository.

What FRACTURE distributes, kept apart: (a) **the font file: never** (neither the Blender source nor any package
contains it; Blender supplies it); (b) **in the Blender source:** text objects that name Blender's built-in font;
(c) **in the runtime GLB:** meshes of the letter outlines and their baked appearance. Blender's licence page states
that what users create with Blender, ".blend files and other data files Blender can write" included, is theirs to
use. Were the outlines nonetheless held to be covered by the font's licence, that licence is GPL-2.0-or-later, which
may be combined with this AGPLv3 work under GPLv3 (section 13). No notice is required; an attribution row is in the
third-party notices. The approved typography is unchanged.

## The WebView2 loader in the Windows build

**Decision (the owner, 2026-12-23):** the Windows VST3 of 1.0.0 is distributed as built, with Microsoft's loader
statically linked (`JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING`) and the package's BSD-3-Clause `LICENSE.txt` and
`NOTICE.txt` in `THIRD-PARTY-NOTICES.txt`, under AGPL-3.0-only. This is the owner's distribution decision, taken with
the facts below; it is not a legal opinion, and FRACTURE's licence carries no additional permission (option 1). The record of the
question before the decision follows, unchanged except for the status of the options.

**Affects the Windows VST3 binary only.** The macOS build uses WKWebView (part of macOS: a System Library) and the
Linux build WebKitGTK (LGPL, source public, a system package loaded at run time); the source release is not affected.

Facts (2026-12-18; JUCE `be29c814`, WebView2 SDK 1.0.3485.44):

- The Windows build defines `JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1` (`CMakeLists.txt`), so JUCE calls
  `CreateCoreWebView2EnvironmentWithOptions` from `WebView2LoaderStatic.lib`, linked into the plug-in
  (`juce_gui_extra.h`, "Config: JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING"; `juce_WebBrowserComponent_windows.cpp`,
  `createWebViewHandle`). JUCE's only other mode loads `WebView2Loader.dll` at run time (`LoadLibraryA`, or a path
  given by `WebBrowserComponent::Options::WinWebView2::withDLLLocation`).
- Both are Microsoft binaries from the NuGet package `Microsoft.Web.WebView2` 1.0.3485.44 (sha256 `bc09150b…489e`, the
  file CI pins). Its `LICENSE.txt` (read from the package, 2026-12-18) is the 3-clause BSD text, Copyright Microsoft
  Corporation; its `NOTICE.txt` lists third-party components and points to 3rdpartysource.microsoft.com for their
  source. The package holds the loader as binaries only (`WebView2Loader.dll`, `WebView2LoaderStatic.lib`), with
  headers and IDL files and no C or C++ source; no published source of the loader was found.
- Microsoft: "The `WebView2Loader` code needs to be shipped with the app", by statically linking the library or by
  including the DLL ("Distribute your app and the WebView2 Runtime", *Files to ship with the app*). The WebView2
  *Runtime*, which FRACTURE does not ship, "will be included as part of the Windows 11 operating system" (same page).
- AGPLv3 section 1 excludes a work's System Libraries from its Corresponding Source: anything that "(a) is included
  in the normal form of packaging a Major Component, but which is not part of that Major Component, and (b) serves
  only to enable use of the work with that Major Component", a Major Component being an essential component of the
  operating system, a compiler or an object code interpreter.
- JUCE's licence (`LICENSE.md`) offers JUCE under the AGPLv3; neither it, JUCE's documentation of these options, the
  JUCE forum threads nor the WebView2Feedback issues found (searched 2026-12-18; the nearest, #5836, asks Microsoft
  about redistribution in a proprietary application and has no answer from Microsoft) say how an AGPL work should
  treat the loader.
- The FSF's GPL FAQ ("Does the GPL have different requirements for statically vs dynamically linked modules with a
  covered work?"):
  "Linking a GPL covered work statically or dynamically with other modules is making a combined work based on the
  GPL covered work." (https://www.gnu.org/licenses/gpl-faq.html#GPLStaticVsDynamic)

Interpretation:

- The BSD terms are compatible; the question is Corresponding Source. The loader is object code inside the conveyed
  binary, without source.
- **The System Library exception is not established.** Condition (a) asks that the loader be included in the normal
  packaging of a Major Component; Microsoft ships it in a developer SDK package, not with Windows, the WebView2 Runtime
  or the compiler. On the evidence available the exception does not clearly apply.
- **No supported configuration avoids the question.** JUCE's other mode loads `WebView2Loader.dll`, a Microsoft binary
  FRACTURE would then ship beside the plug-in instead of inside it; on the FSF's reading above that is the same
  combined work, so the question stays the same. Microsoft documents what the loader's functions do, not how it finds
  and starts the Runtime, so a self-written loader would rest on behaviour Microsoft does not document (my reading),
  and third-party loaders are new dependencies: neither is a supported configuration.
- Who could raise it: the holders of AGPL-licensed code in the Windows binary, Shortwav Labs (FRACTURE) and Raw
  Material Software (JUCE). Microsoft's licence permits the use.

Options considered before the decision:

1. **An additional permission (AGPLv3 section 7) for FRACTURE's own code**, allowing it to be combined with Microsoft's
   WebView2 loader. Within the owner's power; it covers FRACTURE's code, not JUCE's.
2. **Ask Raw Material Software (JUCE).** The owner wrote to JUCE support on 2026-12-18; the correspondence is kept in
   the owner's private records.
3. **Ask counsel.**
4. **Release macOS (and Linux) first** and Windows once 1 to 3 settle it; this matches the staggered release proposed
   in [RELEASE.md](RELEASE.md).

Not done without the owner's approval: replacing WebView2, changing the rendering architecture, or relaxing a Windows
release requirement.

Draft question for JUCE (2026-12-18): *"JUCE 9.0.3 under the AGPLv3: a Windows plug-in built with
`JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING` links Microsoft's `WebView2LoaderStatic.lib` (BSD-3-Clause, distributed
in binary form only). For works distributed under JUCE's AGPLv3 option, does Raw Material Software consider the
WebView2 loader a System Library under AGPLv3 section 1, or will it grant an additional permission for linking it?
Would loading `WebView2Loader.dll` at run time change your answer?"*

## Upstream terms kept (unchanged from P0)

- Beads (eurorack `f4cfa769`) and stmlib (`e3bd7c9c`) are MIT: every original notice is preserved, including the
  credit to Émilie Gillet and, in `beads.cc`'s adaptations, Frédéric Meslin and Oliver Rockstedt. MIT portions remain
  MIT and are not relabelled as Shortwav Labs code. Only the DSP and its dependency closure are vendored: no
  hardware design, firmware binaries, bootloaders, samples or trademarks.
- FRACTURE uses its own visual identity, not the Mutable Instruments name or logo nor the module's name. Factual
  credit appears in documentation and notices; no endorsement is implied.
- Not in the repository: private project code, third-party product artwork, proprietary impulse responses, paid
  assets, guitar recordings without permission, secrets, or private agent transcripts. Tests use self-generated
  stimuli.
