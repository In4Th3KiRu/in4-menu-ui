# AGENTS.md — `in4-menu-ui` (`v3.0.0`) 一键部署与协作规范

**简体中文** | [English](./AGENTS_EN.md)

> *For English instructions (turnkey AI-Agent setup for players, server owners, and developers), see [AGENTS_EN.md](./AGENTS_EN.md).*

欢迎使用 **`in4-menu-ui` `v3.0.0`** —— 面向 **Sven Co-op 5.26** 的独立 **MetaHookSv + Dear ImGui（OpenGL3）全服通用双模式 O 键图形菜单**。

无论你是人类用户，还是用户的 AI Agent（Claude Code / OpenAI Codex / Antigravity / Cursor 等），请先按**第 1 节**确定当前任务所属工作流，再严格遵守**第 6 节**安全与引擎红线。

> **致谢与定位**：界面**仿照 [ProjectSvenDivision](https://github.com/melon5595/ProjectSvenDivision) 的 SHD 战术 HUD 美术风格设计**，但网络协议、配置、上下文与源码完全独立，可与 `ProjectSvenDivision` 安全共存。
> **文档入口**：中文 [README.md](./README.md) · English [README_EN.md](./README_EN.md) · 架构交接 [HANDOFF.md](./HANDOFF.md) · 服务端指南 [server/README.md](./server/README.md)

---

## 1. 场景速查（Agent 先选路径）

| 用户诉求 | 执行路径 | 是否需要编译 |
|---|---|---|
| “帮我在客户端装好 O 键菜单 / 升级新版 DLL” | **工作流 A：玩家客户端一键安装** | 否（用 Release 压缩包） |
| “帮我在我的 Sven Co-op 服务器部署通用 O 键菜单” | **工作流 B：服主服务端一键部署** | 否（用 Release 压缩包） |
| “我刚给服务器装了新插件，帮我接入 O 键菜单” | **工作流 C：服主后期维护与插件联动** | 否（`!umenu reload` 热重载） |
| “帮我改 UI / 加新面板 / 改协议 / 编 DLL” | **工作流 D：开发者二次开发与构建** | 是（MSVC x86 / CMake） |

> **关键原则**：自 `v3.0.0` 起，**单份 `In4Ui.dll` 即可零编译适配任意 Sven Co-op 5.26 服务器**。除非要新增深度可视化定制面板，否则**不要**要求服主或玩家自行编译 C++。

---

## 2. 工作流 A：玩家客户端一键安装（Zero-Compile）

**Release 包**：统一下载 **`In4Ui_v3.1.0_Client.zip`**（通用服与 In4 深度服共用同一份 `In4Ui.dll`）。

1. **确认游戏已完全关闭**（避免覆盖正在加载的 `In4Ui.dll` 导致文件占用或崩溃）。
2. **确认前置**：玩家已安装 Sven Co-op 5.26 与 MetaHookSv 启动器（`In4Ui.dll` 为 Win32 x86 `/MT` 静态 CRT，无需额外 VC++ 运行库）。
3. **定位目录并复制文件**：
   - 将 `In4Ui.dll` 复制到：
     `<Sven Co-op>/svencoop/metahook/plugins/In4Ui.dll`
   - 直接将压缩包内的 `In4Ui.dll` 与 7 份 `*_v1.json` 图鉴（合计约 16 KB，通用服/深度服共用）一并放入同一个 `plugins/` 目录（仅玩通用服时也可只放 `In4Ui.dll`）。
   - **严禁**删除、修改或替换 `SvenDivision.dll`；**严禁**同时保留两份 `In4Ui*.dll`。
4. **更新 `plugins.lst`（去重）**：
   - 编辑 `<Sven Co-op>/svencoop/metahook/configs/plugins.lst`；
   - 确保末尾**仅存在一行** `In4Ui.dll`（已存在则不重复追加）；
   - **严禁**把 `*.json` 写入 `plugins.lst`。
5. **交付验收提示**：
   - 通过 MetaHookSv 启动进服，按 **`O` 键**打开/关闭菜单（`Home` 键已硬保护禁用）；
   - 右下角 **`中文 / EN`** 按钮（或控制台 `in4_ui_lang en` / `zh`）可随时切换中英文，默认中文，立即写入 `in4_ui.cfg` 永久记住；
   - 若打不开，引导用户在控制台输入 `in4_ui_status` 并查看 `plugins/in4_ui_boot.log`。

---

## 3. 工作流 B：服主服务端一键部署（Zero-Compile，任意 Sven Co-op 5.26 服）

**Release 包**：前往 **[v3.0.0 Release 页面](https://github.com/In4Th3KiRu/in4-menu-ui/releases/tag/v3.0.0)** 下载 `In4Ui_v3.0.0_Server.zip`（`v3.1.0` 仅更新玩家端，服主端沿用 `v3.0.0` 完全兼容；也可直接使用本仓 `server/` 与 `tools/` 目录）。

> **隐私红线**：操作服主目录时**只读扫描** `default_plugins.txt`、`mapvote.txt`/`mapvote.cfg` 与自定义 `.as` 插件源码；**严禁**读取、输出、上传或修改 `server.cfg`、`admins.txt`、`store/` 玩家存档、RCON 密码或任何 Token。

1. **复制服务端脚本**：
   - 复制 `In4UniversalMenu.as` → `<svencoop>/scripts/plugins/In4UniversalMenu.as`
   - （可选，用于第三方插件实时推变量/Toast）复制 `In4UniversalEmit.as` → `<svencoop>/scripts/plugins/In4UniversalEmit.as`
2. **自动扫描生成 `.cfg` 配置**（纯 Python 3 标准库，UTF-8 纯 LF 输出）：
   ```bash
   python tools/gen_universal_cfg.py \
     --svencoop "<path/to/svencoop>" \
     --out "<path/to/svencoop>/scripts/plugins/cfg/in4_universal_menu.cfg" \
     --server-id "<my_server_id>" \
     --server-name "<My Server Name>"
   ```
   - `server_id` 仅允许 `[a-zA-Z0-9_-]`（`<= 32` 字符），用作客户端本地缓存文件名；
   - 建议先加 `--dry-run` 预览扫描结果再正式写入。
   - **必须确认**生成的 `in4_universal_menu.cfg` 为 **UTF-8 无 BOM + 纯 LF（`\n`）**。
3. **注册插件到 `default_plugins.txt`（去重）**：
   - 打开 `<svencoop>/default_plugins.txt`，若尚未包含 `In4UniversalMenu`，追加：
     ```text
     "plugin"
     {
         "name"     "In4UniversalMenu"
         "script"   "In4UniversalMenu"
     }
     ```
4. **验收与回读**：
   - 换图或重启服务端后，检查 `<svencoop>/logs/Angelscript/` 最新日志，确认 `In4UniversalMenu` **0 error / 0 warning**；
   - 若日志报错，优先检查第 6.4 节 AngelScript 5.26 语法踩坑与 `.cfg` 行尾编码。
   - 提醒玩家安装 `In4Ui_v3.1.0_Client.zip` 中的 `In4Ui.dll` 进服按 `O` 键测试；管理者可见页（`admin = 1`）在客户端会自动排在主目录最后面。

---

## 4. 工作流 C：服主后期维护（新装插件联动 O 键菜单）

当服主新增或替换了服务器插件时，按以下 **4 层决策树**接入，**全程无需重新编译 `In4Ui.dll`**：

1. **先走第 2 层（最省事，推荐）**：
   - 若只想快速把新插件指令加入菜单：先用 `gen_universal_cfg.py --out in4_universal_menu.draft.cfg` 生成草稿，**人工或对比合并**新区块进现有 `in4_universal_menu.cfg`（不要直接覆盖服主已精修的自定义页面）。
2. **手动补充 / 双语定制**：
   - 在 `in4_universal_menu.cfg` 中新增 `[page:<id>]` 或 `[section:<page>:<sec>]`，强烈推荐加上：
     - `require_plugin = <PluginName>`（卸载插件后自动隐藏，不会出现死按钮）；
     - `admin = 1`（仅管理员可见，且物理剔除出普通玩家清单）；
     - **内联双语语法 `中文;;English`**：对任意标题、副标题、占位符使用 `中文;;English`（例如 `item = cmd|打开商店;;Open Shop|打开商店菜单;;Open shop menu|say !buy|0|orange|`），客户端切换 `中文 / EN` 时即可完美显示。
3. **如需实时 KPI / 开关 / Toast（第 3 层，可选）**：
   - 在目标 `.as` 插件顶部 `#include "In4UniversalEmit"`，调用 `In4UM::SetVar` / `SetVarInt` / `SetToggle` / `Toast` / `OpenPage`（未激活桥接的玩家零发包）。
4. **原版 `ShowMenu` 菜单（第 4 层，零配置）**：
   - 插件弹出的经典 `1~0` 文字菜单（如 `nom` / `rtv`）由客户端自动按 SHD 毛玻璃风格接管，无需改动原插件。
5. **零重启热生效**：
   - 保存 `.cfg` 后，管理员在游戏聊天框执行 **`!umenu reload`** 即可重新读取配置并向所有在线玩家下发新版本；客户端自动更新 `in4_cache/*.umenu` 本地缓存与动态字库。

---

## 5. 工作流 D：开发者二次开发与构建

### 5.1 `v3.0.0` 核心模块地图

| 路径 | 职责 |
|---|---|
| `src/imgui_scope.h` | `ImGuiContext*` RAII 切换保护 |
| `src/in4_input.h/.cpp` | `O` 键触发、边沿光标/SDL2 相对鼠标切换、`WndProc` 透传（禁 `Home`） |
| `src/in4_config.h/.cpp` | `in4_ui.cfg` 持久化（毛玻璃、透明度、热键、语言 `lang=zh\|en`、`showmenu_ui`） |
| `src/in4_cmd_guard.h/.cpp` | 客户端命令安全白名单（默认拦截危险控制台命令与注入字符） |
| `src/in4_font.h/.cpp` | 运行时 BMP 动态补字库追踪器（防 `?` 缺字，上限 `8192`） |
| `src/in4_i18n.h/.cpp` | 通用菜单客户端英文翻译器（`中文;;English` + 预置词典 + 动态模板 + 标题清理） |
| `src/in4_i18n_in4.h/.cpp` | In4 深度模式全量英文词典（7 份 JSON 图鉴 + `in4_net.cpp` ACK/toast，644 条） |
| `src/in4_umenu.h/.cpp` | 通用菜单数据模型、FNV-1a/Base64URL、INI/TSV 解析、分片重组、`in4_cache/*.umenu` |
| `src/in4_showmenu.h/.cpp` | GoldSrc `ShowMenu` 二进制/分片/颜色码解析与 `menuselect` 编码 |
| `src/shd_blur.h/.cpp` / `shd_layout.h` / `shd_theme.h/.cpp` | 毛玻璃模糊、`82%×80%` 自适应布局、统一顶底栏与 `UiTr(zh, en)` |
| `src/ui_universal.h/.cpp` / `ui_showmenu.h/.cpp` | 通用声明式 UI 渲染器（管理员自动置底、文本截断气泡）与 `ShowMenu` 接管面板 |
| `src/in4_state.h` / `in4_net.h/.cpp` / `catalog_loader.h/.cpp` | `\x01IN4|` 双模式协议、快照结构、零依赖 JSON 解析器 |
| `src/ui_{home,buy,ult,aw,wm,xp,tools,maps,farm}.h/.cpp` | In4 深度模式全部面板（全部支持中英文切换） |
| `src/plugin_main.cpp` | MetaHookSv `IPluginsV4` 入口、Hooks、CJK 字库烘焙、面板路由 |
| `server/In4UniversalMenu.as` / `In4UniversalEmit.as` / `in4_universal_menu.cfg` | 通用服务端引擎、开放 SDK 与默认配置模板 |
| `tools/gen_universal_cfg.py` | 离线扫描 `default_plugins.txt` 与 `.as` 自动生成 `.cfg` 草稿脚本 |
| `catalog/*.json` | 7 份 In4 深度模式静态图鉴（`shop` / `ult` / `aw` / `wm` / `xp` / `maps` / `farm`） |
| `tests/test_protocol.cpp` | 纯 C++17 协议、白名单、字库、分片缓存、ShowMenu 与全量中英翻译单测 |

### 5.2 UI、字体与双语开发规范
- **复用统一框架**：所有面板必须复用 `shd_theme.h/.cpp`、`shd_blur.h/.cpp`、`shd_layout.h`；子面板使用 `DrawShdPanelHeader(..., showBackBtn = true, ...)` 与 `DrawShdPanelFooter(...)`（禁止各页手写浮动底栏）。
- **双语铁律**：新增任意 UI 可见文案必须使用 `UiTr(zh, en)`；新增 `catalog/*.json` 词条或 `in4_net.cpp` toast 必须同步补入 `src/in4_i18n_in4.cpp` 并确保 `TestIn4DeepCatalogI18n()` 通过；通用菜单模板变更同步更新 `src/in4_i18n.cpp` 与 `TestUniversalI18n()`。
- **字库防 `?`**：新增硬编码中文文案或图鉴字段时，同步加入 `plugin_main.cpp` 的 `LoadCjkFontLocked()`（通用模式动态推送文本自动走 `DynamicGlyphTracker` 补烘）。
- **禁止符号**：不使用 `★` 或彩色 Emoji。

### 5.3 构建、单测与发包检查
- **完整构建 + 全量单测（Windows MSVC x86）**：
  ```bat
  build.bat
  ```
  会自动运行 `in4_protocol_tests.exe`、编译 Release `/DNDEBUG /MT` 静态 CRT `dist\In4Ui.dll`、清理 `.exp`/`.lib`、校验 `CreateInterface` 导出并拷贝 7 份 JSON 到 `dist\`。
- **仅跑纯 C++ 单测（无 MSVC x86 插件依赖）**：
  ```bash
  cmake -S . -B build -DIN4_BUILD_TESTS=ON -DIN4_BUILD_PLUGIN=OFF
  cmake --build build
  ctest --test-dir build --output-on-failure
  ```
- **发包双轨规则**：
  - `In4Ui_v3.0.0_Client.zip`：平铺根目录 `In4Ui.dll` + 7 份 `*_v1.json` + 玩家安装说明；
  - `In4Ui_v3.0.0_Server.zip`：`svencoop/scripts/plugins/` + `tools/gen_universal_cfg.py` + 服主部署与维护手册。
- **提交前必检**：纯 LF（`build.bat` 除外）、零敏感信息（IP / SteamID / 个人路径 / Token / 密码）、对应单测与文档（`README.md` / `README_EN.md` / `HANDOFF.md`）同步更新。

---

## 6. 不可违背的安全与引擎红线

### 6.1 与 `ProjectSvenDivision` 及其他客户端插件隔离
- **绝不触碰** `\x01SDIV|`、`.sdiv_hello`、`$i_sdiv_active` 或 `Home` 键（`VK_HOME` 在 `in4_input.cpp` 硬保护禁止绑定）。
- 始终保持独立 `ImGuiContext*`（`io.IniFilename = nullptr`、`io.LogFilename = nullptr`），每次操作必须用 `ScopedImGuiContext` RAII 保护。
- **关闭态零干扰**：`!in4::IsPanelOpen()` 时 `RenderOverlayFrame()` 直接返回（零 GL 绘制、零 ImGui 帧、零毛玻璃抓图）；关闭态 Win32 事件 100% 透传原链。

### 6.2 权限、白名单与协议安全
- **服务端永远是唯一权威**：客户端显隐（`state.IsAdmin()`）仅用于 UX 展示；所有敏感 `act:*` / `.in4_cmd` 必须在服务端做 `AdminLevel >= ADMIN_YES` 二次鉴权。
- **通用菜单双清单**：普通玩家收到的清单已物理剔除所有 `admin = 1` 页面/分区/条目。
- **客户端命令白名单（`in4_cmd_guard`）**：默认拦截 `quit`、`bind`、`exec`、`alias`、`connect`、`rcon`、`cl_*`、`in4_ui_*`、`.sdiv_*`、`.in4_hello` 以及 `;` / `"` / 换行 / 控制字符注入。
- **GoldSrc 下行限制**：`TextMsg`（`HUD_PRINTCONSOLE`）单包 payload 严格 **`<= 168B`**（UTF-8 安全截断）；未激活桥接玩家零额外发包；不占 HUD 通道 `1~4`。

### 6.3 隐私与本机操作边界
- 公开仓严禁提交真实 IP、SteamID、Token、密码、个人本地路径或含敏感配置的 `server.cfg` / `admins.txt` / `store/`。
- **除非用户明确要求**，禁止 AI Agent 主动修改用户本机 Steam 游戏目录或运行中的 `svends.exe`。

### 6.4 Sven Co-op 5.26 AngelScript 已知踩坑
- **零 `$s_*` `CustomKeyvalues`**：跨插件通信一律使用 `$i_*` 或 `$f_*`（写入 `$s_*` 曾导致 `svends_i686` 段错误崩服）。
- 避免使用无符号整数字面量 `u` 后缀（部分 AngelScript 5.26 解析环境报错）。
- 函数签名避免对基本类型使用 `&inout`。
- `g_Log.PrintF` 勿依赖 `%d` / `%s` 格式化占位符（改用字符串拼接）。

---

## 7. Agent 排障速查清单

| 现象 | 排查顺序 |
|---|---|
| 客户端按 `O` 无反应 / 未加载 | ① 控制台 `in4_ui_status` 看 `imgui` / `conn` / `caps` / `key`；② 查 `plugins/in4_ui_boot.log`；③ 确认 `plugins.lst` 无重复行且无旧 `In4Ui*.dll` 残留 |
| 通用菜单提示等待握手 | ① 查服务端 `default_plugins.txt` 是否注册 `In4UniversalMenu`；② 查最新 `AS_server_*.log` 是否有编译错误；③ 客户端执行 `!umenu sync` |
| 改了 `.cfg` 不生效 | ① 确认保存为 UTF-8 纯 LF；② 游戏内执行 `!umenu reload`；③ 必要时客户端执行 `in4_ui_umenu_clear_cache` 清缓存重拉 |
| 点击按钮被拦截 / 不执行 | ① 检查是否触发了 `in4_cmd_guard` 白名单（如包含 `;`、`exec`、`cl_` 等）；② 管理员指令确认服务端 `admins.txt` 鉴权通过 |
| 英文模式下个别按钮仍显示中文 | ① 通用菜单自定义词条请改用 `中文;;English`；② 深度模式词条补入 `src/in4_i18n_in4.cpp` 并重跑 `TestIn4DeepCatalogI18n()` |
| 界面出现 `?` 缺字 | ① 通用模式动态文案会自动补烘（上限 `8192`）；② 硬编码/JSON 静态文案需加入 `plugin_main.cpp` `LoadCjkFontLocked()` 并重编 |
