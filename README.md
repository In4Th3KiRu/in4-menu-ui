<div align="center">

# in4-menu-ui

**面向 Sven Co-op 5.26 的独立 MetaHookSv + Dear ImGui（OpenGL3）全服通用双模式 O 键图形菜单**

**简体中文** | [English](./README_EN.md)

[![Latest Release](https://img.shields.io/badge/release-v3.0.0-F5821F?style=flat-square)](https://github.com/In4Th3KiRu/in4-menu-ui/releases)
[![Legacy In4](https://img.shields.io/badge/In4%20legacy-v2.8.0-2ECC71?style=flat-square)](https://github.com/In4Th3KiRu/in4-menu-ui/releases/tag/v2.8.0)
[![Game](https://img.shields.io/badge/Sven%20Co--op-5.26-4BA5FF?style=flat-square)](#玩家安装与使用指南)
[![License](https://img.shields.io/badge/license-MIT-888888?style=flat-square)](./LICENSE)

[界面预览](#界面预览) · [玩家安装与使用](#玩家安装与使用指南) · [服主 3 步部署](#服主快速部署3-步接入) · [服主后期维护与插件联动](#服主后期维护新装插件如何与-in4menu-联动) · [常见问题](#常见问题排查faq) · [协议与构建](#协议与安全简述)

</div>

---

> **版本与兼容性说明**
> - **`v3.0.0`（`main` 最新版）**：全服通用双模式正式版。单份 **`In4Ui.dll`** 即可在 **任意 Sven Co-op 5.26 服务器** 上提供 SHD 毛玻璃风格 `O` 键可视化菜单；连接部署了 `In4Bridge.as v6.2` 的服务器时自动切换为完整 **In4 深度面板**。
> - **`v2.8.0`**：保留在 [Releases](https://github.com/In4Th3KiRu/in4-menu-ui/releases/tag/v2.8.0)，供仅需 In4 服务器专属版的玩家随时下载。
> - **风格与隔离说明**：界面**仿照 [ProjectSvenDivision](https://github.com/melon5595/ProjectSvenDivision) 的 SHD 战术 HUD 美术风格设计**（SHD 橙细框 + 半透明毛玻璃），但未 fork 或修改其源码；网络协议、握手命令、配置文件、`ImGuiContext*` 与快捷键（默认 `O` 键，硬保护禁占 `Home`）**完全独立隔离**，强烈推荐与 **[ProjectSvenDivision](https://github.com/melon5595/ProjectSvenDivision)** 搭配使用！

---

## 界面预览

### 通用模式预览（任意 Sven Co-op 5.26 服务器）

> <!-- TODO: 在 GitHub 编辑 README 时，把截图直接拖进下方对应的单元格替换占位文字即可 -->

<table>
  <tr>
    <td align="center" width="50%">
      <!-- TODO: 贴图【通用模式主目录（大插件独立成页 + 管理员内容自动排在最后）】 -->
      <br /><strong>【贴图位置 1】通用模式主目录</strong><br /><sub>建议展示：常用功能 / 换图与投票 / 实用插件 / 地图池 / 管理员控制（自动置底）</sub><br /><br />
    </td>
    <td align="center" width="50%">
      <!-- TODO: 贴图【换图与投票子页（带输入框与悬停提示气泡）】 -->
      <br /><strong>【贴图位置 2】换图与投票子页</strong><br /><sub>建议展示：按钮分组 + 输入框（搜索提名 / 地图统计 / 自定义投票）</sub><br /><br />
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <!-- TODO: 贴图【管理员控制 & 实体调试管理页面】 -->
      <br /><strong>【贴图位置 3】管理员控制与实体调试</strong><br /><sub>建议展示：2×2 玩家管理输入框 / 一键与带参调试分组</sub><br /><br />
    </td>
    <td align="center" width="50%">
      <!-- TODO: 贴图【第 4 层：原版 ShowMenu 文字菜单 SHD 视觉接管】 -->
      <br /><strong>【贴图位置 4】原版 ShowMenu 视觉接管</strong><br /><sub>建议展示：nom / rtv 等原版 1~0 菜单接管效果</sub><br /><br />
    </td>
  </tr>
</table>

### In4 深度模式预览（连接 `In4Bridge.as v6.2` 服务器）

<table>
  <tr>
    <td><img width="100%" alt="主目录预览" src="https://github.com/user-attachments/assets/47789ecc-79bb-40a2-a7df-ffc3a0eaae55" /></td>
    <td><img width="100%" alt="黑山商店预览" src="https://github.com/user-attachments/assets/139c637a-a067-46ba-bee2-8ebf8ee9dce5" /></td>
  </tr>
  <tr>
    <td><img width="100%" alt="大招终端预览" src="https://github.com/user-attachments/assets/f06498f4-c767-4904-b0d1-eeb070898ae2" /></td>
    <td><img width="100%" alt="觉醒设置预览" src="https://github.com/user-attachments/assets/ec3300b1-ebd8-4876-86cd-7e6525d4e9cf" /></td>
  </tr>
  <tr>
    <td><img width="100%" alt="武器专精预览" src="https://github.com/user-attachments/assets/8b473c73-6331-46cd-9d91-13cd31c0b4fd" /></td>
    <td><img width="100%" alt="经验转生预览" src="https://github.com/user-attachments/assets/390c66d7-3ead-4e5f-9df3-95bd5d1fb828" /></td>
  </tr>
  <tr>
    <td><img width="100%" alt="常用工具与地图预览" src="https://github.com/user-attachments/assets/dc6a4515-fc09-48f6-9bdf-f01e60c262be" /></td>
    <td><img width="100%" alt="管理员控制台预览" src="https://github.com/user-attachments/assets/75b55041-b597-4f29-852a-4e8dd934ddee" /></td>
  </tr>
</table>

---

## 玩家安装与使用指南

### 0. 前置条件
- 已安装 **Sven Co-op 5.26** 与 **[MetaHookSv](https://github.com/MetaHookSv/MetaHookSv)** 启动器（本插件为 32 位 x86 静态 CRT 编译，无需额外安装 VC++ 运行库）。
- 前往 **[Releases](https://github.com/In4Th3KiRu/in4-menu-ui/releases)** 下载玩家端压缩包：**`In4Ui_v3.0.0_Client.zip`**。

### 1. 复制客户端文件
打开你的 Sven Co-op 客户端目录：
```text
<Sven Co-op 游戏目录>\svencoop\metahook\plugins\
```

- **方式 A — 通用模式（任意 Sven Co-op 5.26 服务器都能用，推荐）**：
  - 只需把 **`In4Ui_v3.0.0_Client.zip`** 根目录里的 **`In4Ui.dll`** 复制到上述 `plugins\` 目录。
  - 若目标服务器装有 `In4UniversalMenu.as`，进服按 **`O` 键**就会自动同步该服专属图形菜单并缓存到 `in4_cache\*.umenu`（下次进服秒开）；若目标服没装任何配套插件，也会提供内置的通用快捷菜单。
- **方式 B — In4 深度模式（连接部署了 `In4Bridge.as v6.2` 的服务器）**：
  - 将 **`In4Ui.dll`** 与 `in4_deep_catalogs\` 里的全部 7 份图鉴 JSON（`shop_v1.json`、`ult_v1.json`、`aw_v1.json`、`wm_v1.json`、`xp_v1.json`、`maps_v1.json`、`farm_v1.json`）一并复制到 `plugins\` 目录。

### 2. 注册插件到 `plugins.lst`
用记事本打开：
```text
<Sven Co-op 游戏目录>\svencoop\metahook\configs\plugins.lst
```
在文件末尾**另起一行**添加：
```text
In4Ui.dll
```

> **安装避坑提示**
> - **切勿**把 `.json` 文件写进 `plugins.lst`；
> - **切勿**同时启用两个不同版本的 `In4Ui*.dll`（升级时请先退出游戏再覆盖旧 `In4Ui.dll`）；
> - 与 `ProjectSvenDivision`（`SvenDivision.dll`）完全隔离，可同时启用。

<!-- TODO: 贴图【玩家安装：plugins 目录文件列表与 plugins.lst 内容截图】 -->
> _【贴图位置：玩家安装目录与 `plugins.lst` 示例截图】_

### 3. 启动与日常使用
通过 MetaHookSv 启动游戏进服，按 **`O` 键**即可打开图形菜单；聊天框或控制台打字时不会误触。

| 按键 / 指令 | 作用 |
|---|---|
| `O` / `Esc` | 打开图形主目录 / 关闭当前面板（硬保护禁占 `Home`） |
| **`中文 / EN`** 按钮（右下角） | 一键切换菜单中英文界面（默认中文），立即保存至 `in4_ui.cfg` 重启游戏依然记住 |
| 卡片悬停 / 底部滑块 | 标题或说明被截断时悬停自动弹出完整气泡；右下角可随时开关 **`毛玻璃`** 与调节 **`透明度`**（自动保存到 `in4_ui.cfg`） |
| `!menu` / `/menu` | 通用模式下打开服务端声明式菜单 |
| `!umenu on / off / sync` | 启用、关闭或重新同步通用菜单（管理员还可执行 `!umenu reload` 热重载） |
| `!buy` / `!ult` / `!aw` / `!wm` / `!fx` / `!record` / `!xp` | In4 深度模式下直达对应子面板（左上角可「`<- 返回目录`」） |
| `!xxx fallback` / `!in4 off` | 临时或持久切回经典文字菜单 |
| `in4_ui_lang <zh\|en>` | 客户端控制台切换并记住界面语言（默认 `zh`） |
| `in4_ui_key <键名>` | 客户端控制台改热键（如 `in4_ui_key F7`，禁止设为 `HOME`） |
| `in4_ui_showmenu <0\|1>` | 开关原版 `1~0` 文字菜单 SHD 视觉接管（默认 `1`；战斗中弹窗仅允许按键直选，绝不抢鼠标） |
| `in4_ui_umenu_clear_cache` | 清空 `in4_cache\*.umenu` 本地菜单缓存 |
| `in4_ui_status` | 查看当前运行模式、缓存命中、补字库统计、`ShowMenu` 与安全白名单拦截计数 |

---

## 服主快速部署（3 步接入）

只需前往 **[Releases](https://github.com/In4Th3KiRu/in4-menu-ui/releases)** 下载服主端压缩包 **`In4Ui_v3.0.0_Server.zip`**，在服务端安装一个轻量 AngelScript 插件，**无需改写既有插件源码，也无需让玩家重新下载不同版本的 DLL**。

1. **直接解压覆盖服务端 `svencoop/` 目录**
   压缩包内已按真实目录排好：
   - `svencoop/scripts/plugins/In4UniversalMenu.as`（核心引擎）
   - `svencoop/scripts/plugins/In4UniversalEmit.as`（可选联动 SDK）
   - `svencoop/scripts/plugins/cfg/in4_universal_menu.cfg`（配置模板）
2. **（推荐）一键扫描你服里已装插件生成专属 `.cfg`**
   > 压缩包内附带 `tools/gen_universal_cfg.py`，可一键扫描你服里已装的所有插件生成草稿：
   > ```bash
   > python tools/gen_universal_cfg.py \
   >   --svencoop "/path/to/svencoop" \
   >   --out "/path/to/svencoop/scripts/plugins/cfg/in4_universal_menu.cfg" \
   >   --server-id my_server \
   >   --server-name "My Sven Co-op Server"
   > ```
   > 注意：`server_id` 仅允许 `[a-zA-Z0-9_-]`（≤ 32 字符），用于玩家端缓存文件名。
3. **注册插件并生效**
   编辑 `svencoop/default_plugins.txt`，在 `"plugins"` 块内添加（**请勿与 `In4Bridge.as` 同服混载**）：
   ```text
   "plugin"
   {
       "name"     "In4UniversalMenu"
       "script"   "In4UniversalMenu"
   }
   ```
   重启服务器或换图后，在服务端控制台 / AngelScript 日志看到类似输出即表示部署成功：
   ```text
   [In4UM] Ready v1 srv=my_server plugins=11 pub=7349B/70C hash=... adm=11439B/109C hash=...
   ```

---

## 服主后期维护：新装插件如何与 In4Menu 联动？

当你的服务器**新装、升级或下架了某个插件**时，可按需求从轻到重选择以下 4 种方式完成联动（**无需重启服务器或踢出在线玩家**）：

### 方式 A：零配置自动探测（适合常见热门插件）
`in4_universal_menu.cfg` 默认开启 `auto_presets = 1`。`In4UniversalMenu.as` 会在每次加载或热重载时通过 `g_PluginManager.GetPluginList()` 自动探测已安装插件：
- **已内置预设的插件**：`RockTheVote`、`EntityManager`、`PlayerManagement`、`Teleport`、`Vox`、`AntiRush`、`MapLightNightvision`、`SpeedoMeter`、`PlayerModelList`、`KickIdlePlayers2`、`Goto`、`SaveLoad`、`RollTheDice`、`PersonalNightVision`、`KillSoundFX`、`BuyMenu`、`PlayerModels`、`AfkDetector`。
- **自动排布与去重**：指令较多的插件会自动提级为**主目录独立卡片**；管理员专属内容会自动**排在菜单最后面**；若 `.cfg` 里已通过 `require_plugin` 配置了该插件，运行时会自动去重，避免重复出现。
- **你要做的事**：新装上述插件并启用后，只需重启/换图或在服内执行 **`!umenu reload`** 即可自动出现。

### 方式 B：用扫描脚本一键生成（推荐！新装未知第三方插件首选）
服务器新加了任何 `.as` 插件后，在本机或服务器上运行一次 `tools/gen_universal_cfg.py`：
```bash
python tools/gen_universal_cfg.py \
  --svencoop "/path/to/svencoop" \
  --out "/path/to/new_universal_menu.cfg" \
  --server-id my_server \
  --server-name "My Sven Co-op Server"
```
脚本会自动完成：
1. **热门插件精编模板**：对 `RockTheVote`、`EntityManager`、`PlayerManagement`、`Teleport`、`Vox`、`AntiRush`、`MapLightNightvision`、`SpeedoMeter`、`PlayerModelList`、`KickIdlePlayers2` 直接输出中文精编菜单（带参指令自动变成输入框，开菜单指令自动加 `close`）。
2. **未知插件智能启发式**：扫描 `.as` 源码里的 `CClientCommand`（`.` 命令）和 `!xxx` / `/xxx` 聊天指令：
   - 含 `admin` 或 `force`/`kick`/`ban`/`slay`/`slap`/`set_` 等前缀 → 自动分流到**管理员区**；
   - `set`/`give`/`spawn`/`poll`/`map`/`vox` 等常见带参指令 → 自动生成 **`input` 输入框**（不再傻傻发空命令刷 `Usage:`）；
   - `menu`/`vote`/`rtv`/`nom`/`shop`/`buy`/`models` 等 → 自动加 **`close`**（点完自动关面板让投票菜单显出来）；
   - 指令数 `≥ 4` 的大插件 → 自动提级为独立主目录页 `[page:plg_<id>]`。
3. 把需要新增的 `[page:...]` 或 `[section:...]` 段落合并进你的 `in4_universal_menu.cfg`（或直接替换），游戏内管理员输入 **`!umenu reload`** 即可**热更新并推送给所有在线玩家**。

### 方式 C：手动精修 `in4_universal_menu.cfg`（最灵活）
打开 `svencoop/scripts/plugins/cfg/in4_universal_menu.cfg`（务必保存为 **UTF-8 无 BOM + 纯 LF 换行**），按如下格式随时增删页面或条目：

```ini
# 示例：为新装的“特效插件”新增一个独立主目录卡片
[page:my_fx]
kicker = CUSTOM FX
title = 个人特效菜单
desc = 控制拖尾、音效与称号（支持搜索）
cmd_hint = !fx / !trail
accent = cyan                   # 强调色: orange / amber / green / red / cyan / muted
admin = 0                       # 1 = 仅管理员可见（自动排到最后，普通玩家清单物理剔除）
require_plugin = MyFxPlugin     # 依赖插件名（逗号分隔任一命中即显示；未安装自动隐藏）
searchable = 1                  # 1 = 顶部显示实时搜索框
cols = 3                        # 1~6 列自适应对齐（同一行自动等高）
layout = grid                   # grid / list / maps

[section:my_fx:main]
title = EFFECT SETTINGS / 特效开关
cols = 2
# 语法: item = 类型|标题|副标题说明|执行命令|标志|强调色|扩展字段
item = cmd|打开特效菜单|弹出原插件菜单|say !fx|close|cyan|
item = toggle|切换拖尾|开关个人拖尾|say !trail|0|green|trail_on
item = input|自定义称号|输入称号文字后执行|say !title {input}|0|amber|输入称号...
item = confirm|重置个人数据|清空当前特效配置 (5s 确认)|say !fxreset|0|red|
```

#### 8 种控件类型速查
| 类型 | 用途 | 扩展字段（第 7 列） |
|---|---|---|
| `cmd` | 一键执行命令 | 留空 |
| `confirm` | 危险操作（5s 内二次点击确认） | 留空 |
| `toggle` | 状态开关按钮（右上角显示开/关） | 绑定的实时变量名（如 `nv_on`） |
| `input` | 带文本输入框的命令（`{input}` 替换为输入内容） | 输入框占位提示文字 |
| `nav` | 跳转到菜单内另一个页面 | 目标页面 `id`（如 `general`） |
| `kpi` | 实时状态展示卡片 | 显示文本/变量（如 `{map}`、`{players}`） |
| `text` | 纯文字说明卡片 | 留空 |
| `map` | 地图浏览器条目 | 分类标签（如 `Official`、`HL1`） |

- **常用 `flags`（第 5 列，逗号分隔）**：`0`（无）、`close`（执行后自动关闭面板）、`admin`（仅管理员可见并独立编译下发）、`act`（配合 `act:<id>` 调用服务端自定义动作）。
- **内置实时变量**：`{map}`（当前地图）、`{players}`（在线人数）、`{server}`（服务器名）、`{plugins}`（已加载插件数）、`{input}`（仅 `input` 控件用户输入）。
- **自定义双语文案（可选）**：任意标题/说明/占位提示均可写成 `中文;;English`（例如 `item = cmd|商店;;Open Shop|打开商店;;Browse weapons|say !buy|close|green|`）；内置模板与扫描脚本生成的所有文案已自带完整英文映射，玩家点击右下角 **`中文 / EN`** 即可整页即时切换。

### 方式 D：插件源码深度联动（第 3 层 `In4UniversalEmit.as` SDK）
如果你是插件作者或会写 AngelScript，可以把 `server/In4UniversalEmit.as` 放到 `svencoop/scripts/plugins/`，在你的插件顶部 `#include` 即可实时推送变量、切换开关、弹底部提示或直接唤起指定菜单页（**零 hook、零 `$s_*`、零 HUD 通道占用、未启用玩家零发包**）：

```angelscript
#include "In4UniversalEmit"

void OnBuySuccess(CBasePlayer@ p, int money)
{
    In4UM::SetVarInt(p, "gold", money);   // 实时刷新菜单内的 {gold} KPI 卡片
    In4UM::SetToggle(p, "nv_on", true);   // 同步 toggle 卡片开/关状态
    In4UM::Toast(p, 0, "购买成功！");     // 底部提示（0=绿, 1=黄, 2=红）
}

void OpenShopPage(CBasePlayer@ p)
{
    In4UM::OpenPage(p, "my_shop");        // 直接打开 O 键菜单里的指定页面
}
```

需要在菜单里点击按钮直接触发 AngelScript 函数？只需在 `In4UniversalMenu.as` 的 `HandleCustomAction(CBasePlayer@ p, const string& in actionId, const string& in arg)` 里加分支（敏感操作务必先判断 `IsAdmin(p)`），并在 `.cfg` 里配 `item = cmd|...|...|act:你的动作id|act|...|`。

### 日常运维场景速查表
| 维护场景 | 操作方式 | 是否需要重启服 |
|---|---|---|
| 修改了菜单文案 / 增删按钮 / 改分类 | 编辑 `in4_universal_menu.cfg` 后执行 **`!umenu reload`** | **不需要**（在线玩家自动收新版本） |
| 新装了常见热门插件（如 RTV / Teleport） | 启用插件后换图或 **`!umenu reload`** | **不需要**（`auto_presets=1` 自动识别） |
| 新装了未知第三方插件 | 跑 `gen_universal_cfg.py` → 合入 `.cfg` → **`!umenu reload`** | **不需要** |
| 下架了某个插件 | 若配置里写了 `require_plugin = 插件名`，插件卸掉后对应页会自动隐藏 | **不需要** |
| 服务器新增了地图 | 更新 `mapvote.txt` / `mapvote.cfg` 后 **`!umenu reload`** | **不需要**（`auto_maps=1` 自动重读） |
| 某玩家看到的还是旧菜单 | 玩家点击主目录右上角 **`刷新菜单`**，或在控制台执行 `in4_ui_umenu_clear_cache` | — |

更多服务端配置细节见 [server/README.md](./server/README.md)。

---

## 通用四层架构与安全机制

| 层级 | 名称 | 核心能力 |
|---|---|---|
| **第 1 层** | **声明式配置表与分片缓存** | `in4_universal_menu.cfg` 支持 `grid` / `list` / `maps` 布局与 8 类控件；**Public / Admin** 物理隔离双清单编译；Canonical TSV + Base64URL 分片（单包 `<= 168B`）+ FNV-1a 校验；`in4_cache/*.umenu` 本地缓存命中零重复流量 |
| **第 2 层** | **自动探测预设 + 离线扫描工具** | `g_PluginManager.GetPluginList()` 运行时探测 + 大插件自动提级独立主页 + 管理员内容自动置底 + `require_plugin` 去重；附 `tools/gen_universal_cfg.py` 热门精编模板与启发式扫描 |
| **第 3 层** | **开放插件联动 SDK** | `In4UniversalEmit.as` 无状态 `#include` 库，第三方插件可实时推变量、控 `toggle`、弹 Toast、开指定页 |
| **第 4 层** | **原版 `ShowMenu` 视觉接管** | 将老插件的 GoldSrc `1~0` 文字菜单转为 SHD 毛玻璃面板（默认开，`in4_ui_showmenu 0` 可关）；战斗中弹窗纯按键直选零抢鼠标，`ESC` / `O` 一键取消不吞键 |

- **4 种运行态自动识别**：根据握手 `caps` 自动切换 `in4_deep`、`universal`、`hybrid`、`standalone`。
- **运行时 BMP 动态补字库**：自动追踪菜单、变量、`UMA` 提示、`ShowMenu` 与玩家名中的生僻字/日文/西里尔等字符并节流重建图集（上限 `8192`，韩文可选合并 `malgun.ttf`）。
- **默认拒绝安全白名单**：拦截 `quit` / `exit` / `bind` / `unbind` / `exec` / `alias` / `connect` / `rcon` / `cl_*` / `gl_*` / `in4_ui_*` / `.sdiv_*` / `.in4_hello` 以及 `;` / `"` / `|` / 控制字符注入；危险静态命令在 UI 直接禁用并标 **`[已拦截]`**。

---

## 常见问题排查（FAQ）

- **Q：按 `O` 键显示「通用独立模式」或「等待握手」？**
  - 目标服务器未安装 `In4UniversalMenu.as` 或 `In4Bridge.as` 时会自动进入「通用独立模式」，这是正常现象；若你是服主且已安装服务端脚本，请检查 `default_plugins.txt` 拼写与 `svencoop/logs/Angelscript/` 日志是否出现 `[In4UM] Ready ...`。
- **Q：为什么点某个按钮弹出 `Usage: ...` 提示？**
  - 说明该插件命令需要带参数。把 `.cfg` 中该条目的类型从 `cmd` 改为 `input`，并在命令模板里加上 `{input}`（例如 `say !sethealth {input}`），执行 **`!umenu reload`** 即可。
- **Q：为什么点完 `rtv` / `nom` 看不到投票菜单？**
  - 确保该条目的 `flags`（第 5 列）包含 **`close`**，点击后会自动关闭 `O` 键面板让投票菜单正常显示。
- **Q：普通玩家能看到管理员按钮吗？**
  - 不能。所有 `admin = 1` 的页面/分区和带 `admin` 标志的条目在服务端编译普通玩家清单时会被**物理剔除**，同时管理员对所有敏感操作仍有服务端 `IsAdmin(p)` 二次校验。
- **Q：升级 `In4Ui.dll` 时提示文件被占用？**
  - 请先完全退出 Sven Co-op 游戏进程再覆盖 `In4Ui.dll`。
- **Q：出现文字显示异常或想排查兼容问题？**
  - 打开控制台执行 `in4_ui_status`，并查看 `svencoop/metahook/plugins/in4_ui_boot.log`（含 `OpenPanel`、`RenderFirstFrame`、`HGLRC` 与 `glErr` 诊断信息）。

---

## In4 深度模式（兼容 v2.8.0）

连接部署了 **`In4Bridge.as v6.2`** 及配套插件的服务器时，自动启用完整 **7/7 深度面板**：

| 模块 | 入口指令 | 核心功能 |
|---|---|---|
| **黑山商店** | `!buy` | 28 件商品（`shop_v1.json`）、分类筛选与搜索、`$3000` 核心套装 / `$10000` 全图鉴满配、一键重买、免费 `!rtd`、赏金 8 折划线价与护甲上限显示 |
| **武器大招终端** | `!ult` | 28 把武器 × 3 种大招 = **84 项**（`ult_v1.json`）、搜索过滤、手持高亮、`1觉 / 3觉 / 5觉` 标识与 `自动装备最高档` 开关 |
| **觉醒进度与设置** | `!aw` | 28 把武器五阶觉醒进度与冠名（`aw_v1.json`）、五觉收藏 `X/28`、HUD / 弹道特效 / R 键模式切换，一键跳转对应 `!ult` |
| **武器专精与纪录** | `!wm` / `!fx` / `!record` | 3 标签页（`wm_v1.json`）：18 组基础专精进度条、19 项个人特效/档位/外观皮肤/战斗反馈开关、个人战绩纪录与 28 武器累计击杀 |
| **经验值与转生** | `!xp` | 3 标签页（`xp_v1.json`）：非线性升级进度条、一键转生、血甲上限分开强化至 `300`、11 大转生技能开关、称号与光环外观 |
| **常用工具与地图池** | `nom` / `!rtd` / `!afk` | 一键直达常用工具；内置 **506 张可搜索地图池**（动态换行战役分类），保留经典文字 `rtv` |
| **管理员控制台** | `!farm` / `!event` / `!cd` | **仅管理员可见（6 标签页）**：总览与 12 项导演事件 / `!cd` 控制组、15 开关、难度调整、50 词条开关、实时玩家数据编辑、18 组专精与 28 把觉醒实时管理 |

---

## 目录结构

```text
in4-menu-ui/
├── CMakeLists.txt
├── build.bat                    # Windows x86 MSVC 一键编译脚本（Release /DNDEBUG，静态 CRT /MT）
├── LICENSE                      # MIT License
├── server/                      # 通用模式服务端组件（任意 Sven Co-op 5.26 服可用）
│   ├── In4UniversalMenu.as      # 声明式菜单引擎 + 双清单 + 自动探测 + 管理员置底 + 分片下发
│   ├── In4UniversalEmit.as      # 第三方插件无状态 #include SDK
│   ├── in4_universal_menu.cfg   # 声明式菜单配置模板（UTF-8 / 纯 LF）
│   └── README.md                # 服主接入与扩展指南
├── tools/
│   └── gen_universal_cfg.py     # 离线扫描脚本（精编热门模板 + 未知插件启发式）
├── catalog/                     # In4 深度模式 7 份静态图鉴 JSON
├── src/
│   ├── plugin_main.cpp          # MetaHookSv IPluginsV4 入口、双模式路由、HGLRC 保护与诊断日志
│   ├── imgui_scope.h            # 独立 ImGuiContext* RAII 作用域保护
│   ├── in4_config.h/.cpp        # 本地配置持久化 (in4_ui.cfg: blur/alpha/hotkey/showmenu_ui)
│   ├── in4_input.h/.cpp         # O 键与边沿鼠标/光标切换、ShowMenu 次级鼠标态与防吞键透传
│   ├── in4_cmd_guard.h/.cpp     # 客户端命令默认拒绝安全白名单
│   ├── in4_font.h/.cpp          # 运行时 BMP 动态补字库追踪器
│   ├── in4_umenu.h/.cpp         # 通用菜单模型、FNV-1a / Base64URL、TSV/INI 解析、分片与缓存
│   ├── in4_showmenu.h/.cpp      # GoldSrc ShowMenu 二进制/分片/颜色码解析器
│   ├── in4_net.h/.cpp           # \x01IN4| v6.2 + Universal 协议解析与命令编码
│   ├── in4_state.h              # 双模式状态快照与运行时状态
│   ├── catalog_loader.h/.cpp    # 零依赖 UTF-8 JSON 图鉴加载器
│   ├── shd_layout.h             # 跨比例自适应窗口与缩放倍率计算
│   ├── shd_blur.h/.cpp          # OpenGL3 GLSL 四遍 1/4 分辨率毛玻璃模糊
│   ├── shd_theme.h/.cpp         # 共享 SHD 玻璃主题、顶栏/返回目录与底栏贴边控件
│   ├── ui_universal.h/.cpp      # 通用声明式面板（行对齐网格、溢出省略气泡、管理员置底）
│   ├── ui_showmenu.h/.cpp       # 可选原版 ShowMenu SHD 视觉接管面板
│   └── ui_*.h/.cpp              # In4 深度面板（home/buy/ult/aw/wm/xp/tools/maps/farm）
└── tests/
    └── test_protocol.cpp        # 纯 C++17 协议、白名单、补字库、缓存、ShowMenu 与布局单测
```

---

## 协议与安全简述

- **下行通道**：`NetworkMessages::TextMsg`（`HUD_PRINTCONSOLE`），前缀 `\x01IN4|`，单包 payload `<= 168B`（UTF-8 安全截断），未激活玩家零发包；不占 HUD 文字通道 `1~4`，严禁 `$s_*` 字符串键值。
- **握手协商**：`HELLO|<protoVer>|<shopVer>|<caps>|<ultVer>|<permFlags>[|awVer|wmVer|xpVer|farmVer]`（向后兼容 v1~v6；通用服 `shopVer=0, caps=umenu`）。
- **通用协议帧**：
  - 下行：`UMH|<serverId>|<hash8>|<bytes>|<chunks>|<menuVer>|<flags>`、`UMC|<hash8>|<idx>|<b64url>`、`UMEND|<hash8>`、`UMV|<key>|<val>`、`UMVCLR`、`UMA|<seq>|<level>|<text>`、`UMOPEN|<pageId>`、`CLOSE|umenu`。
  - 上行：`.in4_hello <0|1> [clientVer]`、`.in4_ucmd hit <hash8>`、`.in4_ucmd pull <hash8> <start>`、`.in4_ucmd act <id> [arg]`、`.in4_ucmd sync`。
- **In4 深度协议帧**：`BUY` / `ULT` / `AWH`+`AWX` / `WMH`+`WML`+`WMP`+`WMR`+`WMK` / `XP1`+`XP2` / `FM1`+`FM2` / `PLRS`+`PLR` / `ADM1`+`ADMW`+`ADMA` / `ACK`。

---

## 从源码构建（Windows x86）

### 依赖版本
- [Dear ImGui](https://github.com/ocornut/imgui) `v1.91.9b` → `third_party/imgui/`
- [MetaHookSv](https://github.com/MetaHookSv/MetaHookSv) `04029aa`（含子模块 `MetaHook` `e7ca5ca7`）→ `third_party/metahooksv/`
- Visual Studio Build Tools（MSVC x86 + Windows SDK）

### 编译与测试
- 一键编译：直接运行 **`build.bat`**（自动执行 `in4_protocol_tests.exe` 单测、编译 Release `/DNDEBUG` 静态 CRT `/MT` 版 `dist/In4Ui.dll`、清理 `.exp`/`.lib`、校验 `CreateInterface` 导出并拷贝全部 7 份 JSON 图鉴到 `dist/`）。
- 仅跑 C++ 单测（CMake）：
  ```bash
  cmake -S . -B build -DIN4_BUILD_TESTS=ON -DIN4_BUILD_PLUGIN=OFF
  cmake --build build
  ctest --test-dir build --output-on-failure
  ```

---

## 二次适配与开发指南

- [AGENTS.md](./AGENTS.md) — 工程红线、隔离规范、适配路径与提交前检查清单
- [HANDOFF.md](./HANDOFF.md) — 全量模块职责表、协议速查、排障与待办
- [TODO.md](./TODO.md) — 后续规划路线图

## 致谢

- **[ProjectSvenDivision](https://github.com/melon5595/ProjectSvenDivision)** — UI 美术风格灵感来源（SHD 橙细框 + 半透明毛玻璃战术界面），强烈推荐搭配使用
- **[MetaHookSv](https://github.com/MetaHookSv/MetaHookSv)** — Sven Co-op / SvEngine 客户端插件框架
- **[Dear ImGui](https://github.com/ocornut/imgui)** — 轻量高效的即时模式 GUI 库

## 开源协议

本项目源码采用 [MIT License](./LICENSE)。
