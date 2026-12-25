# in4-menu-ui

面向 **Sven Co-op 5.26** 的独立 **MetaHookSv + Dear ImGui（OpenGL3）** 鼠标交互可视化菜单插件。

> **美术风格说明**：本项目图形界面**仿照 ProjectSvenDivision 的战术 HUD 美术风格设计**（SHD 橙细框、半透明毛玻璃模糊背景、锐利直角与底线分类页签），用于在保持视觉统一的同时，增强服务器玩家的交互式菜单体验（如快捷商店、分类筛选、实时状态反馈等）。
>
> **完全独立实现**：未 fork 或修改 `ProjectSvenDivision` 源码；网络协议、握手指令、持久化状态、`ImGuiContext*` 与快捷键均完全隔离，可与 `ProjectSvenDivision` 安全共存。

---

## 核心特性（Phase 1：`!buy` 黑山军火终端）

- **统一 SHD 战术半透明玻璃风**
  - 基于 OpenGL3 GLSL 四遍 1/4 分辨率背景毛玻璃模糊（仅面板打开时运行，关闭态零开销）+ 单层 `0.60` 暗灰玻璃底色。
  - 内置 `毛玻璃: 开/关` 切换与 `透明度` 实时滑条（`0.35 ~ 0.90`）。
  - 自动按常用汉字 + 图鉴/文案字符集动态构建紧凑字库，避免中文缺字变 `?`。
- **完整鼠标交互 `!buy` 商店**
  - 28 件商品静态图鉴放本地 `shop_v1.json`，支持 **全部 / 主战枪械 / 重火力特殊 / 补给装备** 分类页签与关键字搜索。
  - 置顶快捷栏：`$3000` 核心套装（`all`）、`$10000` 全图鉴满配（`full`）、一键重买（`!rebuy`）、免费幸运骰子（`!rtd`）。
  - 实时联动赏金猎人 8 折划线价、护甲上限（`AP`）、存活状态禁买与购买结果 Toast 回执。
  - **服务端权威校验**：客户端点击只回发 `.in4_cmd` 指令，全部余额/存活/限频/发枪均由服务端插件判定，并完整保留经典 `CTextMenu` 双轨回退（`!buy fallback` / `!in4 off`）。
- **与 `ProjectSvenDivision` 严格隔离**
  - 独立协议前缀：`\x01IN4|`（非匹配 `TextMsg` 原样透传，绝不碰 `\x01SDIV|`）
  - 独立握手命令：`.in4_hello <0|1> [ver]`
  - 独立默认热键：**`O` 键**（可通过 `in4_ui_key` 改键，硬保护禁止占用 `Home` 键）
  - 独立 `ImGuiContext*`：静态编译 Dear ImGui，`IniFilename = nullptr`
  - **安全输入与光标管理**：打开由 `HUD_Key_Event` 驱动（聊天框/控制台打字不误触）；仅在开/关边沿切换一次鼠标/光标并精确恢复 `ShowCursor` 引用计数（不破坏游戏自带 `I` 背包光标）；关闭态零每帧锁光标、全部 Win32 消息透传原链。
<img width="1920" height="1080" alt="829ce4e8133cddb6f6176d5e8254ed0a" src="https://github.com/user-attachments/assets/f8db3484-8ced-466e-a107-ef228cc55b88" />


---

## 玩家安装方法

1. 从本仓库 **Releases** 下载 `In4Ui.dll` 与 `shop_v1.json`（请确保两者来自同一版本）。
2. 复制到你的 Sven Co-op 客户端目录：
   ```text
   svencoop/metahook/plugins/In4Ui.dll
   svencoop/metahook/plugins/shop_v1.json
   ```
3. 在 `svencoop/metahook/plugins/plugins.lst` 末尾追加一行：
   ```text
   In4Ui.dll
   ```
4. 通过 MetaHookSv 启动游戏进服即可（需服务端加载配套的 `In4Bridge.as` 与 `BuyMenu.as`）。

### 常用按键与指令

| 操作 | 作用 |
|---|---|
| `O` / `Esc` | 开关图形化 `!buy` 商店（不抢 `Home`） |
| `!buy` | 激活桥接后直接打开图形化商店；未激活时打开经典菜单 |
| `!buy fallback` | 临时强制回退经典文字 `CTextMenu` |
| `!in4 on / off / sync / status` | 开关、重新同步或查看图形 UI 桥接状态 |
| `in4_ui_key <键名>` | 控制台改热键（如 `F7`，禁止 `HOME`） |
| `in4_ui_status` | 客户端控制台查看图鉴、渲染后端、连接与热键状态 |

---

## 目录结构

```text
in4-menu-ui/
├── CMakeLists.txt
├── build.bat                    # Windows x86 MSVC 一键编译脚本（静态 CRT /MT）
├── LICENSE                      # MIT License
├── catalog/
│   └── shop_v1.json             # 静态 28 件商品图鉴（与服务端 BuyMenu.as 1:1 对齐）
├── src/
│   ├── plugin_main.cpp          # MetaHookSv IPluginsV4 入口、Hook 与 GL3 帧渲染
│   ├── imgui_scope.h            # 独立 ImGuiContext* RAII 作用域保护
│   ├── in4_input.h/.cpp         # O 键与边沿鼠标/光标切换、WndProc 透传
│   ├── in4_net.h/.cpp           # \x01IN4| 精简协议解析与 ASCII 命令编码
│   ├── in4_state.h              # 会话、商店快照与 Toast 状态结构
│   ├── catalog_loader.h/.cpp    # 零依赖 UTF-8 JSON 图鉴加载器
│   ├── shd_blur.h/.cpp          # OpenGL3 GLSL 四遍 1/4 分辨率毛玻璃模糊
│   └── ui_buy.h/.cpp            # 仿 ProjectSvenDivision 美术风格的 !buy 终端界面
└── tests/
    └── test_protocol.cpp        # 纯 C++17 协议与图鉴单元测试
```

---

## 协议简述（`\x01IN4|` v1）

- 下行通道：`NetworkMessages::TextMsg`（`HUD_PRINTCONSOLE`），单包 payload `<= 168B`（UTF-8 安全截断），未激活者零发包。
  - `HELLO|<protoVer>|<shopVer>|<caps>`
  - `OPEN|buy` / `CLOSE|<buy|*>`
  - `BUY|<seq>|<money>|<flags>|<maxAp>|<lastIdx>`
  - `ACK|buy|<seq>|<code>|<itemIdx>|<money>`
- 上行命令：
  - `.in4_hello <0|1> [clientVer]`
  - `.in4_cmd buy <1..28|98|99>`（`98=rebuy`，`99=rtd`）
  - `.in4_cmd sync buy`

---

## 从源码构建（Windows x86）

### 依赖版本
- [Dear ImGui](https://github.com/ocornut/imgui) `v1.91.9b` → 放到 `third_party/imgui/`
- [MetaHookSv](https://github.com/MetaHookSv/MetaHookSv) `04029aa`（含子模块 `MetaHook` `e7ca5ca7`）→ 放到 `third_party/metahooksv/`
- Visual Studio Build Tools（MSVC x86 + Windows SDK）

### 编译
- 直接运行 `build.bat`（自动跑 `in4_protocol_tests.exe` 单测并产出 `dist/In4Ui.dll` 与 `dist/shop_v1.json`，使用 `/MT` 静态运行库，玩家电脑无需额外安装 VC++ 运行库）。
- 或使用 CMake：
  ```bash
  cmake -S . -B build -DIN4_BUILD_TESTS=ON -DIN4_BUILD_PLUGIN=OFF
  cmake --build build
  ctest --test-dir build --output-on-failure
  ```

---

## 后续计划

详见 [TODO.md](./TODO.md)（Phase 2：主题抽取与配置持久化、`!ult` 28 武器大招可视化选择器、统一多面板导航，后续扩展 `!xp` / `!wm` / `!aw`）。

---

## 致谢

- **ProjectSvenDivision** — 本项目 UI 美术风格灵感来源（SHD 橙细框 + 半透明毛玻璃战术界面）
- **[MetaHookSv](https://github.com/MetaHookSv/MetaHookSv)** — Sven Co-op / SvEngine 客户端插件框架
- **[Dear ImGui](https://github.com/ocornut/imgui)** — 轻量高效的即时模式 GUI 库

## 开源协议

本项目源码采用 [MIT License](./LICENSE)。
