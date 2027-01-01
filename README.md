<div align="center">

# in4-menu-ui

**面向 Sven Co-op 5.26 的独立 MetaHookSv + Dear ImGui（OpenGL3）鼠标交互可视化菜单插件**

[![Version](https://img.shields.io/badge/version-v3.0.0--universal-F5821F?style=flat-square)](https://github.com/In4Th3KiRu/in4-menu-ui/tree/feat/universal-menu)
[![Game](https://img.shields.io/badge/Sven%20Co--op-5.26-2ECC71?style=flat-square)](#安装与使用)
[![Backend](https://img.shields.io/badge/MetaHookSv-ImGui%20OpenGL3-4BA5FF?style=flat-square)](#从源码构建windows-x86)
[![License](https://img.shields.io/badge/license-MIT-888888?style=flat-square)](./LICENSE)

[界面预览](#界面预览) · [功能模块](#功能模块v280) · [安装与使用](#安装与使用) · [协议简述](#协议简述x01in4-v62) · [二次适配](#二次适配与开发指南)

</div>

---

> **双模式架构（v3.0.0 `feat/universal-menu`）**：
> - **通用模式（任意 Sven Co-op 5.26 服务器可用）**：仅放一个 `In4Ui.dll` 即可开箱使用内置快捷菜单（`rtv` / `nom` / `medic` / `drop` / `spectate` / `kill` 等）；服主只需部署 **`server/In4UniversalMenu.as` + `server/in4_universal_menu.cfg`**，即可向玩家自动同步自定义声明式 `O` 键菜单（分片下发 + 本地 FNV-1a 缓存 + 实时 `{map}/{players}` 变量 + 动态补字库 + 客户端命令安全白名单）。
> - **In4 深度模式（100% 向后兼容 v2.8.0）**：连接部署了 **`In4Bridge.as v6.2`** 及配套插件的服务器时自动切回完整 7/7 深度面板（黑山商店、大招、觉醒、专精、转生、地图池与 6 页管理员控制台）。
> - **风格与隔离说明**：界面**仿照 [ProjectSvenDivision](https://github.com/melon5595/ProjectSvenDivision) 的 SHD 战术 HUD 美术风格设计**（SHD 橙细框 + 半透明毛玻璃），但未 fork 或修改其源码；网络协议、握手命令、配置文件、`ImGuiContext*` 与快捷键（默认 `O` 键，硬保护禁占 `Home`）**完全独立隔离**，强烈推荐与 **[ProjectSvenDivision](https://github.com/melon5595/ProjectSvenDivision)** 搭配使用！

---

## 通用模式核心能力（`feat/universal-menu`）

| 能力 | 说明 |
|---|---|
| **双模式自动切换** | 根据 `HELLO` 握手 `caps` 自动识别：`In4Deep`（现有 7/7 深度面板）、`Universal`（声明式通用菜单）、`Hybrid`（深度面板 + 通用扩展卡片）与 `Standalone`（零 JSON 独立快捷菜单） |
| **声明式菜单引擎** | `server/In4UniversalMenu.as` 读取 `in4_universal_menu.cfg`（支持 `grid` / `list` / `maps` 布局及 `cmd` / `confirm` / `toggle` / `input` / `nav` / `kpi` / `text` / `map` 8 类控件），并独立编译 **Public / Admin** 双份清单（管理员条目物理剔除） |
| **分片下发与本地缓存** | Canonical TSV + Base64URL 分片（单包 `<= 168B`）+ 32 位 FNV-1a 校验；客户端按 `server_id` 缓存在 `in4_cache/*.umenu`（命中发 `.in4_ucmd hit`，零重复流量） |
| **动态补字库** | 运行时自动追踪服务端菜单、实时变量、`UMA` 提示与在线玩家名中的生僻汉字/日文/西里尔等 BMP 字符，节流重建 Dear ImGui 字体图集（防 `?` 缺字，上限 `8192` 防滥用） |
| **客户端命令安全白名单** | 默认拒绝 `quit` / `bind` / `exec` / `alias` / `connect` / `rcon` / `cl_*` / `in4_ui_*` / `.sdiv_*` / `.in4_hello` 以及 `;` / `"` / 控制字符注入；仅放行 `say` / `say_team`、安全点命令、`act:<id>` 与零参基础玩法指令 |
| **第 2 层：自动探测与扫描工具** | `In4UniversalMenu.as` 通过 `g_PluginManager.GetPluginList()` 自动识别已加载插件并生成对应快捷入口，支持 `auto_presets = 1` 与 `require_plugin = ...`；附带离线脚本 `tools/gen_universal_cfg.py` 一键扫描插件生成 `.cfg` 草稿 |
| **第 3 层：开放联动 SDK** | `server/In4UniversalEmit.as` 无状态 `#include` 库，任意第三方插件可零改 DLL 推送 `{var}` 实时变量、切换开关、弹 Toast 或打开指定页面 |
| **第 4 层：`ShowMenu` 视觉接管** | 可选将任意老插件弹出的 GoldSrc 原版文字菜单转为 SHD 毛玻璃面板（默认开启，可经 `in4_ui_showmenu 0` 或顶栏开关关闭）；仅紧跟 UI 点击 `2.5s` 内弹出的菜单启用鼠标点选，战斗中弹窗零抢鼠标 |

---

## 功能模块（v2.8.0）

按 **`O` 键**打开统一功能主目录（**7/7 卡片全部上线**），所有子面板左上角均提供 **`<- 返回目录`**，顶栏一键支持 **`切回原版菜单` / `启用图形菜单`**；管理员卡片仅在服务端下发权限位后显示，全部操作经服务端二次鉴权。

| 模块 | 入口指令 | 核心功能 |
|---|---|---|
| **黑山商店** | `!buy` | 28 件商品（`shop_v1.json`）、分类筛选与搜索、`$3000` 核心套装 / `$10000` 全图鉴满配、一键重买、免费 `!rtd`、赏金 8 折划线价与护甲上限显示 |
| **武器大招终端** | `!ult` | 28 把武器 × 3 种大招 = **84 项**（`ult_v1.json`）、搜索过滤、手持高亮、`1觉 / 3觉 / 5觉` 标识与 `自动装备最高档` 开关 |
| **觉醒进度与设置** | `!aw` | 28 把武器五阶觉醒进度与冠名（`aw_v1.json`）、五觉收藏 `X/28`、HUD / 弹道特效 / R 键模式切换，一键跳转对应 `!ult` |
| **武器专精与纪录** | `!wm` / `!fx` / `!record` | 3 标签页（`wm_v1.json`）：18 组基础专精进度条、19 项个人特效/档位/外观皮肤/战斗反馈开关、个人战绩纪录与 28 武器累计击杀 |
| **经验值与转生** | `!xp` | 3 标签页（`xp_v1.json`）：非线性升级进度条、一键转生、血甲上限分开强化至 `300`、11 大转生技能开关、称号与光环外观 |
| **常用工具与地图池** | `nom` / `!rtd` / `!afk` | 一键直达 `!rtd`、`!s`、`!p`、`!goto`、`!bhop`、`!nv`、`!sfx`、`!event`、`!hpbar`、`!xp top`、`!afk`、`unrtv`；内置 **506 张可搜索地图池**（动态换行战役分类：`官方精选` / `HL1 主线` / `OF` / `BS` / `AoMDC` / `Decay` / `Echoes` / `FI` / `Poke646` / `社区扩展`），保留经典文字 `rtv` |
| **管理员控制台** | `!farm` / `!event` / `!cd` | **仅管理员可见（6 标签页实时控制台）**，详情见下表 |

### 6 标签页管理员控制台亮点（`In4Bridge.as v6.2`）

| 标签页 | 主要能力 |
|---|---|
| **1. 总览与事件** | 5 格实时状态 KPI（活怪/上限、实体占用、世界 BOSS 进度、混沌/血月、峰值帧/负载）、怪潮模式切换（暂停/低负载/标准/狂潮）、**全部 12 项导演事件**（8 项增益 + 4 项挑战：重力异常 / 断电惊魂 / 弹药泄漏 / 猎头蟹空袭）、**换图延迟保护 `!cd` 控制组**（状态/延长/取消/开关/延迟预设/二次确认立即换图）、清场按钮 5 秒二次确认 |
| **2. 玩法开关 (15项)** | 15 项 `LightFarm` 核心开关实时回显与切换 |
| **3. 难度调整** | 动态难度总开关、恢复推荐、`80%~120%` 全局系数与 7 项细项开关 |
| **4. 50 词条开关** | 按基础/战斗/克制/死亡/神话/娱乐筛选与搜索（46~50 受「娱乐词条」总开关保护） |
| **5. 玩家数据管理** | 在线玩家选择条 + 实时 KPI 回显，支持编辑 **等级 / 转生次数 / 发放经验 / 转生币设值与增减 / 金币设值与增加 / 全服发红包 / 满血满甲恢复 / 重置 XP（5 秒二次确认）** |
| **6. 专精与觉醒管理** | 实时显示并手动编辑 **18 组武器专精（`0~100`）**、**28 把武器觉醒阶段（`0~5 觉`）**，支持重置冷却、临时满级/免 CD 测试、全服停大招与暂停/恢复装饰特效 |

### 视觉与工程特性

- **自适应缩放与高分屏清晰渲染**：所有面板统一按 **`82% 宽 × 80% 高`** 居中展开（兼容 `16:9` / `16:10` / `4:3`，带鱼屏 `21:9` 自动限宽防拉伸）；启动时自动扫描全部 7 份 JSON 与界面文案按分辨率烘焙中文字库（上限 `28px`），2K / 4K 清晰无 `?` 缺字。
- **SHD 毛玻璃与独立配置**：OpenGL3 GLSL 四遍 1/4 分辨率背景毛玻璃模糊（关闭态零开销）+ 统一贴右下角底栏（`毛玻璃: 开/关` + `透明度`）；独立 `in4_ui.cfg` 持久化保存偏好与自定义热键。
- **稳定可靠与双轨回退**：重连/换图自动重置观测会话并 1 秒自动重试同步；全部数值校验与写盘由服务端负责；随时可通过 `!xxx fallback` 或 `!in4 off` 回退经典文字菜单。

---

## 界面预览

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

## 安装与使用

### 玩家端安装（同版本 8 个文件缺一不可）

1. 前往本仓库 **[Releases](https://github.com/In4Th3KiRu/in4-menu-ui/releases)** 下载最新版压缩包，解压得到以下 **8 个必装文件**：
   - `In4Ui.dll`
   - `shop_v1.json`、`ult_v1.json`、`aw_v1.json`
   - `wm_v1.json`、`xp_v1.json`、`maps_v1.json`、`farm_v1.json`
2. 全部放入客户端目录：
   ```text
   svencoop/metahook/plugins/
   ```
3. 编辑 **`svencoop/metahook/configs/plugins.lst`**，在末尾添加一行（**切勿把 `.json` 文件写进 `plugins.lst`**，否则启动会报 `Could not load "*.json.dll", Win32Error = 126`）：
   ```text
   In4Ui.dll
   ```
4. 通过 MetaHookSv 启动游戏并连接已部署 **`In4Bridge.as v6.2`** 配套插件的服务器即可。

### 常用按键与指令

| 操作 | 作用 |
|---|---|
| `O` / `Esc` | 打开统一图形化主目录 / 关闭当前面板（硬保护不占 `Home`） |
| `!buy` / `!ult` / `!aw` / `!wm` / `!fx` / `!record` / `!xp` | 直达对应图形化子面板（左上角可「`<- 返回目录`」） |
| `!xxx fallback` | 临时强制回退经典文字菜单 |
| `!in4 on / off / sync / status` | 开关、重新同步或查看图形 UI 桥接状态 |
| `in4_ui_key <键名>` | 客户端控制台修改热键（如 `F7`，禁止 `HOME`，自动保存至 `in4_ui.cfg`） |
| `in4_ui_status` | 客户端控制台查看图鉴、渲染后端、连接、管理员位、目标同步状态与毛玻璃参数 |

---

## 目录结构

```text
in4-menu-ui/
├── CMakeLists.txt
├── build.bat                    # Windows x86 MSVC 一键编译脚本（静态 CRT /MT）
├── LICENSE                      # MIT License
├── catalog/
│   ├── shop_v1.json             # 静态 28 件商品图鉴（与 BuyMenu.as 1:1 对齐）
│   ├── ult_v1.json              # 静态 28 武器 × 3 大招图鉴（与 WeaponMastery.as 1:1 对齐）
│   ├── aw_v1.json               # 静态 28 武器五阶觉醒图鉴（与 WeaponMastery.as 1:1 对齐）
│   ├── wm_v1.json               # 静态 18 组专精与 19 项特效图鉴
│   ├── xp_v1.json               # 静态 11 转生技能与光环图鉴
│   ├── maps_v1.json             # 静态 506 张可提名地图池（含 HL1 主线等独立战役分类）
│   └── farm_v1.json             # 静态 15 玩法 / 7 难度 / 50 词条 / 12 导演事件图鉴
├── src/
│   ├── plugin_main.cpp          # MetaHookSv IPluginsV4 入口、Hook 与 GL3 帧渲染
│   ├── imgui_scope.h            # 独立 ImGuiContext* RAII 作用域保护
│   ├── in4_config.h/.cpp        # 本地配置持久化 (in4_ui.cfg)
│   ├── in4_input.h/.cpp         # O 键与边沿鼠标/光标切换、WndProc 透传
│   ├── in4_net.h/.cpp           # \x01IN4| v6.2 协议解析与 ASCII 命令编码
│   ├── in4_state.h              # 全模块状态快照、管理员目标快照与 Toast 状态
│   ├── catalog_loader.h/.cpp    # 零依赖 UTF-8 JSON 图鉴加载器
│   ├── shd_layout.h             # 跨比例自适应窗口与缩放倍率计算
│   ├── shd_blur.h/.cpp          # OpenGL3 GLSL 四遍 1/4 分辨率毛玻璃模糊
│   ├── shd_theme.h/.cpp         # 共享 SHD 玻璃主题、顶栏/返回目录与底栏贴边控件
│   ├── ui_home.h/.cpp           # 统一 O 键图形化主目录（7/7 卡片）
│   ├── ui_buy.h/.cpp            # !buy 黑山军火终端
│   ├── ui_ult.h/.cpp            # !ult 武器大招终端
│   ├── ui_aw.h/.cpp             # !aw 觉醒进度与设置
│   ├── ui_wm.h/.cpp             # !wm / !fx / !record 武器专精与战绩
│   ├── ui_xp.h/.cpp             # !xp 经验值与转生
│   ├── ui_tools.h/.cpp          # 常用工具与玩法快捷入口
│   ├── ui_maps.h/.cpp           # 可搜索 506 图提名浏览器
│   └── ui_farm.h/.cpp           # 6 页管理员控制台（含玩家数据与专精/觉醒实时编辑）
└── tests/
    └── test_protocol.cpp        # 纯 C++17 协议、图鉴、配置与自适应布局单元测试
```

---

## 协议简述（`\x01IN4|` v6.2）

- **下行通道**：`NetworkMessages::TextMsg`（`HUD_PRINTCONSOLE`），单包 payload `<= 168B`（UTF-8 安全截断），未激活玩家零额外发包。
  - `HELLO|<protoVer>|<shopVer>|<caps>|<ultVer>|<permFlags>|<awVer>|<wmVer>|<xpVer>|<farmVer>`（向后兼容 v1~v5）
  - `OPEN|<home|buy|ult|aw|wm|fx|rec|xp>` / `CLOSE|<*|...>`
  - `BUY|...`、`ULT|...`、`AWH|...` + 2×`AWX|...`、`WMH|...` / `WML|...` / `WMP|...` / `WMR|...` / `WMK|...`、`XP1|...` / `XP2|...`
  - **仅管理员下发**：`FM1|...` / `FM2|...`、`PLRS|...` / `PLR|...`、`ADM1|...` / `ADMW|...` / `ADMA|...`
  - `ACK|<buy|ult|aw|wm|xp|farm|padm>|...`
- **上行命令**：
  - `.in4_hello <0|1> [clientVer]`
  - `.in4_cmd <buy|ult|aw|wm|xp|farm|padm> ...`（`farm` / `padm` 每次执行均经服务端 `ADMIN_YES` 二次校验，实时编辑复用 `web_{pxp,buy,wm}_admin.txt` 队列）
  - `.in4_cmd sync <buy|ult|aw|wm|xp|farm|all>`
- **纯整型跨插件 IPC**：服务端严禁向实体写入 `$s_*` 字符串键值；通过 `$i_in4_active` 与 `$i_in4_inspect` 按需触发只读快照同步。

---

## 从源码构建（Windows x86）

### 依赖版本
- [Dear ImGui](https://github.com/ocornut/imgui) `v1.91.9b` → `third_party/imgui/`
- [MetaHookSv](https://github.com/MetaHookSv/MetaHookSv) `04029aa`（含子模块 `MetaHook` `e7ca5ca7`）→ `third_party/metahooksv/`
- Visual Studio Build Tools（MSVC x86 + Windows SDK）

### 编译与测试
- 一键编译：直接运行 **`build.bat`**（自动执行 `in4_protocol_tests.exe` 单测、编译静态 CRT `/MT` 版 `dist/In4Ui.dll`、清理 `.exp`/`.lib`、校验 `CreateInterface` 导出并拷贝全部 7 份 JSON 图鉴到 `dist/`）。
- 仅跑 C++ 协议单测（CMake）：
  ```bash
  cmake -S . -B build -DIN4_BUILD_TESTS=ON -DIN4_BUILD_PLUGIN=OFF
  cmake --build build
  ctest --test-dir build --output-on-failure
  ```

---

## 二次适配与开发指南

想把本项目作为模板适配到其他 Sven Co-op 5.26 服务器？请先阅读：
- [AGENTS.md](./AGENTS.md) — 工程红线、隔离规范、两种适配路径与提交前检查清单
- [HANDOFF.md](./HANDOFF.md) — 全量模块职责表、协议速查、排障与已知待办
- [TODO.md](./TODO.md) — 后续规划路线图

## 致谢

- **[ProjectSvenDivision](https://github.com/melon5595/ProjectSvenDivision)** — UI 美术风格灵感来源（SHD 橙细框 + 半透明毛玻璃战术界面），强烈推荐搭配使用
- **[MetaHookSv](https://github.com/MetaHookSv/MetaHookSv)** — Sven Co-op / SvEngine 客户端插件框架
- **[Dear ImGui](https://github.com/ocornut/imgui)** — 轻量高效的即时模式 GUI 库

## 开源协议

本项目源码采用 [MIT License](./LICENSE)。
