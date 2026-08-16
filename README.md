# OBS Text Slide Show

OBS Text Slide Show adds a text slideshow source for live overlays in OBS Studio 32.2.1 or later. One source can present:

- Legacy / Transparent text using the native OBS text renderer
- Modern Speaker lower thirds
- Balanced multiline Quotes
- One- or two-line Hymn lyrics
- Clear cues that remove the overlay without ending the slideshow
- Per-slide preset switches that remain active for following slides

Linux uses **Text Slide Show (Free Type 2)**. Windows uses **Text Slide Show (GDI+)**; the Windows code and syntax contracts are maintained, but a current native Windows x64 package and runtime verification are still pending.

[DistroAV](https://github.com/DistroAV/DistroAV) is a separate, optional OBS plugin. OBS Text Slide Show does not provide NDI input or output.

## Installation

Always close OBS completely before installing or replacing a plugin. Check the system tray or process list if OBS appears closed but installation reports that a file is busy.

### Packaged release

Use only a release asset that explicitly lists OBS Studio 32.2.1 or later as supported. Phase 5.1 has not been published yet.

On Linux, a user-local installation has this layout:

```text
~/.config/obs-studio/plugins/obs-text-slideshow/
├── bin/64bit/obs-text-slideshow.so
└── data/locale/*.ini
```

Extract or copy the packaged plugin so the `bin` and `data` directories appear at those exact locations. Ensure `obs-text-slideshow.so` is executable.

On Windows 11, the expected user-local layout is:

```text
%APPDATA%\obs-studio\plugins\obs-text-slideshow\
├── bin\64bit\obs-text-slideshow.dll
└── data\locale\*.ini
```

A current Windows Phase 5.1 release package has not yet completed native Windows build and runtime verification. Do not substitute the Linux `.so` file on Windows.

### Building from source

The supported build uses CMake 3.28 or newer, Qt 6, and the OBS 32.2.1-or-later development files. Build the plugin as an ordinary user; do not use old privileged repository build scripts.

For Ubuntu 24.04, install `cmake`, `ninja-build`, `pkg-config`, `libobs-dev`, `libsimde-dev`, and `qt6-base-dev` using the distribution package manager, then run:

```bash
cmake --preset ubuntu-x86_64
cmake --build --preset ubuntu-x86_64 --parallel
ctest --preset ubuntu-x86_64
cmake --install build_x86_64 --prefix package
```

The staged module and locale files will be under `package/`. Copy them into the Linux user-local layout only after closing OBS.

The Windows source includes Visual Studio 2022 presets:

```powershell
cmake --preset windows-x64
cmake --build --preset windows-x64 --parallel
ctest --preset windows-x64
```

These commands describe the intended source build; current Windows x64 package/runtime verification remains pending.

## Add the source in OBS

1. Add your camera or video source to the scene.
2. In the **Sources** panel, click **+** and add **Text Slide Show (Free Type 2)** on Linux or **Text Slide Show (GDI+)** on Windows.
3. Keep Text Slide Show above the camera in the Sources list. Source order matters: OBS draws higher sources over lower sources.
4. Open the Text Slide Show source’s **Properties**.
5. Choose the initial **Overlay preset**. It controls the first cue and every following untagged cue until an `@preset` command changes it.
6. Choose one input method:
   - Add entries directly to **Slide Texts**.
   - Enable **Read from single file** and choose one UTF-8 text file.
   - Enable **Read from multiple files** so each file becomes one cue.
7. Click **OK**, then open **Docks → OBS Text Slide Show**.
8. Choose the source in the dock’s Preview or Program tab and click a cue row to select it. Use OBS Media Controls or the plugin’s Play/Pause, Previous, Next, and other configured media hotkeys for playback.

In Studio Mode, Preview and Program are independent. Select cues on the matching dock tab, then use OBS’s normal scene transition to take Preview to Program.

## How the text-file workflow works

The **Overlay preset** selected in Properties is active at the beginning of the slideshow. A valid `@preset` directive changes the active preset from that cue forward. It stays active until another valid directive changes it.

- Pressing Enter once creates a **line break** inside the current cue.
- One **completely blank line** starts a new slideshow cue when the default delimiter is used.
- Do not place a completely blank line inside a cue when using the default delimiter.
- If **Custom Delimiter** is enabled, put the configured delimiter on its own line between cues.
- Save text files as UTF-8. UTF-16 is not supported.
- A directive must be on the first non-empty line of its cue.
- Directives are control commands and are not displayed.
- Leading or trailing whitespace-only lines at cue boundaries are ignored for rendering. Intentional line breaks between visible content lines are preserved.

Seeking directly to a row, going Previous or Next, looping, reloading, and automatic playback all use the same preset sequence calculated from the start of the slideshow.

## Directive reference

Braces are not part of these commands. Preset names are case-insensitive, and surrounding whitespace is ignored.

| Directive | Expected cue content | Remains active for later untagged cues? |
|---|---|---|
| `@preset speaker` | Speaker name, then optional detail/title lines | Yes |
| `@preset quote` | Quotation, then optional attribution | Yes |
| `@preset hymn` | One or two visible lyric lines | Yes |
| `@preset clear` | Normally no content; produces no overlay | Yes, until another valid directive |

An unknown directive or `@preset` without a name creates a transparent invalid cue and does not change the last valid active preset. Its content is suppressed, and the OBS log and dock identify the problem.

## Content formatting

### Speaker

```text
@preset speaker
David A. Bednar
Of the Quorum of the Twelve Apostles
```

The first non-empty content line is the name. Remaining non-empty lines form one detail/title block. A name-only Speaker cue is valid.

### Quote

```text
@preset quote
Faith is not to have a perfect knowledge of things;
therefore if ye have faith ye hope for things which are not seen, which are true.
— Alma 32:21
```

The final non-empty line is attribution only when it begins with an em dash (`—`), en dash (`–`), or two hyphens (`--`). Otherwise it remains part of the quotation.

### Hymn

```text
@preset hymn
His house shall there be reared,
His glory to display,

And people shall be gathered there
To sing the songs of Zion.

There is beauty all around
When there's love at home.
```

`@preset hymn` is needed only when switching into Hymn. The next two untagged cues remain Hymn. Each cue should contain one or two visible lyric lines, and one completely blank line separates the cues. One lyric line is vertically centered. More than two lyric lines are retained but generate an operator warning asking you to split them. Do not add an extra completely blank line inside a lyric cue.

### Clear

```text
@preset clear
```

Clear produces a transparent, navigable cue and remains active until another valid preset directive appears. Text placed after `@preset clear`, or in an untagged cue while Clear remains active, is suppressed and generates an operator warning.

## Complete mixed example

Set the source-level Overlay preset to **Speaker**, save the following as a UTF-8 `.txt` file, and leave Custom Delimiter disabled:

```text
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

And people shall be gathered there
To sing the songs of Zion.

There is beauty all around
When there's love at home.

@preset clear
```

The resulting cue order is:

1. Speaker, inherited from the source-level preset
2. Clear
3. Quote
4. Clear
5. Hymn, explicit switch
6. Hymn, inherited
7. Hymn, inherited
8. Clear

## Legacy background

Legacy / Transparent can optionally draw a solid-color rectangle behind its native text:

- **Enable background** turns it on.
- **Background color** selects the color.
- **Background opacity** ranges from 0% (transparent) to 100% (opaque).

The option is disabled by default for compatibility. It applies only to Legacy / Transparent cues and covers the native Legacy text source’s existing bounds. It does not make Legacy full-canvas and does not alter the text font, position, outline, shadow, wrapping, custom size, or source dimensions.

## Troubleshooting

### The dock is missing

Open **Docks → OBS Text Slide Show**. If the entry is absent, confirm the plugin module and locale data are installed in the correct directories, then restart OBS.

### The plugin source is missing

On Linux, look for **Text Slide Show (Free Type 2)**. On Windows, look for **Text Slide Show (GDI+)**. Confirm OBS is 32.2.1 or later and that the module matches your operating system and CPU architecture.

### The overlay is behind the camera

Move Text Slide Show above the camera/video source in the Sources list.

### The overlay is cropped or moved

Select the Text Slide Show source, then use **Transform → Reset Transform**. Confirm the OBS base canvas resolution is configured as intended.

### A directive appears as text

The directive must be the first non-empty line of its cue and must use one of the four documented names without braces. Confirm the installed plugin includes per-slide preset support.

### The preset does not switch

Check spelling, place the directive on the first non-empty line, and ensure a completely blank line separates cues. Invalid directives intentionally leave the last valid preset active for the following cue.

### A Hymn has an extra blank line

Do not add a completely blank line inside a lyric cue. Save the file and reopen the source Properties to rebuild it. Phase 5.1 removes whitespace-only lines at cue boundaries; update the plugin if an older version still shows vertical displacement.

### A Hymn contains more than two lines

Split the extra lyrics into the next cue using one completely blank separator line. The directive does not need to be repeated while Hymn remains active.

### Clear appears not to work

Clear means the slideshow source is fully transparent, so the camera remains visible. Select a later cue with another preset directive to show an overlay again.

### File changes do not appear

Save the file as UTF-8, then open the source Properties and click **OK** to force a rebuild. Modern individual-file cues refresh when the slideshow is rebuilt; Legacy native file behavior remains unchanged.

### The OBS log reports a default-canvas warning

The following warning is known and nonfatal with OBS 32.2:

```text
Attempted to add Scene without specifying a canvas! Using default canvas instead.
```

The plugin intentionally uses OBS’s safe private-scene API to avoid a startup deadlock in the public canvas-publication path.

### OBS remains running in the background

Do not replace plugin files while OBS is still running. Close OBS normally, check the system tray and process list, and wait for the process to exit before installing or rolling back the plugin.

## Build and compatibility status

- Linux x86-64 is validated with warnings-as-errors builds, CTest, GCC analyzer checks, AddressSanitizer, UndefinedBehaviorSanitizer, leak detection, and a bounded OBS 32.2 runtime startup/unload test when the host is available.
- OBS Studio 32.2.1 or later is required.
- FreeType is the validated Linux native text path.
- Windows GDI+ code receives warnings-as-errors syntax and shared-model contract validation on Linux. A current native Windows x64 build, packaged artifact, and OBS runtime test are still pending.
- DistroAV is optional and separate. Runtime coexistence testing with DistroAV remains pending.
- The plugin is not described as production-ready for Windows until native Windows packaging and runtime gates are complete.
