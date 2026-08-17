# Phase 5 progress — mixed per-slide overlay presets

Date: 2026-08-15

## Root architecture and parsing decisions

- Added a platform-independent `OverlayParsedCue` model in `src/overlay-cue.h` and `src/overlay-cue.cpp`. It retains the exact raw slide text, directive state/value, effective preset, renderable content, Speaker name/detail, Quote text/attribution, Hymn visible-line count, Clear state, validation state, dock label, and warning text.
- Manual entries, slides produced by single-file parsing, and each multiple-file entry all pass through the same cue parser in `add_text_src`. FreeType and GDI+ receive the already-resolved preset and renderable content; neither platform parses directives.
- The saved OBS settings array, file contents, existing delimiter parser, and raw `text_data` copy are never rewritten or normalized.
- Untagged slides use the source-level Overlay Preset. An untagged Legacy / Transparent slide follows the original native source, sizing, alignment, transition, and file behavior.
- A hidden private `obs-text-slideshow-overlay-state` source is the first child in every modern cue scene. It supplies stable full-canvas dimensions and draws that cue's banner. Text children are added above it. Clear and invalid cues keep this full-canvas child but draw no pixels.
- The parent slideshow no longer draws a source-level banner. Each transition target is one complete private scene containing its banner and text, preventing stale banners/text and allowing all existing transition types to act on the whole overlay.
- Internal scenes continue to use `obs_scene_create_private(nullptr)`. Contract tests reject `obs_canvas_scene_create`, `obs_canvas_scene_remove`, and owner-canvas publication paths. The accepted default-canvas warning is unchanged.

## Directive grammar

- Only the first non-empty line is examined.
- Leading/trailing whitespace is ignored and matching is case-insensitive.
- Canonical forms are `@preset speaker`, `@preset quote`, `@preset hymn`, and `@preset clear`; braces are not part of the grammar.
- `@preset` must end or be followed by whitespace. The remaining trimmed text is the name. A missing or unsupported name creates an invalid cue.
- The recognized directive and any blank lines before it are excluded from renderable content and the Hymn visible-line count, but the raw stored text remains byte-for-byte unchanged.

## Cue behavior

- Speaker: first non-empty content line is the name; all remaining non-empty content lines form one cohesive detail child. Name-only cues are valid. Phase 4.3 typography/layout is reused.
- Quote: the final non-empty content line becomes attribution only when it begins with an em dash, en dash, or two hyphens. The balanced Phase 4.3 shared wrapper still creates one multiline quote child plus an optional attribution child.
- Hymn: one or two visible lyric lines are the intended contract. The directive is excluded from the count. More than two lines are retained and rendered without truncation, log `Hymn cue has more than two visible lyric lines; split the lyrics into another slide`, and show `Hymn warning — split into two slides` in the dock. Localized Properties help tells operators to place additional lyrics in the next slide.
- Clear: remains a real slideshow index and presents a transparent full-canvas scene with no text/banner. It is not filtered as empty and participates in Previous, Next, timed play, pause, loop, hide-at-end, and transitions.
- Invalid: unsupported/missing preset names remain navigable but create transparent full-canvas cues. Content/directive cannot air. OBS logs the invalid name (or missing-name warning), and the dock shows `Invalid preset — <name>`.

## Transitions

- Cut, Fade, Swipe, and Slide continue to use the selected existing OBS transition.
- Speaker → Clear, Clear → Quote, Quote → Clear, Clear → Hymn, Hymn → Hymn, Hymn → Clear, Speaker → Quote, and Quote → Hymn all resolve to same-size complete cue scenes.
- No cross-preset Fade fallback is needed because the banner and text are now inside the same transition target. Clear is a transparent target, not an end marker.

## Backward compatibility

- Existing source IDs, settings keys, preset serialization, text/file settings, parsing delimiters, source discovery, dock controls, slideshow indices, playback, Studio Mode, and native FreeType/GDI+ variants are preserved.
- Legacy typography/rendering was not changed.
- Phase 4.3 sans-serif typography, white/no-effect text, `#005175` palette, 0.86 banner opacity, safe regions, fades, and lower-third geometry are unchanged.

## Files changed

- Build: `CMakeLists.txt`, `tests/CMakeLists.txt`.
- Shared cue model: `src/overlay-cue.h`, `src/overlay-cue.cpp`.
- Shared layout/composition: `src/overlay-preset.h`, `src/overlay-preset.cpp`, `src/overlay-render.h`, `src/overlay-render.cpp`.
- Slideshow integration: `src/obs-text-slideshow.h`, `src/obs-text-slideshow.cpp`, `src/obs-text-freetype2-slideshow.cpp`, `src/obs-text-gdiplus-slideshow.cpp`, `src/plugin-main.cpp`.
- Localization: all five files under `data/locale/`.
- Tests: `tests/test-main.cpp`, `tests/check-overlay-integration.cmake`, `tests/check-overlay-localization.cmake`.

## Tests added

- First-non-empty-line recognition, leading whitespace/blank lines, case-insensitive names, directive stripping, and later-line non-recognition.
- Untagged source-level fallback and raw-text preservation.
- Speaker name-only/name-detail, Quote with/no attribution, and em dash/en dash/two-hyphen attribution prefixes.
- One-line/two-line/oversized Hymn behavior and directive-excluded line count.
- Clear transparency, full-canvas dimensions, serialization/reload, index preservation, and Previous/Next/automatic navigation.
- Invalid and missing names, safe content suppression, warnings, and dock labels.
- Manual, default blank-line single-file, and multiple-file parsing through the shared model; existing custom delimiter tests remain.
- All required cross-preset transition pairs maintain identical canvas dimensions.
- Static integration contracts require one private complete cue scene, cue-local state/banner rendering, shared parsing, native no-wrap behavior, FreeType/GDI+ integration, hidden internal source registration, and absence of the Phase 4.1 public-canvas deadlock path.
- Existing Phase 4.3 tests continue to cover exact Alma four-line composition, Speaker subtitle fitting, readable font ranges, text-before-fade constraints, typography faces/fallbacks/effects, and exact color/fade geometry.

## Validation results

- Fresh RelWithDebInfo warnings-as-errors configure/build in `build-audit/phase5-final-build`: passed.
- Complete fresh CTest: 4/4 passed.
- Ubuntu CI preset configure/build/CTest: passed, 4/4.
- GCC 13 `-fanalyzer` production module: passed. The first completely unfiltered warnings-as-errors run reproduced GCC's existing false `-Wanalyzer-malloc-leak` diagnostic inside libstdc++ `unordered_set`. The established analyzer gate excluded only that compiler false-positive class; all other analyzer diagnostics remained errors. New string-assembly diagnostics were removed through code refactoring rather than suppression.
- ASan + UBSan build and CTest with `detect_leaks=1`, `halt_on_error=1`: passed, 4/4.
- Windows GDI+ platform-neutral `-std=c++17 -Wall -Wextra -Werror -fsyntax-only`: passed. A native Windows/MSVC build cannot run on this Linux host.
- `ldd -r` on the final module: passed with no missing libraries or unresolved symbols.
- Expected module/OBS symbols: exported `obs_module_load`/`obs_module_unload`; imports include `obs_scene_create_private`, `obs_scene_add`, `obs_source_create_private`, `obs_register_source_s`, transition, video-info, graphics, and dock APIs. `obs_canvas_scene_create` is absent.
- `git diff --check`: passed.

## Packaging, installation, and runtime evidence

- Staged installation tree: `build-audit/phase5-stage`.
- Final executable artifact: `build-audit/phase5-final-artifact/obs-text-slideshow.so`.
- SHA-256: `dd3ca399590f987ccf6f1328b91d3f125eb144668004e9b9e115e1b12d00afc0`.
- Installation/runtime safety checks both found unrelated `PID 87311: obs --verbose`.
- Per instruction, no installed file was backed up/replaced and that process was not signaled or controlled. The bounded OBS 32.2 startup/unload test was therefore skipped exactly because OBS was already running.
- Installed module remains Phase 4.3 at `/home/tatel/.config/obs-studio/plugins/obs-text-slideshow/bin/64bit/obs-text-slideshow.so`, SHA-256 `8a929f1067935c97be36e03c08262471db3410d6bc99c9a92b97244719dc4354`.
- Validated Phase 4.3 rollback source: `build-audit/phase4-3-final-artifact/obs-text-slideshow.so` (same installed SHA-256).

## Manual seven-cue fixture

In default single-file mode, the existing delimiter is one blank line. Put exactly one empty line between each block below; do not add blank lines inside a cue:

```text
@preset speaker
David A. Bednar
Of the Quorum of the Twelve Apostles

@preset clear

@preset quote
Faith is not to have a perfect knowledge of things;
therefore if ye have faith ye hope for things which are not seen, which are true.
— Alma 32:21

@preset clear

@preset hymn
His house shall there be reared,
His glory to display,

@preset hymn
And people shall be gathered there
To sing the songs of Zion.

@preset clear
```

When Custom Delimiter is enabled, the existing parser instead requires the configured delimiter on its own line between cues. Phase 5 does not change that behavior.

## Known limitations

- The required real OBS startup and mixed-sequence visual test could not safely run while the unrelated OBS process was active. No visual approval is claimed.
- Linux cannot execute the GDI+ runtime path; only its warnings-as-errors syntax contract ran locally.
- Modern slides read from individual files are refreshed when the slideshow is rebuilt; the untouched legacy native-file child retains its original independent file behavior.

## Commits

- `d8ad801` — `feat: support per-slide overlay preset cues`
- `2399638` — `test: cover mixed overlay cue parsing and composition`
- `85cd654` — `fix: keep cue parser analyzer-clean`
- `2f189ba` — `test: strengthen cue lifecycle and help contracts`

# Phase 5.1 — Persistent switches, Hymn boundary repair, and Legacy background

## Reproduction and root cause

- The representative single-file fixture was captured as a regression before production changes (`30a75c2`). The default blank-line delimiter itself produced the expected cue boundaries.
- Phase 5 resolved every untagged cue from the source-level preset. After an explicit `@preset hymn`, the following untagged lyric cues therefore reverted to the source-level Speaker preset. The Speaker name/detail layout made the lyric pair look as though an extra return had been inserted.
- A second boundary weakness was confirmed in shared renderable-content construction: whitespace-only lines at the beginning or end of a raw cue could survive custom-delimiter and multiple-file paths. Hymn line extraction then had no canonical boundary-normalization guarantee.
- The repair is in the shared, platform-independent cue model. It removes only delimiter-related leading/trailing empty or whitespace-only lines after directive recognition, retains intentional interior line breaks, never changes `raw_text`, and feeds the same normalized content to FreeType and GDI+.
- The regression fixture now resolves both untagged lyric cues as Hymn and produces exactly two non-empty visible lyric lines for each. One-line cues remain one centered line; directives never count as visible lyrics.

## Persistent resolver semantics

- The source-level Overlay Preset initializes an `active_preset` at index zero.
- Cue resolution always scans in slideshow order. A valid first-non-empty-line directive applies to its own cue and updates `active_preset`; untagged cues inherit that value until the next valid directive.
- Canonical, case-insensitive commands are `@preset speaker`, `@preset quote`, `@preset hymn`, and `@preset clear`. Leading/trailing whitespace is ignored; braces are not valid syntax.
- Direct seeking, Previous, row selection, loop-to-start, reload, file refresh, Preview/Program, and automatic playback use the already order-resolved cue vector. A rebuild always begins again from the source-level preset, so navigation history cannot affect the effective preset.
- `@preset clear` persists. Clear and following untagged cues remain transparent until another valid switch. Content after an explicit Clear is suppressed and warned.
- Invalid or missing names create a navigable transparent invalid cue, retain their operator label/warning, suppress all cue content, and do not mutate the last valid active preset. The following untagged cue resumes that last valid preset.
- Manual input, single-file input, and multiple-file input all call the same sequential resolver. Slideshows with no directives continue to use the source-level preset for every cue.

## Legacy / Transparent background

- New persisted settings are `legacy_background_enabled`, `legacy_background_color`, and `legacy_background_opacity`.
- Defaults are disabled, black (`#000000`), and 50%; opacity is clamped to 0–100%. Disabled bypasses the compositor and creates the original native Legacy source exactly as before.
- Enabled Legacy rendering wraps the native FreeType/GDI+ text child in the existing private overlay-state source. A platform-independent libobs graphics rectangle is drawn first, then the native text child. Width and height are read directly from that child, so the background covers only Legacy's existing output bounds and does not make Legacy full-canvas.
- The shared private source is registered once as an OBS composite, supplies the required no-audio callback, enumerates its child, releases the child reference on destruction, and updates both background and native child settings. Runtime shutdown reports zero OBS leaks.
- The controls are visible only for Legacy / Transparent. They have no effect on Speaker, Quote, Hymn, Clear, or invalid cues. Five locale files contain the new labels/help.

## README and operator contract

- `README.md` is now a public beginner guide covering purpose and platform source names, OBS 32.2.1+, DistroAV/NDI separation, packaged installation versus source builds, click-by-click source and dock setup, source ordering, default/custom delimiter behavior, UTF-8 files, persistent directives, content formatting, the complete tested mixed example, Legacy background controls, troubleshooting, and honest Linux/Windows compatibility status.
- `tests/fixtures/readme-mixed-example.txt` is the exact copyable README example. A CMake contract reads both files and a resolver test proves the documented sequence: Speaker, Clear, Quote, Clear, Hymn, inherited Hymn, inherited Hymn, Clear.
- Under the default delimiter, one completely blank line separates cues. A line break inside a cue creates another visible line. A custom delimiter must be placed on its own line. Hymn cues contain one or two visible lines and subsequent untagged cues remain Hymn after one explicit switch.

## Files changed

- Public documentation: `README.md`.
- Shared model/resolver: `src/overlay-cue.cpp`, `src/overlay-cue.h`, `src/overlay-preset.cpp`, `src/overlay-preset.h`.
- OBS integration and Legacy compositor: `src/obs-text-slideshow.cpp`, `src/obs-text-slideshow.h`, `src/obs-text-gdiplus-slideshow.cpp`, `src/overlay-render.cpp`, `src/overlay-render.h`.
- Localization: `data/locale/de-DE.ini`, `en-US.ini`, `it-IT.ini`, `tr-TR.ini`, `zh-CN.ini`.
- Tests: `tests/CMakeLists.txt`, `tests/test-main.cpp`, `tests/check-overlay-integration.cmake`, `tests/check-overlay-localization.cmake`, `tests/check-readme.cmake`, `tests/fixtures/readme-mixed-example.txt`.
- Audit record: `build-audit/PHASE5_PROGRESS.md`.

## Focused test coverage

- Source-level initialization; same-cue application; persistence across untagged cues; multiple switches; direct selection; Previous; loop reset; reload recomputation; Clear persistence; invalid/missing-name state retention.
- Manual, single-file, multiple-file, default blank-line delimiter, custom delimiter, LF/CRLF, cue boundary whitespace, no-directive compatibility, inherited Hymn, and the exact originally reported fixture.
- One/two-line Hymn extraction, no directive line, no boundary return, intentional interior lines, oversized-Hymn warning, and dock labels.
- Legacy disabled compatibility, enablement, color/opacity serialization, clamping, zero/full alpha, Legacy-only applicability, FreeType/GDI+ integration, child ordering, and unchanged native dimensions.
- README required sections/phrasing, forbidden private/internal material, and byte-consistent mixed fixture.
- Existing Phase 5 transition/full-canvas/Clear/invalid tests and Phase 4.3 typography/color/fade tests remain active. Canvas contract tests prohibit `obs_canvas_scene_create`, `obs_canvas_scene_remove`, and owner-canvas publication.

## Final validation

- Fresh RelWithDebInfo warnings-as-errors build (`build-audit/phase5-1-final-release`): passed.
- Complete CTest: 5/5 passed.
- Fresh Ubuntu CI preset (`build-audit/phase5-1-ci-final`) and CTest: passed, 5/5.
- Unfiltered GCC 13 Debug `-fanalyzer` production target: failed only on two instances of GCC's known false `-Wanalyzer-malloc-leak` report in libstdc++ `unordered_set` allocation. This unfiltered result is intentionally reported, not described as passing.
- Established GCC analyzer gate (`-fanalyzer -Wno-analyzer-malloc-leak`, all other diagnostics as errors): passed the production target.
- ASan + UBSan build and CTest with `ASAN_OPTIONS=detect_leaks=1`: passed, 5/5, with no sanitizer or leak report.
- Windows GDI+ platform-neutral `g++ -std=c++17 -Wall -Wextra -Werror -fsyntax-only`: passed. Native Windows x64 compilation, packaging, and runtime remain pending.
- `ldd -r`: passed with no unresolved symbols.
- Symbol contract: `obs_module_load`/`obs_module_unload` exported; required OBS/private-scene/source/dock symbols imported; prohibited canvas publication symbols absent.
- Deadlocking canvas source-symbol prohibition, `git diff --check`, README command/example review, localization contract, and README fixture parse: passed.

## Packaging, installation, runtime, and rollback

- Final module: `build-audit/phase5-1-final-artifact/obs-text-slideshow.so`.
- SHA-256: `b7c876b40492d2ae3b0a54898c8ffa94533413b3ad57a0ec54494152ddc3c7f9`.
- Installed module: `/home/tatel/.config/obs-studio/plugins/obs-text-slideshow/bin/64bit/obs-text-slideshow.so`, mode `0755`, same SHA-256. All five installed locales match the repository payload hashes.
- Pre-install Phase 5 module/locales: `build-audit/phase5-1-runtime-backup/obs-text-slideshow`; module SHA-256 `dd3ca399590f987ccf6f1328b91d3f125eb144668004e9b9e115e1b12d00afc0`.
- Roll back while OBS is closed with:

```bash
install -m 0755 build-audit/phase5-1-runtime-backup/obs-text-slideshow/bin/64bit/obs-text-slideshow.so "$HOME/.config/obs-studio/plugins/obs-text-slideshow/bin/64bit/obs-text-slideshow.so"
install -m 0644 build-audit/phase5-1-runtime-backup/obs-text-slideshow/data/locale/*.ini "$HOME/.config/obs-studio/plugins/obs-text-slideshow/data/locale/"
```

- Bounded runtime used the host's installed OBS 32.2.0 (Linux). Startup completed with the existing saved source and with the README fixture. This host is one patch below the documented 32.2.1 minimum, so it is useful compatibility evidence but not a claim of an OBS 32.2.1 runtime gate.
- Real dock selection produced Speaker, Clear, Quote, Clear, explicit Hymn, two inherited Hymns, and final Clear. Screenshots confirm exactly two visible lines with identical vertical rhythm in each inherited Hymn and complete transparency on Clear.
- Legacy runtime covered disabled; black 50%; `#005175` 50%; `#005175` 0%; and `#005175` 100%. Disabled retained native bounds/rendering, 0% was transparent, and 100% sampled the exact configured color. The final unified compositor was rechecked disabled and at `#005175` 50%.
- Every owned OBS run was stopped with TERM; KILL was never used. Plugin unload completed and final controls reported `Number of memory leaks: 0`.
- The accepted `Attempted to add Scene without specifying a canvas! Using default canvas instead.` warning remained. Host-wide NVIDIA encoder absence and frontend callback-removal messages reproduce outside this feature/with the prior Phase 5 module and are not new plugin failures.
- Temporary scene collections were moved into `build-audit/phase5-1-runtime-backup`; only the user's original `Untitled.json`/backup remain in the live collection directory. Original `Untitled.json` and `global.ini` hashes match their pre-test backups.

## Transition and safety decisions

- Cue scenes remain complete overlay states with stable full-canvas modern/Clear/invalid dimensions. Cut, Fade, Swipe, and Slide continue to transition the banner and text together; Clear is a transparent cue, not slideshow end. No cross-preset fallback was required.
- `obs_scene_create_private(nullptr)` remains unchanged. The accepted default-canvas warning remains nonfatal. No public owner-canvas publication API was introduced.
- Callback, child-source, private-scene, graphics, and unload ownership retain the established lifecycle. Runtime and sanitizer leak gates passed.

## Known limitations

- Native Windows x64 build/package/runtime verification remains pending; Linux cannot execute GDI+.
- DistroAV coexistence runtime testing remains pending. The plugin does not provide NDI.
- The available runtime host is OBS 32.2.0, while the published minimum is OBS 32.2.1.
- Final visual approval across the user's production camera/scene collection and all transition timings remains an operator acceptance step; automated layout/transition contracts and bounded local visuals passed.

## Phase 5.1 commits

- `30a75c2` — `test: reproduce inherited Hymn boundary defect`
- `4d6f7a9` — `feat: persist cue presets and add legacy backgrounds`
- `8160cd7` — `test: cover persistent cues and legacy backgrounds`
- `cf2163c` — `docs: explain persistent mixed-overlay workflows`
- `1183b81` — `fix: satisfy OBS composite audio contract`
- `0c58d6d` — `fix: unify private overlay compositor lifecycle`
