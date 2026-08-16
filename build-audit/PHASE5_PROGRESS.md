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
