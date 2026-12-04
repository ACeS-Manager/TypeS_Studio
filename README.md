# TypeS_Studio

**AviUtl ExEdit2 (V2.1.17+) 文字对话打字机与音画同步引擎**  
*A Dialogue Typewriter & Audiovisual Sync Engine for AviUtl ExEdit2 (V2.1.17+)*  
*AviUtl ExEdit2（V2.1.17+）向け テキスト会話タイプライター＆音画同期エンジン*

[简体中文](#简体中文) | [English](#english) | [日本語](#日本語)

---

## 简体中文

**TypeS_Studio (Ver 1.0.0)** 是一款专为 **AviUtl ExEdit2 (V2.1.17+)** 设计的音画同步对话引擎（不适配 AviUtl 1 无印）。只需在原生文本对象中写入轻量化提示符，即可实现逐字显隐、双通道保描边上色、画面震动、文字颤抖、多轨实时混音、跨轨打断以及独立 WAV / 帧表导出。随附零依赖离线网页排练工具 `TypeS_Rehearsal.html`。

### 快速配置
1. 将 `TypeS_Studio.aux2` 放入 AviUtl ExEdit2 的插件目录。
2. 准备音效文件夹 `sounds`（放在工程目录、插件目录，或在面板中手动指定）。`.wav` 原生直解，`.mp3`/`.ogg`/`.flac` 等格式需配置 `ffmpeg.exe`。默认打字音文件名为 `default`（如 `default.wav`）。
3. 推荐将 `TypeS_Rehearsal.html` 放在插件同目录，方便从软件内一键启动排练。

### 基本用法
1. **编写剧本**：在 `TypeS_Rehearsal.html` 中试听编辑，点击「规范化并复制进 AviUtl2」（所有提示符在 AviUtl2 中必须包裹在 `<?...?>` 内）。
2. **设置文本对象**：粘贴到 AviUtl2 文本对象中，务必**勾选「每字独立对象 (`文字毎に個別オブジェクト`)」**，并将原生**「显示速度 (`表示速度`)」设为 `0`**。
3. **挂载滤镜**：为文本对象添加视频滤镜 `TypeS` → **打字机 (TypeS_Typewriter)**。
4. **添加音频总控**：在任意空闲轨道添加一个 `TypeS` → **音频总控 (TypeS_AudioMaster)** 并拉长覆盖整个需要发声的时间轴（全工程只需放一个）。

### 常用基本提示符速览
> 在 AviUtl2 中书写示例：`<?[#cps 18][#voice hero]?>你好！<?[#p 400][#sfx hit 100][#s 280 8]?>看招！`

- **语速与停顿**：`[#cps 18]`（每秒字数）、`[#tbs 66]`（每字毫秒，默认 66）、`[#p 500]`（停顿毫秒）
- **语音与音效**：`[#voice hero]`（切换打字音色）、`[#v 80]`（音量百分比）、`[#sfx hit 100]`（单发音效）
- **循环与打断**：`[#loop-start rain 50]` / `[#loop-stop]`（本轨循环背景音）、`[#cut-speech others]`（打断其他轨语音）
- **视觉与上色**：`[#s 280 6]`（冲击震屏）、`[#shake-start 2.5]` / `[#shake-end]`（文字颤抖）、`[#c skyblue]` / `[#c reset]`（保描边上色）

### 完整文档
更多高级指令（音量渐变、声道定位、防叠音微抖动、导出核对表及故障排查等），请查阅完整说明书：
- [📖 完整中文使用说明书 (README_zh.md)](./README_zh.md)

---

## English

**TypeS_Studio (Ver 1.0.0)** is an audiovisual dialogue typewriter engine built for **AviUtl ExEdit2 (V2.1.17+)** *(not compatible with classic AviUtl 1)*. Embed lightweight command tags into native text objects to drive character-by-character reveals, outline-preserving recoloring, screen shake, character trembling, real-time multi-track audio mixing, cross-track speech interruption, and standalone WAV/script export. Includes `TypeS_Rehearsal.html` for zero-dependency browser previewing.

*(Note: Plugin UI labels and diagnostic logs are currently in Simplified Chinese; original Chinese labels are shown in parentheses below.)*

### Quick Setup
1. Place `TypeS_Studio.aux2` into your AviUtl ExEdit2 `plugin` folder.
2. Prepare a `sounds` folder (inside your project folder, plugin folder, or set manually in the panel). `.wav` is decoded natively; `.mp3`/`.ogg`/`.flac` require `ffmpeg.exe`. The default typing voice file is `default` (e.g., `default.wav`).
3. Keep `TypeS_Rehearsal.html` next to the plugin to launch it directly from AviUtl2.

### Quick Usage
1. **Draft & Copy**: Preview your dialogue in `TypeS_Rehearsal.html` and click **Normalize & Copy for AviUtl2 (📋 规范化并复制进 AviUtl2)** (all tags inside AviUtl2 must be wrapped in `<?...?>`).
2. **Configure Text Object**: Paste into a native Text object, check **Individual objects (`文字毎に個別オブジェクト`)**, and set **Display speed (`表示速度`)** to `0`.
3. **Attach Video Filter**: Add `TypeS` → **Typewriter (打字机 (TypeS_Typewriter))** to the text object.
4. **Add Audio Master**: Place **one** `TypeS` → **Audio Master (音频总控 (TypeS_AudioMaster))** media object on any free track and stretch it across the entire timeline range that needs audio.

### Basic Command Tags
> Example in AviUtl2: `<?[#cps 18][#voice hero]?>Hello!<?[#p 400][#sfx hit 100][#s 280 8]?>Watch out!`

- **Speed & Pause**: `[#cps 18]` (chars/sec), `[#tbs 66]` (ms/char, default 66), `[#p 500]` (pause in ms)
- **Voice & SFX**: `[#voice hero]` (switch typing voice), `[#v 80]` (volume %), `[#sfx hit 100]` (one-shot SFX)
- **Loop & Interrupt**: `[#loop-start rain 50]` / `[#loop-stop]` (track-isolated looping audio), `[#cut-speech others]` (interrupt other tracks' speech)
- **Visuals & Color**: `[#s 280 6]` (impact screen shake), `[#shake-start 2.5]` / `[#shake-end]` (character tremble), `[#c skyblue]` / `[#c reset]` (outline-preserving color)

### Full Documentation
For the complete tag reference (volume fades, stereo panning, anti-stacking jitter, WAV/frame table export, and FAQ), please read the full manual:
- [📖 Full English User Manual (README_en.md)](./README_en.md)

---

## 日本語

**TypeS_Studio（Ver 1.0.0）** は、**AviUtl ExEdit2（V2.1.17 以降）** 専用の会話タイプライター＆音画同期エンジンです（AviUtl1 無印には非対応）。標準テキストオブジェクト内に軽量なコマンドタグを記述するだけで、1文字ずつの表示、縁取り維持着色、画面シェイク、文字の震え、マルチトラックリアルタイム音声合成、他レイヤーのボイス割り込み停止、独立 WAV・フレーム表書き出しを行えます。ブラウザ上で試聴・編集できる `TypeS_Rehearsal.html` を同梱しています。

（※現在、プラグインの UI 表記およびログは簡体字中国語となっています。以下では元の中国語表記を括弧内に併記しています。）

### クイック設定
1. `TypeS_Studio.aux2` を AviUtl ExEdit2 のプラグインフォルダに配置します。
2. 効果音フォルダ `sounds` を用意します（プロジェクトと同階層、プラグインと同階層、またはパネルから手動指定）。`.wav` はネイティブ対応、`.mp3`/`.ogg`/`.flac` 等は `ffmpeg.exe` が必要です。初期タイプ音ファイル名は `default`（例：`default.wav`）です。
3. `TypeS_Rehearsal.html` をプラグインと同じフォルダに置くと、AviUtl2 内からワンクリックで起動できます。

### 基本的な使い方
1. **台本作成**：`TypeS_Rehearsal.html` で試聴・調整し、**AviUtl2用に整形してコピー（📋 规范化并复制进 AviUtl2）** をクリックします（AviUtl2 内ではすべてのタグを `<?...?>` で囲む必要があります）。
2. **テキスト設定**：AviUtl2 のテキストオブジェクトに貼り付け、**「文字毎に個別オブジェクト」にチェック**を入れ、**「表示速度」を `0`** にします。
3. **映像フィルタ追加**：テキストオブジェクトに `TypeS` → **タイプライター（打字机 (TypeS_Typewriter)）** を追加します。
4. **オーディオマスター配置**：空いているレイヤーに `TypeS` → **オーディオマスター（音频总控 (TypeS_AudioMaster)）** を**プロジェクト内に1つだけ**配置し、音声を鳴らす区間全体をカバーするよう長さを伸ばします。

### 基本コマンドタグ一覧
> AviUtl2 での記述例：`<?[#cps 18][#voice hero]?>こんにちは！<?[#p 400][#sfx hit 100][#s 280 8]?>くらえ！`

- **話速・ウェイト**：`[#cps 18]`（文字/秒）、`[#tbs 66]`（1文字あたりms、初期値66）、`[#p 500]`（一時停止ms）
- **ボイス・SE**：`[#voice hero]`（タイプ音切替）、`[#v 80]`（音量%）、`[#sfx hit 100]`（単発効果音）
- **ループ・割り込み**：`[#loop-start rain 50]` / `[#loop-stop]`（レイヤー隔離ループ音）、`[#cut-speech others]`（他レイヤーのボイス中断）
- **演出・文字色**：`[#s 280 6]`（画面シェイク）、`[#shake-start 2.5]` / `[#shake-end]`（文字の震え）、`[#c skyblue]` / `[#c reset]`（縁取り維持着色）

### 詳細マニュアル
ボリュームフェード、パンニング、ジッター、独立 WAV／台本フレーム表の書き出し、トラブルシューティングなどの詳細は完全版マニュアルをご参照ください。
- [📖 日本語完全取扱説明書 (README_jp.md)](./README_jp.md)
