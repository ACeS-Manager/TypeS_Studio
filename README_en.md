# TypeS_Studio User Manual (README)

**TypeS_Studio Ver 1.0.0** is a dialogue typewriter and audiovisual synchronization engine built specifically for **AviUtl ExEdit2 (V2.1.17+)**. By embedding lightweight command tags directly into native text objects, you can achieve **character-by-character reveal, dual-channel outline-preserving coloring, screen impact shake, per-character trembling, real-time multi-track audio mixing, cross-track speech interruption, looping ambient audio control**, and **standalone WAV / script frame table export** right on the timeline.

- Parts of this plugin were developed with the assistance of Gemini 3.1 Pro and Gemini 4 Neon.
- **All command tags** in this plugin have been tested and confirmed to work with **AviUtl2's default language pack (Japanese)** and the **Simplified Chinese localization patch**. For other languages or localization patches, please test them yourself and contact the author if needed (in theory, English is also supported, though it has not been explicitly tested).
- Diagnostic log messages and UI labels are currently in **Simplified Chinese**. Support for additional UI languages is planned for future updates. *(Throughout this manual, UI labels and log texts that currently appear in Chinese in the software are noted in the format: `English Translation (Original Chinese)`.)*
- **All command tags** in the standalone **HTML** rehearsal tool have likewise been confirmed to work with both **AviUtl2's default Japanese and Simplified Chinese patches**. Multi-language support for the HTML tool is also planned (in the meantime, you can use your browser's built-in page translation feature).
- Non-Chinese versions of this README may contain minor traces of machine translation.
- This plugin is built for **AviUtl ExEdit2 V2.1.17 and above**, and is **NOT compatible with AviUtl 1 (classic)**. There are currently no plans to port it to AviUtl 1.

### Included Files
1. **TypeS_Studio.aux2**: Core C++17 dual-engine plugin providing two filter components under the `TypeS` category:
   - Video Filter: **Typewriter (打字机 (TypeS_Typewriter))**
   - Audio Input Filter: **Audio Master (音频总控 (TypeS_AudioMaster))**
2. **TypeS_Rehearsal.html**: Zero-dependency, single-file browser rehearsal & teleprompter tool featuring real-time audio preview, syntax highlighting, error checking, and one-click formatted copying. Its timing and parsing math matches the C++ plugin 1:1.
3. **TypeS_Studio.ini** *(auto-generated in the plugin folder after first configuration)*: Persistently stores your sound library path and HTML rehearsal tool path.

---

## 1. Installation & Environment Setup

### 1.1 Plugin Installation
Place `TypeS_Studio.aux2` into your AviUtl ExEdit2 `plugin` directory. It is recommended to place `TypeS_Rehearsal.html` in the **same folder as the plugin**, the **plugin's parent folder**, or the **same folder as your `.aup2` project file** so it can be launched directly from inside AviUtl2.

### 1.2 Sound Library (`sounds` Folder) Setup
The plugin searches for your audio library in the following priority order:
1. The folder manually specified in the **Sound Library Folder (音效库文件夹)** field of the Audio Master panel;
2. The saved path stored in `TypeS_Studio.ini`;
3. A `sounds` folder inside the currently open project file's directory;
4. A `sounds` folder inside the plugin's directory or its parent directory;
5. The default relative path `sounds`.
*(Methods 1 and 2 support custom folder names.)*

**Supported Audio Formats**:
- **Native High-Speed Decoding**: `.wav` (supports 8/16/24/32-bit integer PCM and 32/64-bit floating-point WAV, with built-in automatic resampling; no external tools required).
- **Extended Format Decoding**: `.mp3`, `.ogg`, `.flac`, `.m4a`, `.aac` (requires `ffmpeg.exe` to be placed in the plugin directory, the plugin's parent directory, or added to your system `PATH`).
- **Default Voice**: When no voice is explicitly specified in a script, the engine looks for an audio file named `default` (e.g., `default.wav`).

### 1.3 Building from Source (Optional)
If you wish to compile the plugin yourself, place a portable MinGW-w64 distribution in a `mingw64` folder at the project root, keep the `include` and `src` directories intact, and double-click `build.bat` (provided in the source repository) to build the statically linked `TypeS_Studio.aux2`.

---

## 2. Quick Start (5-Step Guide)

### Step 1: Draft Your Script in the Rehearsal Tool (Recommended)
Double-click `TypeS_Rehearsal.html` (or launch it from the AviUtl2 menu), import your `sounds` folder, and preview/tune your dialogue timing. When finished, click the green button: **Normalize & Copy for AviUtl2 (📋 规范化并复制进 AviUtl2)**.

### Step 2: Create a Text Object in AviUtl2
Add a native Text object to the timeline and paste your script. Be sure to verify these two native Text object settings:
- **Must be checked**: `文字毎に個別オブジェクト` / **Individual objects** (每字独立对象).
- **Must be set to 0**: `表示速度` / **Display speed** (显示速度) = `0`, to prevent conflicts with the plugin's character-reveal engine.

### Step 3: Attach the Video Typewriter Filter
Add the video filter to the text object: `TypeS` → **Typewriter (打字机 (TypeS_Typewriter))**. The canvas will now respond to speed, pause, coloring, and shake commands in your script.

### Step 4: Place the Global Audio Master
On any free track, add a media object: `TypeS` → **Audio Master (音频总控 (TypeS_AudioMaster))**, and stretch its duration to cover every timeline range **across the entire video project** where dialogue audio should play. **You only need to add this once per project.**
- The Audio Master automatically scans all **unhidden tracks** in the project for TypeS text objects and mixes typing voices, SFX, and looping tracks in real time.
- Even when multiple text objects speak simultaneously across tracks, you only need **one** Audio Master object for full mixing and cross-track interruption.

### Step 5: Export Standalone Audio (Optional)
Click **Export Standalone WAV & Script Frame Table (💾 导出独立 WAV 与剧本帧表)** on the Audio Master panel (or via the top menu) to render a frame-accurate 16-bit stereo WAV file alongside a synchronization check report.

---

## 3. Panel Controls & Menu Reference

### 3.1 Typewriter (打字机 (TypeS_Typewriter)) Controls
| Control Name (Original Chinese) | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| Index Alignment Mode (序号对齐模式) | Dropdown | Auto Align (自动对齐 (推荐)) | Matches the host's per-character indexing behavior. Options: Auto Align (自动对齐 (推荐)) / Skip Whitespace & Newlines (跳过空白与换行 (标准)) / Spaces Count, Newlines Excluded (空格占序号 / 换行不占) / Whitespace & Newlines Count (空白与换行均占序号) |
| Frame Offset Fine-Tune (帧偏移微调) | Slider | 0 (-60 ~ 60) | Shifts the appear frames and shake trigger frames of all characters in this text object earlier or later |
| Shake Amplitude Scale (震动幅度倍率) | Slider | 100% (0 ~ 300%) | Globally scales the pixel amplitude of screen impact shakes and character trembling for this text object (set to 0 to temporarily disable all shakes) |
| Show/Hide Diagnostic Log Window (🖥 显示/隐藏 诊断日志窗) | Button | - | Toggles the visibility of the colored diagnostic log window |
| Open HTML Rehearsal Editor (🎭 打开 HTML 排练编辑器) | Button | - | Automatically locates and opens `TypeS_Rehearsal.html` in your default browser |

### 3.2 Audio Master (音频总控 (TypeS_AudioMaster)) Controls
| Control Name (Original Chinese) | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| Sound Library Folder (音效库文件夹) | Folder | Empty (Auto-search) | Manually specifies the root audio folder; changes are automatically saved to `TypeS_Studio.ini` |
| Custom WAV Export Path (自定义WAV导出路径(留空自动按工程名)) | File Path | Empty (Auto-named) | When left blank, automatically exports `<ProjectName>_voices.wav` and `<ProjectName>_voices_script.txt` in the project directory (or `未命名工程_voices.wav` if unsaved) |
| Master Volume % (总控音量(%)) | Slider | 100% (0 ~ 200%) | Controls master output gain for both real-time preview and WAV export (with hard clipping protection) |
| Auto-Popup Colored Diagnostic Log (自动弹出彩色诊断日志窗) | Checkbox | Unchecked | When checked, prepares/displays the diagnostic window automatically when script updates trigger a health check |
| Export Standalone WAV & Script Frame Table (💾 导出独立 WAV 与剧本帧表) | Button | - | Scans the entire project, runs syntax diagnostics, and exports a 16-bit stereo WAV and `_script.txt` report |
| Show/Hide Diagnostic Log Window (🖥 显示/隐藏 诊断日志窗) | Button | - | Runs an immediate full-project health check and toggles the diagnostic log window |
| Reload Sound Cache (🔄 重新加载音效缓存) | Button | - | Clears decoded PCM audio buffers, audio schedule cache, and visual timeline cache (click after replacing audio files on disk) |
| Open HTML Rehearsal Editor (🎭 打开 HTML 排练编辑器) | Button | - | Opens `TypeS_Rehearsal.html` in your browser |

### 3.3 Host Top Edit Menu
The plugin registers a **TypeS Studio (TypeS 工作台 (TypeS_Studio))** submenu under AviUtl2's Edit menu with four quick actions:
- **Show/Hide Diagnostic Log Window (🖥 显示/隐藏 诊断日志窗)**
- **Open HTML Rehearsal Editor (🎭 打开 HTML 排练编辑器)**
- **Export Current Project WAV & Frame Table (💾 导出当前工程独立 WAV 与帧表)**
- **Reload Sound Library Cache (🔄 重新加载音效库缓存)**

### 3.4 Colored Diagnostic Log Window Guide
The log window uses a dark theme with color-coded entries (Green = Success, Yellow = Health Warning, Red = Error, Light Gray = Info) and supports the following controls:
- **Drag-select or Ctrl+A, then Ctrl+C**: Copy log text;
- **Ctrl+C with no selection**, **Esc**, or clicking **[X]**: Hide the window to the background without losing log history;
- **Ctrl + Mouse Wheel**: Dynamically zoom the font size;
- **Clear Log (🧹 清空日志)** button: Clears all displayed log entries.

---

## 4. Complete TypeS Command Tag Reference

### General Syntax Rules & Guidelines
1. **AviUtl2 Wrapping Rule**: Inside AviUtl2 text objects, all `[#...]` tags **must be wrapped inside `<?` and `?>`** (e.g., `<?[#cps 18][#voice hero]?>Hello!`) so the host does not render the tag text onto the video canvas. Multiple consecutive tags can be placed inside a single `<?...?>` block.
2. **Strict Prohibitions**:
   - **Never** use Lua single-line comments (`--`) inside `<?...?>`, as this will cause AviUtl2's script parser to swallow the closing `?>`.
   - **Never** place AviUtl2 native color codes (`<#RRGGBB>` or `<#>`) inside `<?...?>`; native color codes must stay outside `?>`.
3. **Flexible Shorthand & Compatibility**:
   - Command names are **case-insensitive** (`[#CPS 20]` equals `[#cps 20]`).
   - Compact syntax without spaces is supported: `[#cps25]`, `[#pan-60]`, `[#c#e74c3c]`, and `[#cred]` are all parsed properly.
   - Compatible with Lua assignment-style unwrapping (e.g., `<?cps=16?>` unwraps to `[#cps 16]`), `mes("...")` stripping, and literal `\n` line breaks.
4. **Engine Defaults**:
   - Default Time Between Symbols (TBS): **66 ms** (~15.15 characters/sec)
   - Default Voice Volume: **80%**
   - Default Voice File: **`default`**
   - Frame Rounding: Uses **Banker's Rounding** (round half to even) to prevent cumulative A/V drift at high frame rates.

---

### 4.1 Speed & Pause Tags

| Tag | Alias | Parameter Format | Default / Description |
| :--- | :--- | :--- | :--- |
| `[#cps value]` | `[#speed value]` | Float > 0 (chars/sec) | Sets typing speed in characters per second (converted internally to `1000 / value` ms per character) |
| `[#tbs ms]` | None | Float > 0 (milliseconds) | Sets exact interval per character (Time Between Symbols); default is `66` |
| `[#p ms]` | `[#pause ms]` | Float > 0 (milliseconds) | Inserts an absolute pause of the specified milliseconds at the current position |

**Example**:
> `<?[#cps 16]?>Speaking at normal speed.<?[#p 500][#tbs 400]?>Three... Two... One!<?[#speed 30]?>Suddenly speaking super fast!`

**Built-in Smart Punctuation Pauses (automatically added on top of the current character interval)**:
- `、` : +80 ms
- `，` `,` `～` `~` : +100 ms
- `：` `:` : +120 ms
- `；` `;` : +150 ms
- `—` : +220 ms
- `。` `.` `！` `!` `？` `?` : +260 ms
- `…` : +320 ms

**Zero-Time & Silent Character Rules**:
- **Zero-time characters** (take 0 ms and make no sound): ASCII space, Tab, carriage return (`\r`), newline (`\n`).
- **Silent characters** (consume character/punctuation time as normal, but do not trigger typing voice audio): All zero-time characters plus standard CJK and ASCII punctuation (`, . ! ? ; : " ' ( ) [ ] { } - _ \` * ~ / \ < > ， 。 ！ ？ 、 ； ： “ ” ‘ ’ （ ） 【 】 《 》 … — ～ ·`).

---

### 4.2 Voice, SFX & Volume Control Tags

| Tag | Alias | Parameter Format | Function & Notes |
| :--- | :--- | :--- | :--- |
| `[#voice name]` | None | Filename (extension optional; absolute paths supported) | Switches the typing voice sound for subsequent characters (default: `default`) |
| `[#v volume]` | None | `0` ~ `100` (%) | Sets a fixed volume for subsequent typing voice sounds (default: `80`) |
| `[#sfx name]` or `[#sfx name volume]` | None | Sound name + optional volume (`0`~`100`, default `100`) | Triggers a one-shot sound effect at the current timestamp; inherits current `pan`; **completely immune to `cut-speech`** |
| `[#vf-start startVol endVol]` | None | 0 to 2 numbers (%) | Starts a linear volume fade (Volume Fade) across subsequent characters. Omitting `endVol` defaults to `10`; omitting both defaults to `80 -> 10` |
| `[#vf-end]` or `[#vf-end endVol]` | `[#vf-stop]` | Optional end volume (%) | Ends the volume fade range. Providing a number here overrides the target volume set in `vf-start` |

**Four Valid Ways to Write Volume Fade (`vf`)**:
1. Both start & end in opening tag, empty closing tag: `<?[#vf-start 100 0]?>Voice fading out...<?[#vf-end]?>`
2. Start in opening tag, end in closing tag: `<?[#vf-start 20]?>Voice growing louder!<?[#vf-end 100]?>`
3. Start & end in opening tag, no closing tag (fades until end of the text object): `<?[#vf-start 100 0]?>Fading out completely to the end...`
4. Default shorthand: `<?[#vf-start]?>Defaults to fading from 80% down to 10%<?[#vf-stop]?>`

**Note**: If a fixed volume tag `[#v ...]` is placed inside an unclosed `[#vf-start]` block, the engine will **automatically ignore that `[#v]` tag** to protect the fade curve and log a yellow warning.

---

### 4.3 Stereo Panning & Anti-Stacking Jitter Tags

| Tag | Alias | Parameter Format | Function & Description |
| :--- | :--- | :--- | :--- |
| `[#pan value]` | None | `-100` ~ `100` (empty resets to `0`) | Sets stereo panning: `-100` = hard left, `0` = center, `100` = hard right. Applies to subsequent typing voices, `sfx`, and `loop-start` |
| `[#pan-end]` | `[#pan-stop]` | None | Immediately resets panning to center (equivalent to `[#pan 0]`) |
| `[#jitter-start]` or `[#jitter-start maxMs]` | None | Optional positive number (default `6`, cap `30` ms) | Enables deterministic pseudo-random timing micro-offsets (`0 ~ maxMs`) for typing voices to prevent phase-stacking distortion ("robotic buzzing") at very high typing speeds |
| `[#jitter-end]` | `[#jitter-stop]` | None | Disables typing voice micro-jitter |

**Example**:
> `<?[#pan -60][#jitter-start 8][#cps 28]?>Character on the left talking rapidly!<?[#jitter-end][#pan-end]?>Back to center.`

---

### 4.4 Multi-Track Looping Background Audio Tags

| Tag | Alias | Parameter Format | Function & Description |
| :--- | :--- | :--- | :--- |
| `[#loop-start name]` or `[#loop-start name volume]` | None | Sound name + optional volume (`0`~`100`, default `100`) | Starts a seamless looping track (inherits current `pan`). If the same loop is already active on this track, seamlessly updates its volume and pan without resetting phase |
| `[#loop-vol name newVol]` | None | Sound name + required volume (`0`~`100`) | Smoothly ramps the volume of the specified active loop on **this track** over 50 ms |
| `[#loop-stop]` or `[#loop-stop fadeMs]` | `[#loop-end]` | Empty or fade-out time (ms) | Stops all active loops owned by the **current UI track** (with optional fade-out) |
| `[#loop-stop name]` or `[#loop-stop name fadeMs]` | `[#loop-end]` | Sound name + optional fade-out time (ms) | Stops the specified loop owned by the **current UI track** |
| `[#loop-stop all]` or `[#loop-stop all fadeMs]` | `[#loop-end all]` | Keyword `all` + optional fade-out time (ms) | **Global Stop Privilege**: Force-stops all active loops across **every track** in the project |

**Safety Mechanisms (Track Isolation & Leak Prevention)**:
- **Strict Layer Isolation**: Unless `[#loop-stop all]` is explicitly used, every loop strictly belongs to the UI track that started it. If Track B tries to use `[#loop-vol]` or `[#loop-stop name]` on a loop owned by Track A, the plugin blocks the cross-track operation and logs a warning: *Cross-track operation automatically blocked — please check if the text object was accidentally dragged onto another track* (`已自动拦截跨轨操作（请检查是否误将文本框拖到了其他轨道）`).
- **Smart Filename Normalization**: Loop matching ignores letter case and audio file extensions (`bgm_rain.wav` and `BGM_RAIN` refer to the same loop).
- **Auto-Clamping at Clip End Frame**: If a text object is trimmed shorter on the timeline so that a trailing `[#loop-vol]` or `[#loop-stop]` falls past the object's physical end frame, the engine automatically clamps and stops any loops started by that clip at its end frame (applying a 30 ms micro-fade if no fade duration was given) to prevent infinite audio leaks.

---

### 4.5 Global Cross-Track Speech Interruption Tags

| Tag | Target Scope | Behavior |
| :--- | :--- | :--- |
| `[#cut-speech]` / `[#cut-speech self]` / `[#cut-speech default]` | Current clip only | Cuts off trailing typing voice tails triggered **before** this point in the current text object (8 ms anti-pop micro-fade) |
| `[#cut-speech others]` / `[#cut-speech other]` | All other tracks | Silences all currently active text objects on other tracks: pending characters after the cut point are muted, and ongoing voice tails crossing the cut point receive an 8 ms fade-out |
| `[#cut-speech all]` | Every track | Cuts both all active clips on other tracks AND the current clip's own prior voice tails (characters at/after the cut point in the issuing clip still play normally) |
| `[#cut-speech trackNum/trackName ...]` | Specific target(s) | Supports **1-based** UI track numbers (e.g., `[#cut-speech 1 2]`) or custom AviUtl2 layer names (e.g., `[#cut-speech Hero Narrator]`), which can be mixed and space-separated (e.g., `[#cut-speech self 2 Hero]`) |

**Core Rules of `cut-speech`**:
1. **Active Clips Only**: Only affects other text objects whose physical timeline range covers the exact cut timestamp; subsequent separate text boxes appearing later are never affected.
2. **Self-Issuing First-Character Exemption**: Whether you write `self`, `all`, or your own track number, characters at and after the cut point inside the issuing text object are never muted.
3. **Automatic Dead-Clip Filtering**: If a text object was already silenced earlier by another track's `cut-speech`, any later `cut-speech` commands inside that silenced clip are automatically voided.
4. **SFX & Loop Immunity**: `cut-speech` exclusively affects typing speech voices; `[#sfx]` one-shots and `[#loop-start]` loops are never interrupted.

---

### 4.6 Screen Impact Shake & Per-Character Tremble Tags

| Tag | Alias | Parameter Format | Default & Description |
| :--- | :--- | :--- | :--- |
| `[#s]` / `[#s durMs]` / `[#s durMs ampPx]` | `[#impact]` | Duration (ms) + initial amplitude (px) | Defaults: `280 ms`, `6.0 px`. Triggers a decaying impact shake across the text object (60 Hz update rate, amplitude linearly decays to 0) |
| `[#shake-start]` / `[#shake-start ampPx]` | None | Optional amplitude (px), default `2.5` | Starts continuous per-character trembling (45 Hz update rate). You can call `[#shake-start newAmp]` mid-sentence to change the intensity for subsequent characters |
| `[#shake-end]` | `[#shake-stop]` | None | Stops trembling and freezes all currently trembling characters cleanly at the **exact frame** where this tag occurs |

**Example**:
> `<?[#s 350 10]?>BOOM!<?[#shake-start 3.5]?>That was terrifying...<?[#shake-start 1.5]?>Okay, calming down a bit...<?[#p 400][#shake-end]?>Finally stopped shaking.`

---

### 4.7 Text Coloring Tags

#### Method 1: TypeS Dual-Channel Outline-Preserving Coloring (`[#c ...]`)
| Tag | Parameter Format | Description |
| :--- | :--- | :--- |
| `[#c color]` | `#RRGGBB` / `RRGGBB` / `#RGB` / `RGB` / Preset Name | Changes the fill color of subsequent characters. The plugin reads the text object's native Text Color (`文字色`) and Shadow/Edge Color (`影・縁色`), using a dual-channel color unmixing algorithm to **recolor only the character interior while preserving the original outline and anti-aliased edges** |
| `[#c reset]` | `reset` / `default` / `normal` / `clear` / empty | Restores the text object's default text color |

**16 Built-in Named Colors**:
- `white` (`#FFFFFF`), `black` (`#000000`), `red` (`#E74C3C`), `blue` (`#3498DB`)
- `skyblue` (`#87CEEB`), `cyan` / `aqua` (`#00FFFF`), `green` (`#2ECC71`), `lime` (`#00FF00`)
- `yellow` (`#F1C40F`), `gold` (`#FFD700`), `orange` (`#F39C12`), `purple` (`#D387FF`)
- `pink` (`#FF69B4`), `gray` / `grey` (`#AAAAAA`)

#### Method 2: AviUtl2 Native Color Codes (`<#RRGGBB>` and `<#>`)
- Syntax: `<#e74c3c>Important dialogue<#>` (**must be placed outside `<?...?>`**).
- The plugin's timeline parser automatically strips native color codes so they consume zero frames, cause no unwanted pauses, and preview accurately inside the HTML rehearsal tool.

---

## 5. Rehearsal & Teleprompter Tool (`TypeS_Rehearsal.html`) Guide

`TypeS_Rehearsal.html` is an offline browser-based rehearsal studio bundled with the plugin. Double-click to open it in Chrome, Edge, or any modern browser.

### Core Features
1. **One-Click Audio Pool Import**: Click **Import Entire Sound Folder (📂 导入整个音效文件夹 (sounds))** to load your `sounds` directory. The tool automatically generates quick-insert badges for each file: **+Voice (+音色)**, **+SFX (+打击)**, and **+Loop (+循环)**.
2. **Real-Time Syntax Highlighting & Linting**:
   - Each tag category has its own distinct color, and 6-digit hex color values are rendered in their actual color in real time.
   - Automatically detects missing brackets, unknown commands, unclosed `<?`, illegal `--` comments inside `<?...?>`, and `[#v]` misused inside a `vf` block, displaying instant red/yellow alerts below the editor.
3. **Two-Way Formatting Conversion**:
   - **Unwrap `<?...?>` for Clean Editing (✨ 脱去 `<?...?>` 清爽编辑)**: Strips wrapper tags and restores line breaks when pasting scripts back from AviUtl2 for clean editing.
   - **Normalize & Copy for AviUtl2 (📋 规范化并复制进 AviUtl2)**: Merges adjacent tags into `<?...?>` blocks while ensuring `<#RRGGBB>` codes are never trapped inside script tags. Check **Keep `[#c]` Outline-Preserving Color on Copy (复制时保留 `[#c]` 保描边上色)** to keep C++ `[#c]` tags; uncheck it to automatically convert `[#c ...]` into native AviUtl2 `<#RRGGBB>` codes.

### Normal Differences Between Single-Track HTML Rehearsal & AviUtl2 Plugin
1. In the single-track HTML tool, `[#cut-speech 1 2]` and `[#cut-speech all]` only simulate cutting the current preview's trailing voice tails (8 ms fade-out) and cannot mute other tracks; `[#cut-speech others]` only displays a status bar notice.
2. Parameterless `[#loop-stop]` stops only the current track in the C++ plugin, whereas in the single-track HTML tool it stops all currently playing loops.
3. Automatic truncation of speech and looping audio when a text box reaches its physical end frame only takes effect inside AviUtl2.

---

## 6. Exported Files & Troubleshooting (FAQ)

### 6.1 Exported Files Overview
Running **Export Standalone WAV & Script Frame Table (💾 导出独立 WAV 与剧本帧表)** generates two synchronized files (with an overwrite confirmation dialog if the target file already exists):
- **Audio File** (e.g., `<ProjectName>_voices.wav`): 16-bit stereo PCM, automatically matching the project's sample rate (safely clamped to the standard 4 GB WAV limit).
- **Synchronization Check Report** (e.g., `<ProjectName>_voices_script.txt`): Lists every text clip in chronological order with its UI track number, frame range, exact per-character appear frame sequence, and `@MM:SS.mmm` timestamp. If any clip was truncated at its end frame or interrupted by another track, exact inline markers are inserted directly into the script text:
  - Interruption marker: `🔇【←此处起被 UI轨道X cut-speech 打断打字音】` *(Speech muted from here by UI Track X's cut-speech)*
  - End-frame truncation marker: `✂️【←此处起超出文本框结束帧(X)，后续已截断】` *(Exceeded text object end frame X from here; remainder truncated)*

### 6.2 Frequently Asked Questions (FAQ)

- **Q1: Tags like `[#cps 16]` are literally showing up on the video screen!**
- **Fix**: The tags are not wrapped in `<?...?>`. Click **Normalize & Copy for AviUtl2 (📋 规范化并复制进 AviUtl2)** in the HTML tool, or wrap them manually as `<?[#cps 16]?>`.

- **Q2: All text appears at once without a typewriter effect, or the entire sentence shakes as one solid block instead of per-character.**
- **Fix**: Open the **Diagnostic Log Window (诊断日志窗)** to check for health warnings. Make sure the Text object has **`文字毎に個別オブジェクト` / Individual objects (每字独立对象)** checked, native **`表示速度` / Display speed (显示速度)** set to `0`, and the **Typewriter (打字机 (TypeS_Typewriter))** filter attached and enabled.

- **Q3: No audio plays, or the log reports missing sound files / decoding failures.**
- **Fix**:
  1. Ensure an **Audio Master (音频总控 (TypeS_AudioMaster))** object is placed on the timeline and covers the current playback frame;
  2. Verify that **Sound Library Folder (音效库文件夹)** points to the directory containing your audio files;
  3. If using `.mp3`, `.ogg`, `.flac`, etc., confirm that `ffmpeg.exe` is available;
  4. After adding or replacing audio files on disk, click **Reload Sound Cache (🔄 重新加载音效缓存)**.

- **Q4: Character reveal order or coloring is misaligned, or audio and visuals are out of sync.**
- **Fix**:
  1. In the **Typewriter (打字机 (TypeS_Typewriter))** panel, **Index Alignment Mode (序号对齐模式)** defaults to **Auto Align (自动对齐 (推荐))**. If a specific font or plugin combination alters character indexing, manually try the other three alignment modes.
  2. **Ver 1.0.0 currently supports only two native AviUtl2 control codes: `<#RRGGBB>` / `<#>` and `<? ... ?>`.** Support for other native tags such as `<w0.5>` and furigana/ruby tags is planned for Ver 1.1.0—please refrain from using them until then.
  3. **Check how ellipses are written**: In Ver 1.0.0, an ellipsis written as 3 to 6 ASCII periods (`...` / `......`) is calculated as 3 to 6 individual period pauses (+260 ms each). There is currently no ideal automated workaround for this—feel free to contact the author to discuss ideas.

- **Q5: I wrote `[#loop-stop bgm]` on a track, but the looping background audio won't stop!**
- **Fix**: Looping audio strictly enforces per-track isolation by default. Check the diagnostic log for a cross-track interception warning. Place the stop command on the **same UI track** that started the loop, or use the global stop command `<?[#loop-stop all]?>`.
