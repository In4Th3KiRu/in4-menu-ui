# AGENTS_EN.md — `in4-menu-ui` (`v3.0.0`) Turnkey Agent Deployment & Dev Guide

[简体中文](./AGENTS.md) | **English**

Welcome to **`in4-menu-ui` `v3.0.0`** — a standalone **MetaHookSv + Dear ImGui (OpenGL3)** Universal Dual-Mode **`O`-key GUI menu** for **Sven Co-op 5.26**.

Whether you are a human user or an AI coding agent (Claude Code, OpenAI Codex, Antigravity, Cursor, etc.), pick the matching workflow in **Section 1** first, and strictly follow the safety and engine redlines in **Section 6**.

> **Credits & Isolation**: Visually **inspired by [ProjectSvenDivision](https://github.com/melon5595/ProjectSvenDivision)** (SHD orange hairline borders + frosted glass), while wire protocol, config, `ImGuiContext*`, and source code are completely independent and safe to run side-by-side.
> **Docs**: [README_EN.md](./README_EN.md) · [README.md](./README.md) · [HANDOFF.md](./HANDOFF.md) · [server/README.md](./server/README.md)

---

## 1. Quick Workflow Router (Pick One First)

| User Request | Workflow | Compile Needed? |
|---|---|---|
| "Install / update the O-key menu in my game client" | **Workflow A: Player Client Install** | No (use Release zip) |
| "Deploy the universal O-key menu on my Sven Co-op server" | **Workflow B: Server Owner Deploy** | No (use Release zip) |
| "I added a new plugin — link it into the O-key menu" | **Workflow C: Post-Install Plugin Linking** | No (`!umenu reload`) |
| "Modify UI / add deep panel / change protocol / build DLL" | **Workflow D: Developer Build & Extend** | Yes (MSVC x86 / CMake) |

> **Key Principle**: Since `v3.0.0`, **a single `In4Ui.dll` works on ANY Sven Co-op 5.26 server with zero recompilation**. Do **not** ask players or server owners to compile C++ unless they are building custom deep-mode panels.

---

## 2. Workflow A: Player Client One-Click Install (Zero-Compile)

**Release asset**: **`In4Ui_v3.1.0_Client.zip`** (unified download for both Universal and In4 Deep servers).

1. **Ensure the game is closed** before replacing any `.dll`.
2. **Prerequisites**: Sven Co-op 5.26 + MetaHookSv launcher (`In4Ui.dll` is Win32 x86 static CRT `/MT`; no extra VC++ redistributable needed).
3. **Copy client files**:
   - Copy `In4Ui.dll` to:
     `<Sven Co-op>/svencoop/metahook/plugins/In4Ui.dll`
   - Copy `In4Ui.dll` and all 7 side-by-side `*_v1.json` catalog files (~16 KB total, works seamlessly on both Universal and In4 Deep servers) directly into the same `plugins/` folder (`In4Ui.dll` alone also works on Universal-only servers).
   - **Never** modify, replace, or remove `SvenDivision.dll`. **Never** keep two `In4Ui*.dll` builds active at once.
4. **Update `plugins.lst` (deduplicated)**:
   - Open `<Sven Co-op>/svencoop/metahook/configs/plugins.lst`;
   - Ensure **exactly one** line reads `In4Ui.dll` (do not duplicate if already present);
   - **Never** add `*.json` files to `plugins.lst`.
5. **Verify & Hand Off**:
   - Launch via MetaHookSv, join a server, and press **`O`** to toggle (`Home` is hard-protected and never bound).
   - Click **`中文 / EN`** in the bottom-right footer (or run `in4_ui_lang en` / `zh` in console) to switch UI language; saved immediately to `in4_ui.cfg` and persisted across restarts.
   - If the menu does not open, run `in4_ui_status` in console and inspect `plugins/in4_ui_boot.log`.

---

## 3. Workflow B: Server Owner One-Click Deploy (Zero-Compile, Any Sven Co-op 5.26 Server)

**Release asset**: Download `In4Ui_v3.0.0_Server.zip` from the **[v3.0.0 Release page](https://github.com/In4Th3KiRu/in4-menu-ui/releases/tag/v3.0.0)** (`v3.1.0` updates the client package only; `v3.0.0` server package remains fully compatible, or use `server/` and `tools/` directly from this repo).

> **Privacy Redline**: When inspecting a server directory, **read-only scan** `default_plugins.txt`, `mapvote.txt`/`mapvote.cfg`, and custom `.as` scripts. **Never** read, print, upload, or edit `server.cfg`, `admins.txt`, `store/` player saves, RCON passwords, or any tokens.

1. **Copy server scripts**:
   - Copy `In4UniversalMenu.as` → `<svencoop>/scripts/plugins/In4UniversalMenu.as`
   - (Optional, for real-time var/toast push from other plugins) Copy `In4UniversalEmit.as` → `<svencoop>/scripts/plugins/In4UniversalEmit.as`
2. **Auto-generate `.cfg` from installed plugins** (pure Python 3 stdlib, UTF-8 / pure LF):
   ```bash
   python tools/gen_universal_cfg.py \
     --svencoop "<path/to/svencoop>" \
     --out "<path/to/svencoop>/scripts/plugins/cfg/in4_universal_menu.cfg" \
     --server-id "<my_server_id>" \
     --server-name "<My Server Name>"
   ```
   - `server_id` allows only `[a-zA-Z0-9_-]` (`<= 32` chars) and names the client-side cache file.
   - Pass `--dry-run` first to preview scanned plugins/commands before writing.
   - Ensure the generated `in4_universal_menu.cfg` is **UTF-8 without BOM + pure LF (`\n`)**.
3. **Register in `default_plugins.txt` (deduplicated)**:
   - If `In4UniversalMenu` is not yet listed in `<svencoop>/default_plugins.txt`, append:
     ```text
     "plugin"
     {
         "name"     "In4UniversalMenu"
         "script"   "In4UniversalMenu"
     }
     ```
4. **Verify**:
   - Restart or change map, then check the latest log under `<svencoop>/logs/Angelscript/` and confirm `In4UniversalMenu` reports **0 errors / 0 warnings**.
   - If compilation errors occur, check Section 6.4 (AngelScript 5.26 quirks) and LF encoding.
   - Inform players to install `In4Ui.dll` from `In4Ui_v3.0.0_Client.zip` and press `O`. Admin pages (`admin = 1`) are automatically sorted last on the Home screen.

---

## 4. Workflow C: Server Maintenance (Linking Newly Added Plugins)

When a server owner installs or updates plugins, integrate them across the **4 layers** below — **no DLL rebuild required**:

1. **Layer 2 — Re-scan & Merge (recommended)**:
   - Run `gen_universal_cfg.py --out in4_universal_menu.draft.cfg` and merge only the new sections into the live `in4_universal_menu.cfg` (avoid blindly overwriting hand-tuned pages).
2. **Manual Config + Inline Bilingual Labels**:
   - Add `[page:<id>]` or `[section:<page>:<sec>]` with:
     - `require_plugin = <PluginName>` (auto-hides if the plugin is removed later);
     - `admin = 1` (admin-only, physically stripped from non-admin manifests);
     - **Inline bilingual syntax `中文;;English`**: write `item = cmd|打开商店;;Open Shop|打开商店菜单;;Open shop menu|say !buy|0|orange|` so the client `中文 / EN` switcher translates custom entries cleanly.
3. **Layer 3 — Live KPI / Toggle / Toast SDK (optional)**:
   - Add `#include "In4UniversalEmit"` in your `.as` plugin and call `In4UM::SetVar`, `SetVarInt`, `SetToggle`, `Toast`, or `OpenPage` (zero packets sent to players who did not enable the UI).
4. **Layer 4 — Legacy `ShowMenu` Takeover (automatic)**:
   - Classic `1-0` text menus (`nom`, `rtv`, etc.) are automatically rendered in SHD frosted-glass style with zero server-side changes.
5. **Hot-Reload Without Restart**:
   - Run **`!umenu reload`** in chat as an admin to push the updated `.cfg` to online players. Clients automatically refresh `in4_cache/*.umenu` and dynamic glyphs.

---

## 5. Workflow D: Developer Build & Extension

### 5.1 `v3.0.0` Module Map

| Path | Responsibility |
|---|---|
| `src/imgui_scope.h` | `ImGuiContext*` RAII guard |
| `src/in4_input.h/.cpp` | `O`-key toggle, edge cursor/SDL2 relative mouse handling, `WndProc` passthrough (`Home` blocked) |
| `src/in4_config.h/.cpp` | `in4_ui.cfg` persistence (blur, alpha, hotkey, `lang=zh\|en`, `showmenu_ui`) |
| `src/in4_cmd_guard.h/.cpp` | Client-side command whitelist (blocks dangerous console commands & injection chars) |
| `src/in4_font.h/.cpp` | Runtime BMP dynamic glyph tracker (prevents missing `?` glyphs, capped at `8192`) |
| `src/in4_i18n.h/.cpp` | Universal Menu EN translator (`中文;;English` + dictionary + dynamic patterns + header cleaner) |
| `src/in4_i18n_in4.h/.cpp` | Full In4 Deep Mode EN dictionary (7 JSON catalogs + `in4_net.cpp` ACKs/toasts, 644 entries) |
| `src/in4_umenu.h/.cpp` | Universal Menu data model, FNV-1a/Base64URL, INI/TSV codec, chunking, `in4_cache/*.umenu` |
| `src/in4_showmenu.h/.cpp` | GoldSrc `ShowMenu` binary/chunk/color parser and `menuselect` encoder |
| `src/shd_blur.h/.cpp` / `shd_layout.h` / `shd_theme.h/.cpp` | Backdrop blur, `82%×80%` adaptive layout, unified header/footer, `UiTr(zh, en)` |
| `src/ui_universal.h/.cpp` / `ui_showmenu.h/.cpp` | Universal declarative renderer (admin-last, clipped tooltips) & `ShowMenu` SHD takeover panel |
| `src/in4_state.h` / `in4_net.h/.cpp` / `catalog_loader.h/.cpp` | `\x01IN4|` dual-mode protocol, snapshots, zero-dependency JSON loader |
| `src/ui_{home,buy,ult,aw,wm,xp,tools,maps,farm}.h/.cpp` | All In4 Deep Mode panels (fully bilingual ZH/EN) |
| `src/plugin_main.cpp` | MetaHookSv `IPluginsV4` entry, hooks, CJK font baking, panel routing |
| `server/In4UniversalMenu.as` / `In4UniversalEmit.as` / `in4_universal_menu.cfg` | Universal server engine, opt-in SDK, and default config template |
| `tools/gen_universal_cfg.py` | Offline scanner generating `.cfg` drafts from `default_plugins.txt` & `.as` files |
| `catalog/*.json` | 7 static In4 Deep Mode catalogs (`shop`, `ult`, `aw`, `wm`, `xp`, `maps`, `farm`) |
| `tests/test_protocol.cpp` | Pure C++17 unit tests (protocol, whitelist, glyphs, cache, ShowMenu, ZH/EN i18n) |

### 5.2 UI, Font & Localization Rules
- Reuse `shd_theme.h/.cpp`, `shd_blur.h/.cpp`, and `shd_layout.h` (`DrawShdPanelHeader(..., showBackBtn = true, ...)` and `DrawShdPanelFooter(...)`; never hand-roll floating footers).
- Wrap all visible UI strings with `UiTr(zh, en)`.
- Any new `catalog/*.json` string or `in4_net.cpp` toast must be added to `src/in4_i18n_in4.cpp` and pass `TestIn4DeepCatalogI18n()`. Any new Universal Menu template string must be added to `src/in4_i18n.cpp` and pass `TestUniversalI18n()`.
- Any new static Chinese literal or JSON field must be fed into `LoadCjkFontLocked()` in `plugin_main.cpp` (dynamic server text is baked automatically via `DynamicGlyphTracker`).
- Avoid `★` and color emojis.

### 5.3 Build, Tests & Release Packaging
- **Full Win32 x86 build + unit tests (MSVC)**:
  ```bat
  build.bat
  ```
  Runs `in4_protocol_tests.exe`, builds Release `/DNDEBUG /MT` static-CRT `dist\In4Ui.dll`, removes `.exp`/`.lib`, verifies `CreateInterface`, and copies all 7 JSON catalogs to `dist\`.
- **Unit tests only (CMake)**:
  ```bash
  cmake -S . -B build -DIN4_BUILD_TESTS=ON -DIN4_BUILD_PLUGIN=OFF
  cmake --build build
  ctest --test-dir build --output-on-failure
  ```
- **Split Release zips**:
  - `In4Ui_v3.0.0_Client.zip`: flat root with `In4Ui.dll` + 7 `*_v1.json` + player install guide
  - `In4Ui_v3.0.0_Server.zip`: `svencoop/scripts/plugins/` + `tools/gen_universal_cfg.py` + server owner guide
- **Pre-commit checks**: pure LF (except `build.bat`), zero sensitive data (IPs / SteamIDs / local paths / tokens / passwords), passing unit tests, and updated docs (`README.md`, `README_EN.md`, `HANDOFF.md`).

---

## 6. Non-Negotiable Safety & Engine Redlines

### 6.1 Isolation from `ProjectSvenDivision` & Other Mods
- **Never touch** `\x01SDIV|`, `.sdiv_hello`, `$i_sdiv_active`, or `Home` (`VK_HOME` is hard-blocked in `in4_input.cpp`).
- Always keep an isolated `ImGuiContext*` (`io.IniFilename = nullptr`, `io.LogFilename = nullptr`), wrapped in `ScopedImGuiContext`.
- **Zero overhead when closed**: when `!in4::IsPanelOpen()`, `RenderOverlayFrame()` returns immediately (no GL draws, no ImGui frames, no blur capture) and Win32 events pass straight through.

### 6.2 Authority, Whitelist & Wire Limits
- **Server is the sole authority**: client visibility (`state.IsAdmin()`) is UX-only; every privileged `act:*` / `.in4_cmd` must re-verify `AdminLevel >= ADMIN_YES` server-side.
- **Dual manifests**: non-admin players receive a manifest with all `admin = 1` pages/sections/items physically stripped.
- **Client command whitelist (`in4_cmd_guard`)**: blocks `quit`, `bind`, `exec`, `alias`, `connect`, `rcon`, `cl_*`, `in4_ui_*`, `.sdiv_*`, `.in4_hello`, and `;` / `"` / newline / control-char injection by default.
- **GoldSrc `TextMsg` limit**: single downlink payload strictly **`<= 168B`** (UTF-8 safe truncation); zero extra packets for opted-out players; never occupy HUD channels `1-4`.

### 6.3 Privacy & Local Machine Boundaries
- Never commit real IPs, SteamIDs, tokens, passwords, personal filesystem paths, `server.cfg`, `admins.txt`, or `store/`.
- **Do not** modify the user's Steam directory or running `svends.exe` unless explicitly asked.

### 6.4 Sven Co-op 5.26 AngelScript Quirks
- **No `$s_*` `CustomKeyvalues`**: use `$i_*` or `$f_*` only (writing `$s_*` has caused `svends_i686` segfaults).
- Avoid `u` unsigned integer literal suffixes.
- Avoid `&inout` on primitive types in function signatures.
- Avoid relying on `%d` / `%s` format specifiers in `g_Log.PrintF` (concatenate strings instead).

---

## 7. Agent Troubleshooting Checklist

| Symptom | Check Order |
|---|---|
| `O` key does nothing / DLL not loaded | 1) Run `in4_ui_status` (`imgui` / `conn` / `caps` / `key`); 2) Check `plugins/in4_ui_boot.log`; 3) Verify no duplicate lines in `plugins.lst` and no stray old `In4Ui*.dll` |
| Stuck on "Awaiting Handshake" | 1) Check `In4UniversalMenu` in `default_plugins.txt`; 2) Check latest `AS_server_*.log` for compile errors; 3) Run `!umenu sync` in chat |
| Edited `.cfg` did not apply | 1) Confirm UTF-8 + pure LF; 2) Run `!umenu reload` as admin; 3) Optionally run `in4_ui_umenu_clear_cache` on client |
| Button blocked / ignored | 1) Check if `in4_cmd_guard` blocked `;`, `exec`, `cl_`, etc.; 2) Verify admin auth in `admins.txt` on server |
| Some items stay Chinese in EN mode | 1) Use `中文;;English` for custom server `.cfg` entries; 2) Add In4 Deep entries to `src/in4_i18n_in4.cpp` and re-run `TestIn4DeepCatalogI18n()` |
| Missing `?` glyphs | 1) Universal dynamic text auto-bakes (cap `8192`); 2) Add static/JSON strings to `LoadCjkFontLocked()` and rebuild |
