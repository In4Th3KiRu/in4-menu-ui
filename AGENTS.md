# AGENTS.md — `in4-menu-ui` 开发与二次适配协作规范

欢迎使用 **`in4-menu-ui`**（面向 **Sven Co-op 5.26** 的独立 **MetaHookSv + Dear ImGui OpenGL3** 鼠标交互可视化菜单模板）！
无论你是人类开发者，还是 AI Agent（Claude Code / OpenAI Codex / Antigravity 等），在修改本仓库或**基于本模板适配其他服务器**前，请严格遵守以下规范：

> **致谢与定位**：本项目界面**仿照 [ProjectSvenDivision](https://github.com/melon5595/ProjectSvenDivision) 的 SHD 战术 HUD 美术风格设计**，但网络协议、配置、上下文与源码完全独立，可与 `ProjectSvenDivision` 安全共存。

---

## 1. 动手前必读
1. 先阅读 [HANDOFF.md](./HANDOFF.md) — 了解全量模块结构、`\x01IN4|` 协议表、自适应布局机制、可直接复用的公共底座以及当前已知小瑕疵。
2. 再阅读 [README.md](./README.md) 与 [TODO.md](./TODO.md) — 了解当前已上线功能（`v2.6.0`，全 7/7 目录卡片）与路线图。

---

## 2. 不可违背的工程红线

### 2.1 与 `ProjectSvenDivision` 及他服插件的严格隔离
- **绝不触碰** `\x01SDIV|`、`.sdiv_hello`、`$i_sdiv_active` 或 `Home` 键（`VK_HOME` 在 `in4_input.cpp` 中被硬保护禁止绑定）。
- 始终保持独立 `ImGuiContext*`（静态链接 Dear ImGui、`io.IniFilename = nullptr`、`io.LogFilename = nullptr`），每次操作必须用 `ScopedImGuiContext` RAII 保护。
- **关闭态零干扰**：`!in4::IsPanelOpen()` 时 `RenderOverlayFrame()` 必须直接返回（零 OpenGL 绘制、零 ImGui 帧、零毛玻璃抓图）；`In4WndProc` 仅在打开态拦截鼠标/键盘，关闭态零每帧锁光标，所有 Win32 事件 100% 透传原链。
- **二开给其他服务器时**：建议采用以下两种隔离方式之一，避免覆盖原服默认图鉴：
  - 为目标服单独开仓库或分支（如 `adapt/<server-name>`）；
  - 或在 `HELLO` 握手中增加服标识（server tag），按服自动切换本地 `catalog/` Profile，并建议更换协议前缀（如 `\x01MYUI|`）、握手命令与 `$i_*` 命名空间。

### 2.2 Sven Co-op 5.26 / GoldSrc 引擎与安全红线
- **服务端永远是唯一权威**：客户端按钮只发精简命令（如 `.in4_cmd ...` 或 `say !xxx`），所有数值扣减、权限校验（如 `AdminLevel >= ADMIN_YES`）必须在服务端执行并**二次鉴权**；客户端显隐（如 `state.IsAdmin()`）仅用于 UX 展示。
- **服务端桥接零 `$s_*` `CustomKeyvalues`**：跨 AngelScript 插件通信一律使用 `$i_*` 整型枚举/位掩码或 `$f_*` 浮点值（Sven Co-op 5.26 写入 `$s_*` 字符串键值曾导致 `svends_i686` 段错误崩服）。
- **下行单包限制**：`NetworkMessages::TextMsg`（`HUD_PRINTCONSOLE`）单包 payload 严格 **`<= 168B`**（UTF-8 安全截断）；未激活桥接的玩家**零额外发包**；始终保留原版 `CTextMenu` 双轨回退。
- **不占 HUD 文字通道 1~4**：可视化面板仅在打开态渲染，绝不接管服务端 HUD 通道。
- **不主动操作本机 Steam 目录**：除非使用者明确要求，构建产物只输出到 `dist/`。
- **零敏感信息与纯 LF**：公开仓严禁提交服务器 IP、真实 SteamID、Token、个人本地路径或含密码配置；`.gitattributes` 强制纯 LF（`build.bat` 除外）。

### 2.3 统一 UI 与字体规范
- 所有面板必须复用 `shd_theme.h/.cpp`、`shd_blur.h/.cpp`、`shd_layout.h`：
  - 统一 `82% 宽 × 80% 高` 居中展开（兼容 16:9 / 16:10 / 4:3，`maxAspect = 1.88` 防 21:9 过度拉伸）。
  - 所有子面板左上角统一使用 `DrawShdPanelHeader(..., showBackBtn = true, ...)` 提供 `<- 返回目录`。
  - 所有面板底部统一调用 `DrawShdPanelFooter(...)`（`毛玻璃: 开/关` + `透明度` 自动贴死窗口右下角，禁止各页面自己手写浮动底栏）。
- **防中文变 `?`**：每当新增 `catalog/*.json` 字段或 UI 界面硬编码中文文案时，**必须同步把新增文本喂给 `plugin_main.cpp` 的 `LoadCjkFontLocked()` 字库构建器**。
- 避免使用 GoldSrc/微软雅黑缺字形的特殊符号（如 `★` 或彩色 Emoji）。

---

## 3. 基于本模板适配其他服务器的两种标准路径

### 路径 A：轻量指令菜单（零改服务端，最快）
适用于你只有目标服的指令清单、不想改动对方 `.as` 源码的场景：
1. 保留 `shd_*`、`in4_input.*`、`in4_config.*`、`imgui_scope.h` 零修改。
2. 修改 `src/ui_home.cpp`（目录卡片）、`src/ui_tools.cpp`（常用快捷指令按钮，发 `say !xxx`）和 `catalog/maps_v1.json`（从目标服 `mapvote.cfg` 生成）。
3. 无需部署服务端桥接插件，玩家装好 `In4Ui.dll` + 对应 JSON 即可按 `O` 键使用。

### 路径 B：完整实时可视化面板（像原版 `!buy` / `!wm` / `!xp` / `!farm`）
适用于目标服主愿意配合部署轻量桥接插件的场景：
1. 先向目标服主获取脱敏资料：`default_plugins.txt`、`scripts/plugins/*.as`、`mapvote.cfg`（**务必提醒剔除 `server.cfg`、`admins.txt`、`store/` 玩家存档和任何密钥/Token**）。
2. 设计精简静态图鉴 `catalog/<mod>_v1.json`（静态名称/描述/价格放本地 JSON，动态数值走协议 diff）。
3. 服务端实现或裁剪对应桥接插件（参考配套公开仓 [In4-SvenCoop-Addons](https://github.com/In4Th3KiRu/In4-SvenCoop-Addons) 中的 `plugins/In4Bridge.as`），用纯 `$i_*` 键值做只读快照轮询与命令接收。
4. 客户端按顺序同步修改：
   - `src/in4_state.h`（快照结构、枚举、ACK 码、版本号）
   - `src/catalog_loader.h/.cpp`（零依赖 JSON 解析）
   - `src/in4_net.h/.cpp`（下行解析、上行编码、Toast 文案）
   - `src/ui_<mod>.h/.cpp`（UI 页面，复用 `shd_theme`）
   - `src/ui_home.cpp`（挂载入口卡片）
   - `src/plugin_main.cpp`（加载 JSON、加入 `LoadCjkFontLocked`、`RenderOverlayFrame` 路由、`CanSafelyOpenPanel`、`Cmd_Status`）
   - `build.bat` & `CMakeLists.txt`（加入新源文件与 JSON 拷贝）
   - `tests/test_protocol.cpp`（补充解析、编码、边界与图鉴一致性单测）

---

## 4. 提交前必检清单
1. **跑通单测与构建**：
   - 运行 `build.bat`（自动执行 `in4_protocol_tests.exe`、编译静态 CRT `/MT` Win32 x86 `dist/In4Ui.dll`、清理 `.exp`/`.lib`、校验 `CreateInterface` 导出、拷贝全部 `catalog/*.json` 到 `dist/`）。
   - 若无 MSVC 环境，也可用 CMake 只跑纯 C++ 协议单测：
     ```bash
     cmake -S . -B build -DIN4_BUILD_TESTS=ON -DIN4_BUILD_PLUGIN=OFF
     cmake --build build
     ctest --test-dir build --output-on-failure
     ```
2. **新增 JSON 图鉴必须三处同步**：`catalog/*.json`、`build.bat`（`copy` 到 `dist\`）、`README.md` 与 `dist/安装手册.txt`（提醒玩家必须同版本打包）。
3. **跨模块改协议**：确认向后兼容或同步提升版本号；服务端同步修改后须在实服验证通过再对外发布。
4. **文档同步**：功能或版本变更时顺手更新 `README.md`、`HANDOFF.md` 与 `TODO.md`。
5. **发布检查**：扫描无 CRLF（`build.bat` 除外）、无敏感信息（IP / SteamID / 本地路径 / Token）。
