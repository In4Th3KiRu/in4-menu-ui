<div align="center">

# in4-menu-ui

**面向 Sven Co-op 5.26 的独立 MetaHookSv + Dear ImGui（OpenGL3）全服通用双模式 O 键图形菜单**

[![Version](https://img.shields.io/badge/version-v3.0.0--universal--beta-F5821F?style=flat-square)](https://github.com/In4Th3KiRu/in4-menu-ui/tree/feat/universal-menu)
[![Stable](https://img.shields.io/badge/stable%20(main)-v2.8.0-2ECC71?style=flat-square)](https://github.com/In4Th3KiRu/in4-menu-ui/tree/main)
[![Game](https://img.shields.io/badge/Sven%20Co--op-5.26-4BA5FF?style=flat-square)](#安装与使用)
[![License](https://img.shields.io/badge/license-MIT-888888?style=flat-square)](./LICENSE)

[通用四层架构](#通用四层架构) · [服主 3 步接入](#服主快速接入通用模式) · [玩家安装](#安装与使用) · [In4 深度模式](#in4-深度模式兼容-v280) · [界面预览](#界面预览) · [协议与安全](#协议与安全简述)

</div>

---

> **分支与版本说明**
> - 当前分支 **`feat/universal-menu`（`v3.0.0-universal-beta`）** 是**全服通用双模式预览版**：单份 `In4Ui.dll` 同时支持 **任意 Sven Co-op 5.26 服务器** 的声明式通用菜单与 **In4 深度面板**。
> - 主分支 **`main`（`v2.8.0`）** 仍保留为已实服验证的 **In4 服务器玩家稳定版**，待通用版完成全面实测后再合入 `main`。
> - **风格与隔离说明**：界面**仿照 [ProjectSvenDivision](https://github.com/melon5595/ProjectSvenDivision) 的 SHD 战术 HUD 美术风格设计**（SHD 橙细框 + 半透明毛玻璃），但未 fork 或修改其源码；网络协议、握手命令、配置文件、`ImGuiContext*` 与快捷键（默认 `O` 键，硬保护禁占 `Home`）**完全独立隔离**，强烈推荐与 **[ProjectSvenDivision](https://github.com/melon5595/ProjectSvenDivision)** 搭配使用！

---

## 通用四层架构

玩家**无需改任何代码**，服主也**无需重编 `In4Ui.dll` 或改动既有插件源码**，即可让任意 Sven Co-op 5.26 服务器拥有 SHD 毛玻璃风格的 `O` 键可视化菜单：

| 层级 | 名称 | 核心能力 |
|---|---|---|
| **第 1 层** | **声明式配置表与分片缓存** | `server/In4UniversalMenu.as` 读取 `in4_universal_menu.cfg`（`grid` / `list` / `maps` 布局，8 类控件：`cmd` / `confirm` / `toggle` / `input` / `nav` / `kpi` / `text` / `map`）；独立编译 **Public / Admin** 双份清单（管理员条目物理剔除）；Canonical TSV + Base64URL 分片（单包 `<= 168B`）+ FNV-1a 校验，缓存在 `in4_cache/*.umenu`（命中零重复流量） |
| **第 2 层** | **自动探测预设 + 离线扫描工具** | 通过 `g_PluginManager.GetPluginList()` 运行时探测已加载插件（`auto_presets = 1` 与 `require_plugin = ...`），自动为 `PlayerManagement`、`Teleport`、`Vox`、`RockTheVote`、`Goto`、`SaveLoad`、`RollTheDice`、`PersonalNightVision`、`KillSoundFX`、`BuyMenu`、`PlayerModels`、`AfkDetector` 生成入口；附带离线脚本 `tools/gen_universal_cfg.py` 一键扫描插件目录生成 `.cfg` 草稿 |
| **第 3 层** | **开放插件联动 SDK** | `server/In4UniversalEmit.as` 无状态 `#include` 库（`namespace In4UM`），第三方插件零 hooks / 零 `$s_*` / 零 HUD 通道占用即可推送 `{var}` 实时变量、切换 `toggle`、弹 Toast 或打开指定页面 |
| **第 4 层** | **原版 `ShowMenu` 视觉接管** | 可选将任意老插件弹出的 GoldSrc 原版 `1~0` 文字菜单转为 SHD 毛玻璃面板（默认开启，可经 `in4_ui_showmenu 0` 或顶栏开关关闭）；**战斗中弹窗保持纯 `[1-9/0]` 按键直选（零抢鼠标）**，仅紧跟 UI 点击 `2.5s` 内弹出的菜单才启用鼠标点选 |

### 双模式与核心安全底座

- **4 种运行态自动识别**：根据 `HELLO` 握手 `caps` 自动切换 `in4_deep`（In4 7/7 深度面板）、`universal`（声明式通用菜单）、`hybrid`（深度面板 + 通用扩展卡片）与 `standalone`（零 JSON 独立快捷菜单）。
- **运行时 BMP 动态补字库**：自动追踪服务端菜单、实时变量、`UMA` 提示、`ShowMenu` 文本与在线玩家名中的生僻汉字/日文/西里尔等字符，节流重建字体图集（上限 `8192` 防滥用，含韩文 `malgun.ttf` 可选合并）。
- **客户端命令安全白名单**：默认拒绝 `quit` / `exit` / `bind` / `unbind` / `exec` / `alias` / `connect` / `rcon` / `cl_*` / `gl_*` / `in4_ui_*` / `.sdiv_*` / `.in4_hello` 以及 `;` / `"` / `|` / 控制字符注入；仅放行 `say` / `say_team`、安全点命令、`act:<id>` 与零参基础动作（`kill` / `spectate` / `drop` / `medic` / `votemenu` 等）。危险静态命令直接在界面禁用并标注 **`[已拦截]`**。

---

## 服主快速接入（通用模式）

### 3 步部署服务端通用菜单

1. 将发布包中的 `server/In4UniversalMenu.as`（以及可选的 `server/In4UniversalEmit.as`）复制到：
   ```text
   svencoop/scripts/plugins/
   ```
2. 将 `server/in4_universal_menu.cfg` 复制到：
   ```text
   svencoop/scripts/plugins/cfg/in4_universal_menu.cfg
   ```
   > 想快速适配你服里已有的全部插件？先跑一遍离线扫描脚本生成草稿：
   > ```bash
   > python tools/gen_universal_cfg.py --svencoop "C:\...\svencoop" --out "in4_universal_menu.cfg" --server-id my_srv --server-name "My Server"
   > ```
3. 在 `svencoop/default_plugins.txt` 的 `"plugins"` 块中添加（**请勿与 `In4Bridge.as` 同服混载**）：
   ```text
   "plugin"
   {
       "name"   "In4UniversalMenu"
       "script" "In4UniversalMenu"
   }
   ```
   重启或换图生效；之后修改 `.cfg` 只需管理员在游戏内输入 **`!umenu reload`** 即可热重载并通知所有在线玩家。

### 第三方插件联动示例（第 3 层 `In4UniversalEmit.as`）

```angelscript
#include "In4UniversalEmit"

void OnBuySuccess(CBasePlayer@ p, int money)
{
    In4UM::SetVarInt(p, "gold", money);   // 更新菜单内 {gold} KPI 卡片
    In4UM::SetToggle(p, "nv_on", true);   // 更新 toggle 开关显示
    In4UM::Toast(p, 0, "购买成功！");     // 弹出底部提示（0=绿, 1=黄, 2=红）
}
```

更多配置语法与扩展方法见 [server/README.md](./server/README.md)。

---

## 安装与使用

前往本仓库 **[Releases](https://github.com/In4Th3KiRu/in4-menu-ui/releases)** 下载对应版本压缩包：

- **通用版（预览）**：`In4Ui_v3.0.0-universal-beta.zip`（Pre-release，含客户端 `client/`、服务端 `server/` 与扫描工具 `tools/`）
- **In4 服务器玩家稳定版**：保留 `v2.8.0` Release 下载包

### 玩家端安装

1. **通用模式（任意 Sven Co-op 5.26 服务器可用）**：
   - 只需将 **`In4Ui.dll`** 放入 `svencoop/metahook/plugins/`；
   - 可选：在同目录放置自定义 `universal_menu.cfg` 用于零插件服务器。
2. **In4 深度模式（连接部署了 `In4Bridge.as v6.2` 的服务器）**：
   - 将 **`In4Ui.dll`** 与全部 7 份 JSON（`shop_v1.json`、`ult_v1.json`、`aw_v1.json`、`wm_v1.json`、`xp_v1.json`、`maps_v1.json`、`farm_v1.json`）放入 `svencoop/metahook/plugins/`。
3. 编辑 **`svencoop/metahook/configs/plugins.lst`**，在末尾添加一行（**切勿把 `.json` 文件写进 `plugins.lst`**，也**不要同时启用两个不同版本的 `In4Ui*.dll`**）：
   ```text
   In4Ui.dll
   ```
4. 通过 MetaHookSv 启动游戏进服，按 **`O` 键**打开图形菜单即可。

### 常用按键与指令

| 操作 | 作用 |
|---|---|
| `O` / `Esc` | 打开图形主目录 / 关闭当前面板（硬保护不占 `Home`） |
| `!menu` / `/menu` | 通用模式下打开服务端声明式菜单 |
| `!umenu on / off / sync / reload` | 开关、重新同步通用菜单；管理员执行 `reload` 热重载配置 |
| `!buy` / `!ult` / `!aw` / `!wm` / `!fx` / `!record` / `!xp` | In4 深度模式下直达对应子面板（左上角可「`<- 返回目录`」） |
| `!xxx fallback` / `!in4 off` | 临时或持久切回经典文字菜单 |
| `in4_ui_key <键名>` | 客户端控制台修改热键（如 `F7`，禁止 `HOME`，自动保存至 `in4_ui.cfg`） |
| `in4_ui_showmenu <0\|1>` | 客户端控制台开关原版 `ShowMenu` SHD 视觉接管（默认 `1`） |
| `in4_ui_umenu_clear_cache` | 客户端控制台清空 `in4_cache/*.umenu` 本地缓存 |
| `in4_ui_status` | 客户端控制台查看运行模式、缓存命中、补字库统计、`ShowMenu` 与白名单拦截计数 |

---

## In4 深度模式（兼容 v2.8.0）

连接部署了 **`In4Bridge.as v6.2`** 及配套插件的服务器时，自动启用完整 **7/7 深度面板**（保留所有 v2.8.0 特性）：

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

## 目录结构

```text
in4-menu-ui/
├── CMakeLists.txt
├── build.bat                    # Windows x86 MSVC 一键编译脚本（静态 CRT /MT）
├── LICENSE                      # MIT License
├── server/                      # 通用模式服务端组件（任意 Sven Co-op 5.26 服可用）
│   ├── In4UniversalMenu.as      # 声明式菜单引擎 + 双清单 + 自动探测 + 分片下发
│   ├── In4UniversalEmit.as      # 第三方插件无状态 #include SDK
│   ├── in4_universal_menu.cfg   # 声明式菜单配置模板（UTF-8 / 纯 LF）
│   └── README.md                # 服主接入与扩展指南
├── tools/
│   └── gen_universal_cfg.py     # 离线扫描 default_plugins.txt + .as 生成 .cfg 草稿
├── catalog/                     # In4 深度模式 7 份静态图鉴 JSON
├── src/
│   ├── plugin_main.cpp          # MetaHookSv IPluginsV4 入口、双模式路由、动态补字库与 Hook
│   ├── imgui_scope.h            # 独立 ImGuiContext* RAII 作用域保护
│   ├── in4_config.h/.cpp        # 本地配置持久化 (in4_ui.cfg: blur/alpha/hotkey/showmenu_ui)
│   ├── in4_input.h/.cpp         # O 键与边沿鼠标/光标切换、ShowMenu 次级鼠标态、WndProc 透传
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
│   ├── ui_universal.h/.cpp      # 通用声明式面板渲染器（8 类控件 / 3 种布局）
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
- 一键编译：直接运行 **`build.bat`**（自动执行 `in4_protocol_tests.exe` 单测、编译静态 CRT `/MT` 版 `dist/In4Ui.dll`、清理 `.exp`/`.lib`、校验 `CreateInterface` 导出并拷贝全部 7 份 JSON 图鉴到 `dist/`）。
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
