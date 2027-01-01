# HANDOFF.md — `in4-menu-ui` 架构交接与模板适配指南

> 最后更新：`2027-01-01` | 当前分支：**`main`（`v3.0.0` 正式版）**（双模式全服通用版：兼容既有 `v2.8.0` In4 深度面板 + `In4UniversalMenu.as` 声明式菜单引擎 + 分片缓存 + 动态补字库 + 命令安全白名单 + 全量中英双语切换）
> **必读前置**：一键部署或基于本仓库二开前，请先阅读 [AGENTS.md](./AGENTS.md)。

### `v3.0.0` 核心新增模块（已合入 `main`）

| 路径 | 职责 |
|---|---|
| `src/in4_cmd_guard.h/.cpp` | 客户端命令安全白名单（默认拒绝危险控制台命令与注入字符，保护 `.sdiv_*` 与 `.in4_hello`） |
| `src/in4_font.h/.cpp` | 运行时 BMP 动态补字库追踪器（防 `?` 缺字，节流重建图集，上限 `8192`） |
| `src/in4_i18n.h/.cpp` | 通用菜单客户端英文翻译器（支持 `中文;;English` 内联双语 + 预置词典 + 动态模板 + 标题清理） |
| `src/in4_i18n_in4.h/.cpp` | In4 深度模式全量英文词典（覆盖全部 7 份 JSON 图鉴 572 条 + `in4_net.cpp` ACK/toast，共 644 条） |
| `src/in4_umenu.h/.cpp` | 通用声明式菜单数据模型、FNV-1a / Base64URL、TSV 清单与 INI 配置解析、分片重组、`in4_cache/*.umenu` 磁盘缓存、变量展开 |
| `src/ui_universal.h/.cpp` | 通用声明式 UI 渲染器（8 类控件、3 种布局、行对齐网格、文本截断气泡、管理员置底、同步进度条、二次确认、白名单徽标） |
| `server/In4UniversalMenu.as` | 任意 Sven Co-op 5.26 服务器通用服务端引擎（Public/Admin 双清单、自动 `mapvote` 加载、`g_PluginManager.GetPluginList()` 自动探测预设、`require_plugin`、实时 `UMV` 变量、热重载） |
| `server/In4UniversalEmit.as` | 第三方插件无状态 `#include` SDK（`In4UM::SetVar/SetToggle/Toast/OpenPage`） |
| `server/in4_universal_menu.cfg` | 通用菜单声明式配置模板（UTF-8 / 纯 LF） |
| `server/README.md` | 第三方服主 3 步部署、自动探测与 SDK 扩展指南 |
| `tools/gen_universal_cfg.py` | 离线扫描 `default_plugins.txt` + `.as` 自动生成 `.cfg` 草稿工具（含常见热门插件预设模板） |
| `src/in4_showmenu.h/.cpp` | GoldSrc `ShowMenu` 二进制/分片/颜色码解析器与 `menuselect` 编码 |
| `src/ui_showmenu.h/.cpp` | 可选 `ShowMenu` SHD 毛玻璃面板（战斗中弹窗零抢鼠标，UI 触发 `2.5s` 内可点选） |
| `README_EN.md` / `docs/screenshots/` | 中英文双语 README 与全套 24 张 `1920x1200` JPEG 界面预览图 |

- **发布包拆分**：`dist/In4Ui_v3.0.0_Client.zip`（玩家端）与 `dist/In4Ui_v3.0.0_Server.zip`（服主端）；保留 `v2.8.0` Tag 不动。
- **新增控制台命令**：`in4_ui_umenu_clear_cache`（清空 `in4_cache/*.umenu`）、`in4_ui_lang zh|en`（持久化界面语言）。
- **已修复**：`shd_blur.cpp` 还原 `GL_READ_BUFFER`、`plugin_main.cpp` `CanSafelyOpenPanel()` 不再强依赖 `catalog/*.json`、`HUD_VidInit()` 跨服重置会话并保留 `userOptedOut`、`GetVersion()` 同步为 `v3.0.0-universal`、`/DNDEBUG` Release 构建与 `ShowMenu` 输入透传保护。

---

## 1. 项目概览与依赖

- **仓库**：`https://github.com/In4Th3KiRu/in4-menu-ui`（MIT License）
- **配套服务端参考插件**：`https://github.com/In4Th3KiRu/In4-SvenCoop-Addons`（`plugins/In4Bridge.as` v6 + 联动示例；**仅玩家本地安装客户端无法正常使用，服主必须在服务端同步部署桥接与配套插件**）
- **美术风格来源**：[ProjectSvenDivision](https://github.com/melon5595/ProjectSvenDivision)（SHD 橙细框 + 半透明毛玻璃；代码与协议完全独立）
- **编译环境（Windows x86）**：
  - MSVC Build Tools（x86 + Windows SDK，`build.bat` 默认查找 VS 18 BuildTools 路径，其他版本改第 5 行 `VCVARS` 即可）
  - 静态链接 CRT（`/MT`），避免玩家缺 VC++ 运行库弹窗
  - 第三方依赖（放入 `third_party/`，不入库）：
    - [Dear ImGui](https://github.com/ocornut/imgui) `v1.91.9b` → `third_party/imgui/`
    - [MetaHookSv](https://github.com/MetaHookSv/MetaHookSv) `04029aa`（含子模块 `MetaHook` `e7ca5ca7`）→ `third_party/metahooksv/`

---

## 2. 模块清单：哪些可直接复用，哪些按服替换

| 路径 | 职责 | 适配其他服时 |
|---|---|---|
| `src/imgui_scope.h` | `ImGuiContext*` RAII 切换保护 | **直接复用**（零修改） |
| `src/in4_input.h/.cpp` | `O` 键触发、边沿光标/SDL2 相对鼠标切换、`WndProc` 透传 | **直接复用**（硬保护禁 `Home`） |
| `src/in4_config.h/.cpp` | `in4_ui.cfg` 持久化（毛玻璃开关、透明度、热键） | **直接复用** |
| `src/shd_blur.h/.cpp` | OpenGL3 GLSL 四遍 1/4 分辨率背景毛玻璃模糊 | **直接复用** |
| `src/shd_layout.h` | `82%×80%` 自适应窗口、`maxAspect=1.88`、`UiScale` 数学计算 | **直接复用** |
| `src/shd_theme.h/.cpp` | SHD 玻璃主题、顶栏/返回目录、底栏贴右下角控件 | **直接复用** |
| `src/plugin_main.cpp` | MetaHookSv `IPluginsV4` 入口、Hook、CJK 字库烘焙、面板路由 | **按需改路由与字库扫描** |
| `src/in4_state.h` | 协议前缀、版本号、各模块快照与 `AppState` | **按服替换/精简** |
| `src/in4_net.h/.cpp` | `\x01IN4|` 严格解析、UTF-8 截断、`.in4_cmd` 编码、Toast | **按服替换/精简** |
| `src/catalog_loader.h/.cpp` | 零依赖 UTF-8 JSON 图鉴加载器 | **按 JSON 结构增改** |
| `src/ui_home.h/.cpp` | `O` 键统一功能目录（含「切回原版菜单」一键开关） | **按服改卡片清单** |
| `src/ui_buy.h/.cpp` | `!buy` 黑山商店（28 商品、分类/搜索、套装、重买、8 折） | 按服替换或移除 |
| `src/ui_ult.h/.cpp` | `!ult` 28 武器 × 3 大招终端 | 按服替换或移除 |
| `src/ui_aw.h/.cpp` | `!aw` 28 武器五阶觉醒进度与设置 | 按服替换或移除 |
| `src/ui_wm.h/.cpp` | `!wm` / `!fx` / `!record` 3 页专精/特效/战绩 | 按服替换或移除 |
| `src/ui_xp.h/.cpp` | `!xp` 3 页等级转生/技能/光环 | 按服替换或移除 |
| `src/ui_tools.h/.cpp` | 常用快捷指令面板（纯发 `say !xxx`，动态显示地图总数，含 `!afk` / `unrtv`，零服务端依赖） | **改按钮即可秒适配** |
| `src/ui_maps.h/.cpp` | 可搜索地图提名浏览器（506 图、`HL1 主线` 等独立战役分类、`nom` / `rnom` / `unnom` / `unrtv` / `!afk` / 经典 `rtv`） | **换 `maps_v1.json` 即可复用** |
| `src/ui_farm.h/.cpp` | 6 页管理员控制台（5 KPI、12 导演事件、`!cd` 控制组、15 开关、难度、50 词条、实时玩家数据编辑 + 18 组专精 / 28 把觉醒 / 大招特效管理） | 按服替换或移除 |
| `catalog/*.json` | 7 份静态图鉴：`shop` / `ult` / `aw` / `wm` / `xp` / `maps` / `farm` | **按服替换（必须与 `dist/` 同版本）** |
| `tests/test_protocol.cpp` | 纯 C++17 协议、图鉴、配置与布局单测 | **随协议/图鉴同步更新** |

---

## 3. `\x01IN4|` 双模式协议规范（客户端 `v3.0.0` / `In4Bridge.as v6.2` + `In4UniversalMenu.as`）

### 3.1 传输约定
- **通道**：`NetworkMessages::TextMsg`（`HUD_PRINTCONSOLE = 2`），前缀固定 5 字节 `"\x01IN4|"`。非此前缀消息必须原样透传原钩子链，绝不吞包。
- **包长上限**：单包 payload `<= 168B`（UTF-8 安全截断），纯 ASCII 数字/标志位为主。
- **按需发包**：玩家未激活 `.in4_hello 1`（或点了顶栏「切回原版菜单」）时不发任何数据包。
- **网络组网无关**：全部走 GoldSrc 自身连接，**Tailscale / EasyTier / 公网 / 局域网均完全兼容，无需额外端口**。

### 3.2 下行消息（Server → Client）
| 类型 | 格式 | 说明 |
|---|---|---|
| `HELLO` | `HELLO\|proto\|shopVer\|caps[\|ultVer[\|permFlags[\|awVer[\|wmVer[\|xpVer[\|farmVer]]]]]]` | 握手与能力协商（向后兼容 v1~v5；`permFlags bit0 = admin`；`in4_net.cpp` 当前严格校验到 `f[8]` 即 `xpVer`，`farmVer` 可作为可选尾部扩展） |
| `OPEN` / `CLOSE` | `OPEN\|<home\|buy\|ult\|aw\|wm\|fx\|rec\|xp>`、`CLOSE\|<scope\|*>` | 聊天输入指令时服务端主动拉起/关闭对应图形面板 |
| `BUY` | `BUY\|seq\|money\|flags\|maxAp\|lastIdx` | 商店快照（`flags`: `bit0=bounty`, `bit1=alive`, `bit2=hasLast`） |
| `ULT` | `ULT\|seq\|curGun\|flags\|28-char lims\|28-char picks` | 28 武器大招状态压缩单包（约 74B） |
| `AWH` / `AWX` | `AWH\|seq\|curGun\|coll\|flags\|28-char ranks` + 2× `AWX\|seq\|0\|1\|14 ints` | 觉醒主包 + 两片点数分包 |
| `WMH` / `WML` / `WMP` / `WMR` / `WMK` | 头部 / 18 级 / 18 进度 / 战绩 / 28 武器击杀 | 武器专精、特效与纪录分片 |
| `XP1` / `XP2` | 等级/转生/经验/技能掩码/血甲档位/外观 | 经验值与转生快照 |
| `FM1` / `FM2` | 怪潮模式/开关位掩码/难度/50 词条禁用位/KPI/实体数 | **仅 `AdminOK` 管理员下发** |
| `PLRS` / `PLR` | `PLRS\|seq` + `PLR\|slot\|name` 在线玩家列表 | **仅 `AdminOK` 管理员下发**（供「玩家数据管理 / 专精与觉醒管理」选择目标） |
| `ADM1` / `ADMW` / `ADMA` | 目标玩家等级/转生/币/金币/血甲档位、18 组专精与 28 把觉醒快照 | **仅 `AdminOK` 管理员下发**（`padm inspect` 实时回显） |
| `UMH` / `UMC` / `UMEND` | `UMH\|srvId\|hash\|bytes\|chunks\|ver\|flags`、`UMC\|hash\|idx\|b64`、`UMEND\|hash` | 通用菜单分片清单传输与 `in4_cache/*.umenu` 校验 |
| `UMV` / `UMVCLR` / `UMA` / `UMOPEN` | `UMV\|key\|val`、`UMVCLR`、`UMA\|seq\|lvl\|text`、`UMOPEN\|pageId` | 通用菜单实时 KPI 变量、Toast 提示与打开指定页面 |
| `ACK` | `ACK\|<buy\|ult\|aw\|wm\|xp\|farm\|padm>\|seq\|code[\|val...]` | 操作确认与底栏 Toast 提示 |

### 3.3 上行命令（Client → Server）
| 命令 | 说明 |
|---|---|
| `.in4_hello <0\|1> [clientVer]` | 开启或关闭桥接（服务端按 SteamID 持久化偏好） |
| `.in4_cmd buy <1..28\|98\|99> [clientSeq]` | 购买商品 / `98` 重买 / `99` 免费 `!rtd` |
| `.in4_cmd ult <0..27> <0\|1\|2\|9>` | 切换大招槽位 / `9` 切换自动装备最高档 |
| `.in4_cmd aw <1\|2\|3> <arg>` | `1=HUD开关`, `2=弹道特效`, `3=R键模式(1..3)` |
| `.in4_cmd wm <action> <arg>` | 专精面板 / 特效档位 / 皮肤 / 反馈开关 |
| `.in4_cmd xp <action> <arg>` | 转生 / 血甲强化 / 11 技能 / 外观开关 |
| `.in4_cmd farm <1..9> [arg]` | 怪潮管理（**服务端 `In4Bridge` 与 `LightFarm` 双重校验 `AdminOK`**） |
| `.in4_cmd padm <op> <slot> [...]` | 实时玩家管理（`inspect` / `xp_set` / `xp_add` / `coin_set` / `coin_add` / `xp_reset` / `money_set` / `money_add` / `wm_set` / `aw_set` / `ult_op` / `heal`，**服务端双重校验 `AdminOK`**） |
| `.in4_cmd sync <scope\|all>` | 打开面板边沿主动拉取全量最新状态 |
| `.in4_ucmd hit\|pull\|act\|sync [...]` | 通用菜单缓存命中确认、缺片补拉、动作触发（`act:<id>`）与重新同步 |

---

## 4. 新服务器适配速查（给人类 & AI Agent）

### 4.1 推荐路径：零编译通用模式（`v3.0.0`，适用于任意 Sven Co-op 5.26 服务器）
无需修改或重编 `In4Ui.dll`，直接按 [AGENTS.md](./AGENTS.md)（或 [AGENTS_EN.md](./AGENTS_EN.md)）工作流 B/C 执行：
1. 复制 `server/In4UniversalMenu.as`（及可选 `In4UniversalEmit.as`）至 `svencoop/scripts/plugins/`。
2. 只读扫描服主目录运行 `python tools/gen_universal_cfg.py` 生成 `scripts/plugins/cfg/in4_universal_menu.cfg`（支持 `require_plugin` 与 `中文;;English` 双语语法）。
3. 在 `default_plugins.txt` 注册 `In4UniversalMenu`，换图生效；后续新增插件只需合并 `.cfg` 并执行 `!umenu reload`。
> **安全提醒**：扫描前务必排除 `server.cfg`、`admins.txt`、`store/` 玩家存档和任何 Token/密码。

### 4.2 进阶路径：定制 C++ 深度可视化面板（仅需像 `!buy`/`!wm`/`!xp`/`!farm` 那样的专属面板时）
1. 向目标服主获取脱敏资料（`default_plugins.txt`、自定义 `.as` 源码、`mapvote.cfg`）。
2. 参考 `In4Bridge.as v6.2` 与 `src/ui_buy.*` 编写纯 `$i_*` 整型快照桥接 + 本地 `catalog/<mod>_v1.json` 图鉴。
3. 同步更新 `src/in4_i18n_in4.cpp`、`tests/test_protocol.cpp` → 跑 `build.bat` → 交付平铺版 `In4Ui.dll` + 全部 `*_v1.json`。

### 4.3 常见排障
- **插件未加载 / 闪退**：检查 `svencoop/metahook/plugins/in4_ui_boot.log`（记录 GL 版本、视口缩放、每份 JSON 是否找到、ImGui GL3 是否就绪）；确认 `plugins.lst` 中**没有重复行**，且不要放旧版残留 `.dll`。
- **菜单打不开 / 按 `O` 没反应**：在客户端控制台执行 `in4_ui_status` 查看 `shop/ult/...`、`imgui`、`conn`、`caps`、`admin`、`key`、`blur`、`alpha`。
- **中文显示为 `?`**：检查新增文案是否已加入 `plugin_main.cpp` 的 `LoadCjkFontLocked()` 并重新编译。
- **游戏热替换后画面偶发异常残留框**：重启游戏客户端即可清掉瞬态 GL/HUD 状态。

---

## 5. 已知小瑕疵与后续待办

- [x] `plugin_main.cpp` 中 `CanSafelyOpenPanel()` / `RenderOverlayFrame()` 不再强依赖 `catalog/*.json`。
- [x] `shd_blur.cpp` 中 `glReadBuffer(GL_BACK)` 调用前已保存/还原旧 `GL_READ_BUFFER`。
- [x] `src/plugin_main.cpp` 的 `IPluginsV4::GetVersion()` 字符串已同步为 `v3.0.0-universal`。
- [ ] `src/in4_net.cpp` 中 `HELLO` 解析若未来新增 `farmVer` 校验，可补齐 `f.size() >= 10` 字段与 `state.farmVerMismatch`。
- [ ] `src/ui_farm.cpp` 的 `50 词条开关` 页在 46–50 锁定时（显示 `[关娱乐]`），可增加一行提示 + 一键开启「娱乐词条」快捷按钮。
- [ ] 后续可考虑在 `README.md` / `README_EN.md` 补充 `ShowMenu` SHD 接管截图与安装目录截图。
- [ ] 更多路线图详见 [TODO.md](./TODO.md)。
