# in4-menu-ui

面向 **Sven Co-op 5.26** 的独立 **MetaHookSv + Dear ImGui（OpenGL3）** 鼠标交互可视化菜单插件。

> **重要提示（双端配套必需）**：仅玩家侧本地安装 `in4-menu-ui` **无法正常使用**，**还需要服务端（服主）在服务器上同步装好 `in4-menu-ui` 配套的 `In4Bridge.as` v6 桥接与相关插件**（可从 [In4-SvenCoop-Addons](https://github.com/In4Th3KiRu/In4-SvenCoop-Addons) 获取）。

> **美术风格说明**：本项目图形界面**仿照 [ProjectSvenDivision](https://github.com/melon5595/ProjectSvenDivision) 的战术 HUD 美术风格设计**（SHD 橙细框、半透明毛玻璃模糊背景、锐利直角与底线分类页签），用于在保持视觉统一的同时，增强服务器玩家的交互式菜单体验。
>
> **完全独立实现**：未 fork 或修改 `ProjectSvenDivision` 源码；网络协议、握手指令、配置文件、`ImGuiContext*` 与快捷键均完全隔离，可与 `ProjectSvenDivision` 安全共存。
>
> **友情链接（强烈推荐）**：使用本图形化菜单强烈建议搭配 **[ProjectSvenDivision](https://github.com/melon5595/ProjectSvenDivision)**（全境封锁 2 风格战斗 HUD）一同使用，视觉统一、体验更佳！

---

## 核心特性（v2.6.0：全 7 大模块齐备 + 完整 4 页 `!farm` 管理员控制台）

- **统一 `O` 键图形化主目录（7/7 卡片全部上线）**
  - 按 `O` 键打开功能目录：**黑山商店 `!buy`**、**武器大招终端 `!ult`**、**觉醒进度与设置 `!aw`**、**武器专精与纪录 `!wm / !fx / !record`**、**经验值与转生 `!xp`**、**常用工具与玩法（含 371 张地图搜索提名）**，以及仅管理员可见的 **管理员控制台 `!farm / !event`**。
  - 所有子菜单左上角均提供 **`<- 返回目录`** 按钮，聊天框 `!buy` / `!ult` / `!aw` / `!wm` / `!fx` / `!record` / `!xp` 也可直达对应子面板。
  - 顶栏 **`桥接已连接 v6`** 右侧新增 **`切回原版菜单` / `启用图形菜单`** 一键开关，方便随时回退经典文字菜单。
  - **管理员控制台卡片**仅在服务端通过 `HELLO` 下发管理员权限位后显示（全部危险操作均由服务端二次鉴权 `AdminOK`）。
- **自适应分辨率与高分屏清晰缩放**
  - 面板统一按屏幕 **`82% 宽 × 80% 高`** 居中展开（兼容 **16:9 / 16:10 / 4:3**，带鱼屏 **21:9** 自动限宽防拉伸）。
  - 字号、卡片高度、间距与按钮宽度随分辨率等比缩放；启动时按分辨率自动以更高字号烘焙中文字库（上限 `28px`），2K / 2880×1800 / 4K 下依然锐利清晰。
- **统一 SHD 战术半透明玻璃风 + 底栏贴边 + 配置持久化**
  - OpenGL3 GLSL 四遍 1/4 分辨率背景毛玻璃模糊（关闭态零开销）+ 单层 `0.60` 暗灰玻璃底色。
  - 全部面板底栏 **`毛玻璃: 开/关` + `透明度`** 统一锁死窗口右下角，本地独立配置文件 `in4_ui.cfg` 自动记住设置与自定义热键（硬保护禁止占用 `Home`）。
  - 自动扫描全部 7 份本地 JSON 图鉴与 UI 文案动态构建紧凑中文字库，避免缺字变 `?`。
- **黑山商店（`!buy`）**：28 件商品（`shop_v1.json`）、分类/搜索、`$3000` 核心套装 / `$10000` 全图鉴满配、一键重买、免费 `!rtd`、赏金 8 折划线价与护甲上限显示。
- **武器大招终端（`!ult`）**：28 把武器 × 3 种大招 = **84 项**（`ult_v1.json`）、搜索、手持高亮、`1觉 / 3觉 / 5觉` 标识与 `自动装备最高档` 开关。
- **觉醒进度与设置（`!aw`）**：28 把武器五阶觉醒进度与冠名（`aw_v1.json`）、五觉收藏 X/28、HUD/弹道特效/R 键模式切换与一键跳转对应 `!ult`。
- **武器专精与纪录（`!wm / !fx / !record`）**：3 标签页（`wm_v1.json`）：18 组基础专精进度条、19 项个人特效/档位/外观皮肤/战斗反馈开关、最高战绩与 28 武器累计击杀。
- **经验值与转生（`!xp`）**：3 标签页（`xp_v1.json`）：非线性升级进度条/一键转生/血甲上限分开强化至 300、11 大转生技能开关（不含战术闪现）、称号与光环开关。
- **常用工具与地图提名**：`!rtd`、`!s`、`!p`、`!goto`、`!bhop`、`!nv`、`!sfx`、`!event`、`!hpbar`、`!xp top`、`!afk`、`unrtv` 一键直达；**`nom` 可搜索 506 张地图池浏览器**（`maps_v1.json`，含官方精选 / HL1 主线 / OF / BS / AoMDC / Decay / Echoes / FI / Poke646 / 社区扩展），顶栏支持 `rnom / unnom / listnom / rtv / unrtv / !afk`，保留经典文字 `rtv` 投票。
- **完整 6 标签页管理员控制台（`!farm / !event / !cd / 玩家与专精管理`）**：`farm_v1.json` + `In4Bridge.as` v6.2 + `LightFarm.as` 双重 `AdminOK` 鉴权：
  1. **总览与事件**：5 格实时状态 KPI（活怪/上限、实体占用、世界 BOSS 进度、混沌/血月、峰值帧/负载）、怪潮模式切换（暂停/低负载/标准/狂潮）、**全部 12 个导演事件**（8 项增益 + 4 项挑战：重力异常/断电惊魂/弹药泄漏/猎头蟹空袭）、**换图延迟保护 `!cd` 控制组**（状态/延长/取消/开关/延迟预设/二次确认立即换图）、两项清场按钮 5 秒二次确认。
  2. **玩法开关（15 项）**、**难度调整**、**50 词条开关**。
  3. **玩家数据管理**：选择在线玩家实时读取并编辑 **等级 / 转生次数 / 经验值 / 转生币 / 金币 / 全服发红包 / 满血满甲恢复 / 重置 XP（5 秒二次确认）**，即时写盘生效。
  4. **专精与觉醒管理**：实时显示并手动编辑 **18 组武器专精（`0~100`）**、**28 把武器觉醒阶段（`0~5 觉`）**，以及重置大招冷却、临时满级/免 CD 测试、全服停大招与暂停/恢复装饰特效。
- **严格隔离与服务端权威校验**
  - 独立协议前缀 `\x01IN4|`（绝不碰 `\x01SDIV|`）、独立握手 `.in4_hello`、独立默认热键 **`O` 键**、独立 `ImGuiContext*`（`IniFilename = nullptr`）。
  - 全部校验与执行由服务端负责；保留 `!xxx fallback` / `!in4 off` 经典回退。

<img width="2880" height="1800" alt="image" src="https://github.com/user-attachments/assets/47789ecc-79bb-40a2-a7df-ffc3a0eaae55" />
<img width="2880" height="1800" alt="image" src="https://github.com/user-attachments/assets/139c637a-a067-46ba-bee2-8ebf8ee9dce5" />
<img width="2880" height="1800" alt="image" src="https://github.com/user-attachments/assets/f06498f4-c767-4904-b0d1-eeb070898ae2" />
<img width="2880" height="1800" alt="image" src="https://github.com/user-attachments/assets/ec3300b1-ebd8-4876-86cd-7e6525d4e9cf" />
<img width="2880" height="1800" alt="image" src="https://github.com/user-attachments/assets/8b473c73-6331-46cd-9d91-13cd31c0b4fd" />
<img width="2880" height="1800" alt="image" src="https://github.com/user-attachments/assets/390c66d7-3ead-4e5f-9df3-95bd5d1fb828" />
<img width="2880" height="1800" alt="image" src="https://github.com/user-attachments/assets/dc6a4515-fc09-48f6-9bdf-f01e60c262be" />
<img width="2880" height="1800" alt="image" src="https://github.com/user-attachments/assets/75b55041-b597-4f29-852a-4e8dd934ddee" />

---

## 玩家安装方法

1. 从本仓库 **Releases** 下载最新版压缩包，解压得到以下 **8 个必装文件**（请确保来自同一版本）：
   - `In4Ui.dll`
   - `shop_v1.json`、`ult_v1.json`、`aw_v1.json`
   - `wm_v1.json`、`xp_v1.json`、`maps_v1.json`、`farm_v1.json`
2. 将上述 8 个文件复制到你的 Sven Co-op 客户端目录：
   ```text
   svencoop/metahook/plugins/
   ```
3. 打开 **`svencoop/metahook/configs/plugins.lst`**，确认末尾包含一行（勿重复填写同一插件，**不要把 `.json` 图鉴文件写进 `plugins.lst`**，否则启动会报 `Could not load "*.json.dll", Win32Error = 126`）：
   ```text
   In4Ui.dll
   ```
4. 通过 MetaHookSv 启动游戏进服即可。**注意：仅玩家侧本地安装 `in4-menu-ui` 无法正常使用，还需服主在服务端装好配套的 `In4Bridge.as` v6 桥接及 `BuyMenu.as`、`WeaponMastery.as`、`CombatFeedback.as`、`PlayerXP.as`、`LightFarm.as` 插件。**

### 常用按键与指令

| 操作 | 作用 |
|---|---|
| `O` / `Esc` | 打开统一图形化主目录或关闭面板（不抢 `Home`） |
| `!buy` / `!ult` / `!aw` / `!wm` / `!fx` / `!record` / `!xp` | 直达对应图形化子面板（左上角可「<- 返回目录」） |
| `!xxx fallback` | 临时强制回退经典文字菜单/信息 |
| `!in4 on / off / sync / status` | 开关、重新同步或查看图形 UI 桥接状态 |
| `in4_ui_key <键名>` | 控制台改热键（如 `F7`，禁止 `HOME`，自动保存至 `in4_ui.cfg`） |
| `in4_ui_status` | 客户端控制台查看图鉴、渲染后端、连接、管理员位与毛玻璃状态 |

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
│   ├── maps_v1.json             # 静态 506 张可提名地图池（与 mapvote.cfg 同步，含 HL1 主线等独立战役分类）
│   └── farm_v1.json             # 静态 15 玩法 / 7 难度 / 50 词条 / 12 导演事件图鉴
├── src/
│   ├── plugin_main.cpp          # MetaHookSv IPluginsV4 入口、Hook 与 GL3 帧渲染
│   ├── imgui_scope.h            # 独立 ImGuiContext* RAII 作用域保护
│   ├── in4_config.h/.cpp        # 本地配置持久化 (in4_ui.cfg)
│   ├── in4_input.h/.cpp         # O 键与边沿鼠标/光标切换、WndProc 透传
│   ├── in4_net.h/.cpp           # \x01IN4| v6 协议解析与 ASCII 命令编码
│   ├── in4_state.h              # 全模块状态快照、权限位与 Toast 状态
│   ├── catalog_loader.h/.cpp    # 零依赖 UTF-8 JSON 图鉴加载器
│   ├── shd_layout.h             # 跨比例自适应窗口与缩放倍率纯数学计算
│   ├── shd_blur.h/.cpp          # OpenGL3 GLSL 四遍 1/4 分辨率毛玻璃模糊
│   ├── shd_theme.h/.cpp         # 共享 SHD 玻璃主题、顶栏/返回目录与底栏贴边控件
│   ├── ui_home.h/.cpp           # 统一 O 键图形化主目录（7/7 卡片）
│   ├── ui_buy.h/.cpp            # !buy 黑山军火终端
│   ├── ui_ult.h/.cpp            # !ult 武器大招终端
│   ├── ui_aw.h/.cpp             # !aw 觉醒进度与设置
│   ├── ui_wm.h/.cpp             # !wm / !fx / !record 武器专精与战绩
│   ├── ui_xp.h/.cpp             # !xp 经验值与转生
│   ├── ui_tools.h/.cpp          # 常用工具与玩法快捷入口
│   ├── ui_maps.h/.cpp           # 可搜索 371 图提名浏览器
│   └── ui_farm.h/.cpp           # 完整 4 页管理员控制台 (!farm / !event)
└── tests/
    └── test_protocol.cpp        # 纯 C++17 协议、图鉴、配置与自适应布局单元测试
```

---

## 协议简述（`\x01IN4|` v6）

- 下行通道：`NetworkMessages::TextMsg`（`HUD_PRINTCONSOLE`），单包 payload `<= 168B`（UTF-8 安全截断），未激活者零发包。
  - `HELLO|<protoVer>|<shopVer>|<caps>|<ultVer>|<permFlags>|<awVer>|<wmVer>|<xpVer>|<farmVer>`（向后兼容 v1~v5）
  - `OPEN|<home|buy|ult|aw|wm|fx|rec|xp>` / `CLOSE|<*|...>`
  - `BUY|...`、`ULT|...`、`AWH|...` + 2×`AWX|...`、`WMH|...` / `WML|...` / `WMP|...` / `WMR|...` / `WMK|...`、`XP1|...` / `XP2|...`、`FM1|...` / `FM2|...`（管理员专用）
  - `ACK|<buy|ult|aw|wm|xp|farm>|...`
- 上行命令：
  - `.in4_hello <0|1> [clientVer]`
  - `.in4_cmd <buy|ult|aw|wm|xp|farm> ...`（`farm` 每次执行经服务端 `AdminOK` 双重校验）
  - `.in4_cmd sync <buy|ult|aw|wm|xp|farm|all>`

---

## 从源码构建（Windows x86）

### 依赖版本
- [Dear ImGui](https://github.com/ocornut/imgui) `v1.91.9b` → 放到 `third_party/imgui/`
- [MetaHookSv](https://github.com/MetaHookSv/MetaHookSv) `04029aa`（含子模块 `MetaHook` `e7ca5ca7`）→ 放到 `third_party/metahooksv/`
- Visual Studio Build Tools（MSVC x86 + Windows SDK）

### 编译
- 直接运行 `build.bat`（自动运行 `in4_protocol_tests.exe` 单测、编译 `/MT` 静态运行库 `dist/In4Ui.dll`、清理 `.exp`/`.lib`、校验 `CreateInterface` 导出并拷贝全部 `*.json` 图鉴）。
- 或使用 CMake：
  ```bash
  cmake -S . -B build -DIN4_BUILD_TESTS=ON -DIN4_BUILD_PLUGIN=OFF
  cmake --build build
  ctest --test-dir build --output-on-failure
  ```

---

## 二次适配与开发指南

想把本项目作为模板适配到你自己的 Sven Co-op 5.26 服务器（支持配合 AI Agent 自动完成）？请先阅读：
- [AGENTS.md](./AGENTS.md) — 工程红线、隔离规范、两种适配路径（零改服务端快捷面板 vs 完整实时可视化面板）与提交前检查清单
- [HANDOFF.md](./HANDOFF.md) — 全量模块职责表、`\x01IN4|` 协议速查、排障与已知待办

## 后续计划

详见 [TODO.md](./TODO.md)（下一阶段：可选 `娱乐词条` 一键解锁提示、`!money`/`!wm`/`!aw`/`!ult` 调试指令集成、断线/换图与并发压测）。

---

## 致谢

- **[ProjectSvenDivision](https://github.com/melon5595/ProjectSvenDivision)** — 本项目 UI 美术风格灵感来源（SHD 橙细框 + 半透明毛玻璃战术界面），强烈推荐搭配使用
- **[MetaHookSv](https://github.com/MetaHookSv/MetaHookSv)** — Sven Co-op / SvEngine 客户端插件框架
- **[Dear ImGui](https://github.com/ocornut/imgui)** — 轻量高效的即时模式 GUI 库

## 开源协议

本项目源码采用 [MIT License](./LICENSE)。
