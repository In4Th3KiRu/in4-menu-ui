# 开发路线图与待办清单（Roadmap）

> **当前版本**：**`v3.0.0`**（全服通用双模式正式版，已合入 `main` 并提供 `In4Ui_v3.0.0_Client.zip` / `In4Ui_v3.0.0_Server.zip` 双发布包）。
> 所有面板共用同一套 **`shd_blur` + SHD 橙半透明毛玻璃视觉规范**（仿 `ProjectSvenDivision`）、独立 **`\x01IN4|` 协议**、**服务端权威校验** 与 **客户端命令安全白名单**。

---

## 阶段 A — 公共底座与配置持久化（已完成）
- [x] **本地配置持久化 `in4_ui.cfg`**（独立文件，不碰 `ProjectSvenDivision`）：保存 `blurEnabled`、`glassAlpha`（默认 `0.60`）、自定义热键（禁 `Home`）、语言 `lang=zh|en` 与 `showmenu_ui`。
- [x] **抽取公共视觉模块 `src/shd_theme.h/.cpp`**：统一 SHD 橙/琥珀/绿/红配色、毛玻璃底板、统一顶栏对齐、**`<- 返回目录` 导航头**、底栏右下角控件（`中文 / EN` + 毛玻璃开关 + 透明度滑条）与 Toast。
- [x] **多面板路由与主目录骨架 `src/ui_home.h/.cpp`**：`PanelId` 枚举路由，按服务端能力自动切换 `In4Deep` 与 `Universal` 双模式。
- [x] **自适应分辨率与高分屏缩放 `src/shd_layout.h`**：16:9 / 16:10 / 4:3 / 21:9 统一 `82%×80%` 居中展开，字体按分辨率清晰烘焙。
- [x] **中文字库构建与动态补字库**：静态图鉴 + UI 文案自动烘焙，服务端动态推送文本由 `DynamicGlyphTracker`（上限 `8192`）自动补烘防 `?`。
- [x] **`build.bat` 自动化收尾**：`/DNDEBUG /MT` 静态 CRT 编译 Win32 x86 `dist\In4Ui.dll`、清理 `.exp`/`.lib`、校验 `CreateInterface` 导出、拷贝全部 7 份 JSON 到 `dist\`。

---

## 阶段 B — In4 深度模式 7/7 核心面板（已完成）
- [x] **黑山商店 `!buy`**（28 商品、分类/搜索、`$3000 all` / `$10000 full`、`!rebuy`、`!rtd`、赏金 8 折、真毛玻璃）
- [x] **武器大招 `!ult`**（`catalog/ult_v1.json` 28 武器 × 3 大招 = 84 项 + 单包 `ULT|` diff + 自动装备最高档）
- [x] **觉醒进度与设置 `!aw`**（`catalog/aw_v1.json` 28 武器 × 5 阶 + 冠名/阈值 + `AWH`/`AWX` 分片 diff + HUD/弹道/R 键模式 + 一键跳转 `!ult`）
- [x] **武器专精 `!wm` / `!fx` / `!record`**（`catalog/wm_v1.json` 18 组进度、19 项特效/档位/皮肤/反馈开关、战绩与 28 武器累计击杀）
- [x] **经验值与转生 `!xp`**（`catalog/xp_v1.json` 非线性进度、一键转生、血甲强化至 300、11 大转生技能、称号与光环）
- [x] **常用工具与玩法集合**（`!rtd`、`!sfx`、`!nv`、`!hpbar`、`!goto`、`!s`/`!p`、`!bhop`、`!event`、`!xp top` 一键直达）
- [x] **地图提名浏览器 `nom` & 经典 `rtv`**（`catalog/maps_v1.json` **506 张**可搜索地图池、独立战役分类动态换行，`rtv` 保持经典文字投票）
- [x] **管理员控制台 `!farm` / `!event` / `!cd` / `padm`（`v2.8.0` 完整 6 标签页）**：5 格 KPI、12 导演事件、`!cd` 控制组、15 开关、难度、50 词条、实时玩家数据编辑（等级/转生/经验/转生币/金币/红包/满血甲）+ 18 组专精 / 28 把觉醒 / 大招特效管理（双重 `AdminOK` 鉴权 + 危险操作 5 秒二次确认）
- [x] **此前列出的 3 项小修复**：`CanSafelyOpenPanel()` 不再强依赖 `catalog/*.json`、`shd_blur.cpp` 还原 `GL_READ_BUFFER`、`IPluginsV4::GetVersion()` 同步为 `v3.0.0-universal`

---

## 阶段 C — `v3.0.0` 全服通用双模式与国际化（已完成）
- [x] **通用声明式菜单引擎**：`server/In4UniversalMenu.as` + `in4_universal_menu.cfg` + `src/in4_umenu.h/.cpp` + `src/ui_universal.h/.cpp`（`Public / Admin` 双清单、FNV-1a 分片下发、`in4_cache/*.umenu` 缓存）
- [x] **4 层自适应插件生态**：`tools/gen_universal_cfg.py` 自动扫描与热门插件精选模板、`require_plugin`、大插件自动独立成页、`In4UniversalEmit.as` 无状态 SDK、`ShowMenu`（`nom`/`rtv` 等 `1~0` 菜单）SHD 毛玻璃接管
- [x] **交互与安全加固**：客户端命令安全白名单 `in4_cmd_guard`、管理员内容自动置底、行对齐网格 + UTF-8 截断与悬停气泡、`ShowMenu` 键鼠透传修复
- [x] **全量中英文一键切换（ZH / EN）**：底栏 `中文 / EN` + `in4_ui_lang` 持久化；通用模式（`中文;;English` 内联双语 + 词典 `in4_i18n`）与 In4 深度模式（全部 7 套面板 + 7 份 JSON 图鉴 572 条 + ACK/toast 词典 `in4_i18n_in4`）100% 英文覆盖 + 全量单测校验
- [x] **发布与文档收尾**：平铺 `In4Ui_v3.0.0_Client.zip` + `In4Ui_v3.0.0_Server.zip` 双包、`README.md` + `README_EN.md` + 24 张截图、`AGENTS.md` + `AGENTS_EN.md` AI Agent 一键部署规范

---

## 后续可选优化（待排期）
- [ ] `src/in4_net.cpp` 中 `HELLO` 解析若未来新增 `farmVer` 校验，可补齐 `f.size() >= 10` 字段与 `state.farmVerMismatch`。
- [ ] `src/ui_farm.cpp` 的 `50 词条开关` 页在 46–50 锁定时（显示 `[关娱乐]`），增加一行提示 + 一键开启「娱乐词条」快捷按钮。
- [ ] 补齐服务端 `In4Bridge.as` 与客户端全部 `catalog/*.json` 的跨仓契约单测与 1:1 索引对齐校验。
- [ ] 在 `README.md` / `README_EN.md` 按需补充 `ShowMenu` SHD 接管截图与安装目录示例截图。

---

## 红线与规范（始终遵守）
- 与 `ProjectSvenDivision` 严格隔离：禁碰 `\x01SDIV|` / `.sdiv_hello` / `$i_sdiv_active` / `Home` 键，独立 `ImGuiContext*`。
- 关闭态零每帧锁光标、全 Win32 事件透传原链；服务端严禁 `$s_*` `CustomKeyvalues`，单包 payload `<= 168B` UTF-8 安全截断。
- 实服验证通过后，再将服务端脱敏同步到公开插件仓，客户端发布包同步挂 GitHub Releases。
