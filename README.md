# in4-menu-ui

面向 **Sven Co-op 5.26** 的独立 **MetaHookSv + Dear ImGui（OpenGL3）** 鼠标交互可视化菜单插件。

> **美术风格说明**：本项目图形界面**仿照 ProjectSvenDivision 的战术 HUD 美术风格设计**（SHD 橙细框、半透明毛玻璃模糊背景、锐利直角与底线分类页签），用于在保持视觉统一的同时，增强服务器玩家的交互式菜单体验。
>
> **完全独立实现**：未 fork 或修改 `ProjectSvenDivision` 源码；网络协议、握手指令、配置文件、`ImGuiContext*` 与快捷键均完全隔离，可与 `ProjectSvenDivision` 安全共存。

---

## 核心特性（v2.1.0：统一主目录 + `!buy` + `!ult` + `!aw`）

- **统一 `O` 键图形化主目录**
  - 按 `O` 键打开功能目录（已接入 **黑山商店 `!buy`**、**武器大招终端 `!ult`**、**觉醒进度与设置 `!aw`**，并预留武器专精 / 经验转生 / 常用工具与管理员命令卡片）。
  - 所有子菜单左上角均提供 **`<- 返回目录`** 按钮，聊天框 `!buy` / `!ult` / `!aw` 也可直达对应子面板。
  - **管理员命令卡片**仅在服务端通过 `HELLO` 下发管理员权限位后显示（所有危险操作均由服务端二次鉴权）。
- **自适应分辨率与高分屏清晰缩放**
  - 面板统一按屏幕 **`82% 宽 × 80% 高`** 居中展开（兼容 **16:9 / 16:10 / 4:3**，带鱼屏 **21:9** 自动限宽防拉伸）。
  - 字号、卡片高度、间距与按钮宽度随分辨率等比缩放；启动时按分辨率自动以更高字号烘焙中文字库（上限 `28px`），2K / 2880×1800 / 4K 下依然锐利清晰。
- **统一 SHD 战术半透明玻璃风 + 配置持久化**
  - OpenGL3 GLSL 四遍 1/4 分辨率背景毛玻璃模糊（关闭态零开销）+ 单层 `0.60` 暗灰玻璃底色。
  - 本地独立配置文件 `in4_ui.cfg` 自动记住 `毛玻璃: 开/关`、`透明度`（`0.35 ~ 0.90`）与自定义热键（硬保护禁止占用 `Home`）。
  - 自动扫描 `shop_v1.json`、`ult_v1.json`、`aw_v1.json` 与全部 UI 文案动态构建紧凑中文字库，避免缺字变 `?`。
- **黑山商店（`!buy`）**
  - 28 件商品静态图鉴（`shop_v1.json`），支持分类筛选与搜索、`$3000` 核心套装 / `$10000` 全图鉴满配、一键重买、免费 `!rtd`、赏金猎人 8 折划线价与护甲上限显示。
- **武器大招终端（`!ult`）**
  - 28 把武器 × 3 种大招 = **84 项**静态图鉴（`ult_v1.json`），支持搜索、手持武器自动定位与绿色高亮、`1觉 / 3觉 / 5觉` 清晰标识、一键切换与 `自动装备最高档` 开关。
- **觉醒进度与设置（`!aw`）**
  - 28 把武器五阶觉醒进度与冠名称号图鉴（`aw_v1.json`），显示 **五觉收藏 X/28**、冠名 `+N`、筛选（全部 / 已觉醒 / 五觉）与 5 阶里程碑卡片。
  - 支持直接切换 **觉醒面板 HUD 开/关**、**个人弹道特效 开/关**、**大招触发模式（单击R / 双击R / 长按R）**，并可一键跳转到对应武器的 `!ult` 大招终端。
- **严格隔离与服务端权威校验**
  - 独立协议前缀 `\x01IN4|`（绝不碰 `\x01SDIV|`）、独立握手 `.in4_hello`、独立默认热键 **`O` 键**、独立 `ImGuiContext*`（`IniFilename = nullptr`）。
  - 全部校验与执行由服务端负责；保留 `!buy fallback` / `!ult fallback` / `!aw fallback` / `!in4 off` 经典回退。

<img width="2880" height="1800" alt="image" src="https://github.com/user-attachments/assets/65461c1b-d93f-4d51-857c-b3ecce57148c" />
<img width="2880" height="1800" alt="image" src="https://github.com/user-attachments/assets/3891311d-b7c0-405b-a558-0e43154da53a" />
<img width="2880" height="1800" alt="image" src="https://github.com/user-attachments/assets/85727a37-8719-4bad-90d5-d282019f8126" />

---

## 玩家安装方法

1. 从本仓库 **Releases** 下载最新版压缩包，解压得到以下 **4 个必装文件**（请确保来自同一版本）：
   - `In4Ui.dll`
   - `shop_v1.json`
   - `ult_v1.json`（v2.0 新增）
   - `aw_v1.json`（v2.1 新增）
2. 将上述 4 个文件复制到你的 Sven Co-op 客户端目录：
   ```text
   svencoop/metahook/plugins/
   ```
3. 打开 **`svencoop/metahook/configs/plugins.lst`**，确认末尾包含一行（勿重复填写同一插件）：
   ```text
   In4Ui.dll
   ```
4. 通过 MetaHookSv 启动游戏进服即可（需服务端加载配套的 `In4Bridge.as` v3、`BuyMenu.as` 与 `WeaponMastery.as`）。

### 常用按键与指令

| 操作 | 作用 |
|---|---|
| `O` / `Esc` | 打开统一图形化主目录或关闭面板（不抢 `Home`） |
| `!buy` / `!ult` / `!aw` | 直达对应图形化子面板（左上角可「<- 返回目录」） |
| `!buy / !ult / !aw fallback` | 临时强制回退经典文字菜单/信息 |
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
│   └── aw_v1.json               # 静态 28 武器五阶觉醒图鉴（与 WeaponMastery.as 1:1 对齐）
├── src/
│   ├── plugin_main.cpp          # MetaHookSv IPluginsV4 入口、Hook 与 GL3 帧渲染
│   ├── imgui_scope.h            # 独立 ImGuiContext* RAII 作用域保护
│   ├── in4_config.h/.cpp        # 本地配置持久化 (in4_ui.cfg)
│   ├── in4_input.h/.cpp         # O 键与边沿鼠标/光标切换、WndProc 透传
│   ├── in4_net.h/.cpp           # \x01IN4| v3 协议解析与 ASCII 命令编码
│   ├── in4_state.h              # 会话、商店/大招/觉醒快照、权限位与 Toast 状态
│   ├── catalog_loader.h/.cpp    # 零依赖 UTF-8 JSON 图鉴加载器
│   ├── shd_layout.h             # 跨比例自适应窗口与缩放倍率纯数学计算
│   ├── shd_blur.h/.cpp          # OpenGL3 GLSL 四遍 1/4 分辨率毛玻璃模糊
│   ├── shd_theme.h/.cpp         # 共享 SHD 玻璃主题、顶栏/返回目录与底栏控件
│   ├── ui_home.h/.cpp           # 统一 O 键图形化主目录
│   ├── ui_buy.h/.cpp            # !buy 黑山军火终端
│   ├── ui_ult.h/.cpp            # !ult 武器大招终端
│   └── ui_aw.h/.cpp             # !aw 觉醒进度与设置
└── tests/
    └── test_protocol.cpp        # 纯 C++17 协议、图鉴、配置与自适应布局单元测试
```

---

## 协议简述（`\x01IN4|` v3）

- 下行通道：`NetworkMessages::TextMsg`（`HUD_PRINTCONSOLE`），单包 payload `<= 168B`（UTF-8 安全截断），未激活者零发包。
  - `HELLO|<protoVer>|<shopVer>|<caps>|<ultVer>|<permFlags>|<awVer>`（向后兼容 v1/v2）
  - `OPEN|<home|buy|ult|aw>` / `CLOSE|<buy|ult|aw|*>`
  - `BUY|<seq>|<money>|<flags>|<maxAp>|<lastIdx>`
  - `ULT|<seq>|<curGun>|<flags>|<28-char lims>|<28-char picks>`（单包约 74B）
  - `AWH|<seq>|<curGun>|<coll>|<flags>|<28-char ranks>` + 2× `AWX|<seq>|<0|1>|<14 comma ints>`（每包 `<= 125B`）
  - `ACK|buy|...` / `ACK|ult|...` / `ACK|aw|<seq>|<code>|<val>`
- 上行命令：
  - `.in4_hello <0|1> [clientVer]`
  - `.in4_cmd buy <1..28|98|99>`
  - `.in4_cmd ult <0..27> <0|1|2|9>`
  - `.in4_cmd aw <1|2|3> <0|1..3>`（`1=HUD开关`, `2=弹道特效`, `3=R键模式`）
  - `.in4_cmd sync <buy|ult|aw|all>`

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

## 后续计划

详见 [TODO.md](./TODO.md)（下一阶段：`!wm`/`!fx`/`!record`、`!xp` 经验转生、常用工具集合与服务端二次鉴权的管理员面板）。

---

## 致谢

- **ProjectSvenDivision** — 本项目 UI 美术风格灵感来源（SHD 橙细框 + 半透明毛玻璃战术界面）
- **[MetaHookSv](https://github.com/MetaHookSv/MetaHookSv)** — Sven Co-op / SvEngine 客户端插件框架
- **[Dear ImGui](https://github.com/ocornut/imgui)** — 轻量高效的即时模式 GUI 库

## 开源协议

本项目源码采用 [MIT License](./LICENSE)。
