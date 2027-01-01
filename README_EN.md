<div align="center">

# in4-menu-ui

**Standalone MetaHookSv + Dear ImGui (OpenGL3) Universal Dual-Mode O-Key GUI Menu for Sven Co-op 5.26**

[简体中文](./README.md) | **English**

[![Latest Release](https://img.shields.io/badge/release-v3.0.0-F5821F?style=flat-square)](https://github.com/In4Th3KiRu/in4-menu-ui/releases)
[![Legacy In4](https://img.shields.io/badge/In4%20legacy-v2.8.0-2ECC71?style=flat-square)](https://github.com/In4Th3KiRu/in4-menu-ui/releases/tag/v2.8.0)
[![Game](https://img.shields.io/badge/Sven%20Co--op-5.26-4BA5FF?style=flat-square)](#player-install--usage)
[![License](https://img.shields.io/badge/license-MIT-888888?style=flat-square)](./LICENSE)

[Screenshots](#screenshots) · [Player Install](#player-install--usage) · [Server 3-Step Setup](#server-owner-quick-setup-3-steps) · [Server Maintenance & Plugin Integration](#server-maintenance-linking-newly-added-plugins) · [FAQ](#faq) · [Protocol & Build](#protocol--security-overview)

</div>

---

> **Version & Compatibility Notes**
> - **`v3.0.0` (`main`, latest)**: Universal Dual-Mode release. A single **`In4Ui.dll`** brings an SHD-style frosted-glass `O`-key menu to **any Sven Co-op 5.26 server**. When joining a server running `In4Bridge.as v6.2`, it automatically unlocks the full **In4 Deep Mode** (7/7 panels).
> - **Built-in Language Switch (`中文 / EN`)**: Defaults to Chinese; players can click **`中文 / EN`** in the bottom-right footer (or set `in4_ui_lang en` / `zh` in console) at any time. Preference is saved immediately to `in4_ui.cfg` and persists across restarts.
> - **`v2.8.0` (preserved)**: Still available in [Releases](https://github.com/In4Th3KiRu/in4-menu-ui/releases/tag/v2.8.0) for players who only need the legacy In4-server build.
> - **Style & Isolation**: The UI is **visually inspired by [ProjectSvenDivision](https://github.com/melon5595/ProjectSvenDivision)** (SHD orange hairline borders + frosted glass), without forking or modifying its code. Wire prefix, handshake, config file, `ImGuiContext*`, and hotkey (`O`, with `Home` strictly reserved) are **completely isolated** — pairing it with ProjectSvenDivision is strongly recommended!

---

## Screenshots

### Universal Mode (Any Sven Co-op 5.26 Server)

> <!-- TODO: Drag & drop screenshots directly into the table cells below on GitHub -->

<table>
  <tr>
    <td align="center" width="50%">
      <!-- TODO: Screenshot 1 [Universal Home Directory] -->
      <br /><strong>[Screenshot Slot 1] Universal Home Directory</strong><br /><sub>Suggested: Quick Actions / Vote / Utilities / Map Pool / Admin (auto-sorted last)</sub><br /><br />
    </td>
    <td align="center" width="50%">
      <!-- TODO: Screenshot 2 [RockTheVote Sub-Page] -->
      <br /><strong>[Screenshot Slot 2] RockTheVote Sub-Page</strong><br /><sub>Suggested: Action buttons + input fields + hover tooltip</sub><br /><br />
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <!-- TODO: Screenshot 3 [Admin Console & Entity Manager] -->
      <br /><strong>[Screenshot Slot 3] Admin Console & Entity Manager</strong><br /><sub>Suggested: 2x2 Player Management inputs / quick & parameterized entity tools</sub><br /><br />
    </td>
    <td align="center" width="50%">
      <!-- TODO: Screenshot 4 [Layer 4 ShowMenu SHD Takeover] -->
      <br /><strong>[Screenshot Slot 4] Legacy ShowMenu Takeover</strong><br /><sub>Suggested: nom / rtv 1-0 menus rendered in SHD glass style</sub><br /><br />
    </td>
  </tr>
</table>

### In4 Deep Mode (`In4Bridge.as v6.2` Servers)

<table>
  <tr>
    <td><img width="100%" alt="Home Directory" src="https://github.com/user-attachments/assets/47789ecc-79bb-40a2-a7df-ffc3a0eaae55" /></td>
    <td><img width="100%" alt="Black Mesa Armory" src="https://github.com/user-attachments/assets/139c637a-a067-46ba-bee2-8ebf8ee9dce5" /></td>
  </tr>
  <tr>
    <td><img width="100%" alt="Ultimate Loadout" src="https://github.com/user-attachments/assets/f06498f4-c767-4904-b0d1-eeb070898ae2" /></td>
    <td><img width="100%" alt="Awakening Terminal" src="https://github.com/user-attachments/assets/ec3300b1-ebd8-4876-86cd-7e6525d4e9cf" /></td>
  </tr>
  <tr>
    <td><img width="100%" alt="Weapon Mastery" src="https://github.com/user-attachments/assets/8b473c73-6331-46cd-9d91-13cd31c0b4fd" /></td>
    <td><img width="100%" alt="Prestige & Skills" src="https://github.com/user-attachments/assets/390c66d7-3ead-4e5f-9df3-95bd5d1fb828" /></td>
  </tr>
  <tr>
    <td><img width="100%" alt="Utility & Maps" src="https://github.com/user-attachments/assets/dc6a4515-fc09-48f6-9bdf-f01e60c262be" /></td>
    <td><img width="100%" alt="Admin Console" src="https://github.com/user-attachments/assets/75b55041-b597-4f29-852a-4e8dd934ddee" /></td>
  </tr>
</table>

---

## Player Install & Usage

### 0. Prerequisites
- **Sven Co-op 5.26** with **[MetaHookSv](https://github.com/MetaHookSv/MetaHookSv)** (32-bit x86 static CRT build — no extra VC++ redistributable needed).
- Download **`In4Ui_v3.0.0_Client.zip`** from **[Releases](https://github.com/In4Th3KiRu/in4-menu-ui/releases)**.

### 1. Copy Client Files
Open your Sven Co-op plugins folder:
```text
<Sven Co-op Directory>\svencoop\metahook\plugins\
```

- **Option A — Universal Mode (works on any Sven Co-op 5.26 server, recommended)**:
  - Copy only **`In4Ui.dll`** from the root of **`In4Ui_v3.0.0_Client.zip`** into `plugins\`.
  - If the server runs `In4UniversalMenu.as`, pressing **`O`** automatically syncs its menu and caches it under `in4_cache\*.umenu`. Otherwise, the built-in quick menu is available immediately.
- **Option B — In4 Deep Mode (only for `In4Bridge.as v6.2` servers)**:
  - Copy **`In4Ui.dll`** AND all 7 JSON files from `in4_deep_catalogs\` (`shop_v1.json`, `ult_v1.json`, `aw_v1.json`, `wm_v1.json`, `xp_v1.json`, `maps_v1.json`, `farm_v1.json`) into `plugins\`.

### 2. Enable in `plugins.lst`
Open:
```text
<Sven Co-op Directory>\svencoop\metahook\configs\plugins.lst
```
Add a single line at the bottom:
```text
In4Ui.dll
```

> **Important Tips**
> - **Never** add `.json` files to `plugins.lst`.
> - **Never** enable two different `In4Ui*.dll` builds simultaneously. Always close the game before replacing `In4Ui.dll`.
> - Fully isolated from `ProjectSvenDivision` (`SvenDivision.dll`) — both can be enabled together safely.

<!-- TODO: Screenshot [Player install: plugins folder & plugins.lst] -->
> _[Screenshot Slot: Player `plugins\` directory & `plugins.lst` example]_

### 3. Hotkeys, Language Switch & Commands
Launch via MetaHookSv, join any server, and press **`O`** (chat/console typing will never trigger it).

| Key / Command | Action |
|---|---|
| `O` / `Esc` | Open menu / close current panel (`Home` is strictly reserved) |
| **`中文 / EN`** button (bottom-right) | Switch UI language between Chinese (default) and English; saved immediately to `in4_ui.cfg` |
| Blur / Alpha controls (bottom-right) | Toggle frosted glass blur and adjust opacity (persisted in `in4_ui.cfg`) |
| `!menu` / `/menu` | Open server-pushed Universal Menu |
| `!umenu on / off / sync` | Enable, disable, or resync Universal Menu (`reload` is admin-only) |
| `!buy` / `!ult` / `!aw` / `!wm` / `!fx` / `!record` / `!xp` | Jump straight to the matching In4 Deep Mode panel |
| `!xxx fallback` / `!in4 off` | Temporarily or persistently switch back to classic text menus |
| `in4_ui_lang <zh\|en>` | Console cvar to switch & persist UI language (default `zh`) |
| `in4_ui_key <KEY>` | Rebind hotkey (e.g. `in4_ui_key F7`; `HOME` is forbidden) |
| `in4_ui_showmenu <0\|1>` | Toggle SHD visual takeover for legacy `1-0` ShowMenu popups (default `1`) |
| `in4_ui_umenu_clear_cache` | Clear cached `in4_cache\*.umenu` files |
| `in4_ui_status` | Print mode, language, cache status, dynamic glyph count, ShowMenu, and whitelist block counter |

---

## Server Owner Quick Setup (3 Steps)

Download **`In4Ui_v3.0.0_Server.zip`** from **[Releases](https://github.com/In4Th3KiRu/in4-menu-ui/releases)**. You do **not** need to rewrite existing plugins or distribute a custom DLL to players.

1. **Extract `svencoop/` directly into your server's `svencoop/` directory**:
   - `svencoop/scripts/plugins/In4UniversalMenu.as` (core menu engine)
   - `svencoop/scripts/plugins/In4UniversalEmit.as` (optional stateless SDK)
   - `svencoop/scripts/plugins/cfg/in4_universal_menu.cfg` (config template)
2. **(Recommended) Auto-generate your server's `.cfg` with the offline scanner**:
   ```bash
   python tools/gen_universal_cfg.py \
     --svencoop "/path/to/svencoop" \
     --out "/path/to/svencoop/scripts/plugins/cfg/in4_universal_menu.cfg" \
     --server-id my_server \
     --server-name "My Sven Co-op Server"
   ```
   > `server_id` must match `[a-zA-Z0-9_-]` (≤ 32 chars) and is used as the client cache filename.
3. **Register in `svencoop/default_plugins.txt`** (**do NOT load alongside `In4Bridge.as`**):
   ```text
   "plugin"
   {
       "name"     "In4UniversalMenu"
       "script"   "In4UniversalMenu"
   }
   ```
   Restart or change map. Verify you see:
   ```text
   [In4UM] Ready v1 srv=my_server plugins=11 pub=7349B/70C hash=... adm=11439B/109C hash=...
   ```

---

## Server Maintenance: Linking Newly Added Plugins

Whenever you **install, update, or remove** a plugin on your server, pick one of the 4 methods below (**no restart or player kick required**):

### Method A — Zero-Config Auto-Discovery (`auto_presets = 1`)
`In4UniversalMenu.as` calls `g_PluginManager.GetPluginList()` on load/reload and auto-generates presets for popular plugins (`RockTheVote`, `EntityManager`, `PlayerManagement`, `Teleport`, `Vox`, `AntiRush`, `MapLightNightvision`, `SpeedoMeter`, `PlayerModelList`, `KickIdlePlayers2`, `Goto`, `SaveLoad`, `RollTheDice`, `PersonalNightVision`, `KillSoundFX`, `BuyMenu`, `PlayerModels`, `AfkDetector`):
- Feature-rich plugins are automatically **promoted to dedicated Home cards**;
- Admin-only pages/sections/items are **automatically sorted last**;
- Already-configured `require_plugin` entries in your `.cfg` are **deduplicated automatically**.
- After enabling a supported plugin, just change map or run **`!umenu reload`**.

### Method B — Re-run the Offline Scanner (Recommended for New 3rd-Party Plugins)
Run `tools/gen_universal_cfg.py` against your `svencoop/` folder:
```bash
python tools/gen_universal_cfg.py \
  --svencoop "/path/to/svencoop" \
  --out "/path/to/new_universal_menu.cfg" \
  --server-id my_server \
  --server-name "My Sven Co-op Server"
```
- Uses **curated templates** for popular plugins (proper `input` boxes for parameterized commands, `close` flag for menu-opening commands, admin commands routed to Admin Console);
- Uses **smart heuristics** for unknown plugins:
  - Names containing `admin` or starting with `force`/`kick`/`ban`/`slay`/`slap`/`set_` → routed to **Admin Console**;
  - Likely parameterized commands (`set*`/`give*`/`spawn*`/`poll`/`map`/`vox`) → generated as **`input`** cards instead of broken zero-arg buttons;
  - Menu-opening commands (`menu`/`vote`/`rtv`/`nom`/`shop`/`buy`/`models`) → automatically add **`close`** flag;
  - Plugins with `>= 4` commands → promoted to dedicated `[page:plg_<id>]` Home pages.
- Merge the new `[page:...]` / `[section:...]` blocks into your live `.cfg`, then run **`!umenu reload`** in-game.

### Method C — Hand-Edit `in4_universal_menu.cfg`
Save as **UTF-8 (no BOM) + pure LF**:

```ini
[page:my_fx]
kicker = CUSTOM FX
title = Personal FX
desc = Trails, sounds & titles (searchable)
cmd_hint = !fx / !trail
accent = cyan                   # orange / amber / green / red / cyan / muted
admin = 0                       # 1 = admin-only (physically stripped for normal players & sorted last)
require_plugin = MyFxPlugin     # auto-hidden if plugin is not loaded
searchable = 1
cols = 3                        # 1..6 equal-height row-aligned columns
layout = grid                   # grid / list / maps

[section:my_fx:main]
title = EFFECT SETTINGS
cols = 2
# item = kind|label|subtitle|command|flags|accent|extra
item = cmd|Open FX Menu|Open original menu|say !fx|close|cyan|
item = toggle|Toggle Trail|Personal trail switch|say !trail|0|green|trail_on
item = input|Custom Title|Set your chat title|say !title {input}|0|amber|Enter title...
item = confirm|Reset Data|Clear FX settings (5s confirm)|say !fxreset|0|red|
```

| Item Kind | Purpose | `extra` (7th field) |
|---|---|---|
| `cmd` | Run command immediately | Empty |
| `confirm` | Dangerous action (5s double-click confirm) | Empty |
| `toggle` | State toggle pill (`ON`/`OFF`) | Bound live var name |
| `input` | Input box (`{input}` placeholder) | Hint text |
| `nav` | Navigate to another page | Target page `id` |
| `kpi` | Live variable display card | Text / `{var}` |
| `text` | Static info card | Empty |
| `map` | Map browser entry | Category tag |

- **Flags (5th field, comma-separated)**: `0`, `close`, `admin`, `act`.
- **Built-in vars**: `{map}`, `{players}`, `{server}`, `{plugins}`, `{input}`.
- **Inline bilingual text (optional)**: Any label, subtitle, description, or placeholder supports `中文;;English` (e.g. `item = cmd|商店;;Open Shop|打开商店;;Browse weapons|say !buy|close|green|`). Built-in templates and scanner-generated menus already ship with full English translations client-side.

### Method D — Deep AngelScript SDK (`In4UniversalEmit.as`)
Include `In4UniversalEmit.as` in your plugin to push live `{var}` KPIs, update `toggle` pills, pop bottom toasts, or open specific pages (zero hooks, zero `$s_*`, zero HUD channels 1–4, zero traffic for inactive players):

```angelscript
#include "In4UniversalEmit"

void OnBuySuccess(CBasePlayer@ p, int money)
{
    In4UM::SetVarInt(p, "gold", money);
    In4UM::SetToggle(p, "nv_on", true);
    In4UM::Toast(p, 0, "Purchase complete!"); // 0=green, 1=amber, 2=red
}
```

For server-side button callbacks (`act:<id>`), add branches in `HandleCustomAction()` inside `In4UniversalMenu.as` (always verify `IsAdmin(p)` for privileged actions).

### Routine Maintenance Quick Reference
| Scenario | Action | Restart Required? |
|---|---|---|
| Edit labels / add or remove buttons | Update `in4_universal_menu.cfg` → **`!umenu reload`** | **No** |
| Added a popular supported plugin | Change map or **`!umenu reload`** | **No** |
| Added an unknown 3rd-party plugin | Run `gen_universal_cfg.py` → merge `.cfg` → **`!umenu reload`** | **No** |
| Removed a plugin | `require_plugin` automatically hides its page/section | **No** |
| Added/removed maps | Update `mapvote.txt` / `mapvote.cfg` → **`!umenu reload`** | **No** |
| Player sees stale menu | Click **Refresh** on Home or run `in4_ui_umenu_clear_cache` | — |

See [server/README.md](./server/README.md) for more details.

---

## 4-Layer Universal Architecture & Security

| Layer | Name | Capabilities |
|---|---|---|
| **Layer 1** | **Declarative Config & Chunk Cache** | `grid` / `list` / `maps` layouts, 8 item kinds; separate Public/Admin compiled manifests; Canonical TSV + Base64URL chunks (`<= 168B`) + FNV-1a verification; cached in `in4_cache/*.umenu` |
| **Layer 2** | **Auto-Discovery & Offline Scanner** | Runtime `g_PluginManager.GetPluginList()` presets, large-plugin promotion, admin-last sorting, `require_plugin` dedup, plus `tools/gen_universal_cfg.py` |
| **Layer 3** | **Stateless Integration SDK** | `In4UniversalEmit.as` (`#include`) for live vars, toggles, toasts, and page jumps |
| **Layer 4** | **Optional `ShowMenu` Takeover** | Converts legacy GoldSrc `1-0` menus into SHD glass panels (`in4_ui_showmenu 0` to disable); zero mouse-stealing in combat, `ESC`/`O` cleanly cancels |

- **Default-deny client command whitelist**: Blocks `quit`, `exit`, `bind`, `unbind`, `exec`, `alias`, `connect`, `rcon`, `cl_*`, `gl_*`, `in4_ui_*`, `.sdiv_*`, `.in4_hello`, `;`, `"`, `|`, and control characters. Blocked static items are disabled and labeled **`[Blocked]`**.
- **Dynamic BMP glyph tracker**: Tracks CJK/Japanese/Cyrillic/etc. glyphs from server menus, vars, toasts, and ShowMenu text and rebuilds the atlas throttled (cap `8192`).

---

## FAQ

- **Q: Pressing `O` shows `Standalone` / `Awaiting Handshake`.**
  - Normal on servers without `In4UniversalMenu.as` or `In4Bridge.as`. If you own the server, check `default_plugins.txt` and look for `[In4UM] Ready ...` in `svencoop/logs/Angelscript/`.
- **Q: Clicking a button prints `Usage: ...` in chat.**
  - That command expects arguments. Change the item kind in `.cfg` from `cmd` to `input` with `{input}` (e.g. `say !sethealth {input}`), then run `!umenu reload`.
- **Q: Clicking `rtv` / `nom` leaves the menu covering the vote popup.**
  - Add `close` to the item's `flags` (5th column).
- **Q: Can regular players see admin buttons?**
  - No. `admin = 1` pages/sections and `admin`-flagged items are physically stripped from the Public manifest, and server actions re-verify `IsAdmin(p)`.
- **Q: Where are diagnostic logs?**
  - `svencoop/metahook/plugins/in4_ui_boot.log` + console command `in4_ui_status`.

---

## In4 Deep Mode (`In4Bridge.as v6.2`)

Full 7/7 deep panels remain compatible with `v2.8.0`:
- **Black Mesa Armory (`!buy`)** · **Ultimate Loadout (`!ult`)** · **Awakening Terminal (`!aw`)** · **Weapon Mastery (`!wm` / `!fx` / `!record`)** · **Prestige & Skills (`!xp`)** · **Utility & 506-Map Browser (`nom` / `!rtd`)** · **Admin Console (`!farm` / `!event` / `!cd`)**.

---

## Build from Source (Windows x86)

- **Dependencies**: [Dear ImGui](https://github.com/ocornut/imgui) `v1.91.9b` → `third_party/imgui/`; [MetaHookSv](https://github.com/MetaHookSv/MetaHookSv) `04029aa` → `third_party/metahooksv/`; VS Build Tools (MSVC x86).
- **Build & test**: Run **`build.bat`** (runs `in4_protocol_tests.exe`, builds Release `/DNDEBUG` static-CRT `/MT` `dist/In4Ui.dll`, verifies `CreateInterface` export, copies JSON catalogs to `dist/`).
- **Tests only (CMake)**:
  ```bash
  cmake -S . -B build -DIN4_BUILD_TESTS=ON -DIN4_BUILD_PLUGIN=OFF
  cmake --build build
  ctest --test-dir build --output-on-failure
  ```

---

## Credits & License

- **[ProjectSvenDivision](https://github.com/melon5595/ProjectSvenDivision)** — SHD tactical UI style inspiration (strictly isolated, strongly recommended together)
- **[MetaHookSv](https://github.com/MetaHookSv/MetaHookSv)** — Sven Co-op / SvEngine client plugin framework
- **[Dear ImGui](https://github.com/ocornut/imgui)** — Immediate-mode GUI library
- Licensed under the [MIT License](./LICENSE).
