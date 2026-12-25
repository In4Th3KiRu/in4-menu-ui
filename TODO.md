# 开发路线图与待办清单（Roadmap）

> **总体策略**：先逐个实现各个 `!` 功能的图形化面板（Phase 1 `!buy` 已跑通并上线 `v1.4.2`），最后统一整合进 **按 `O` 键打开的「图形化主目录」**。
> 所有面板共用同一套 **`shd_blur` + SHD 橙半透明毛玻璃视觉规范**（仿 `ProjectSvenDivision`）、独立 **`\x01IN4|` 协议** 与 **服务端权威校验 + 原版 `CTextMenu` 双轨回退**。

---

## 最终形态：按 `O` 键打开「统一图形化主目录」

- **入口**：按 `O` 键（可改键，禁占 `Home`）打开统一 **主目录（HOME）**，清晰展示各模块入口卡片：
  - **黑山商店**（`!buy` — Phase 1 已完成）
  - **觉醒商店 & 大招**（`!aw` / `!ult`）
  - **武器专精 & 纪录**（`!wm` / `!fx` / `!record`）
  - **经验值与转生**（`!xp`）
  - **实用工具与玩法**（`!rtd` / `!sfx` / `!nv` / `!hpbar` / `!goto` / `!s` / `!p` / `!bhop` / `!event` / `!farm`）
  - **管理员命令**（仅服务端鉴权 `AdminLevel >= ADMIN_YES` 时解锁入口，所有危险操作仍由服务端二次校验）
- **导航规范**：
  - 每个子面板左上角统一提供 **`← 返回目录`** 按钮（或快捷键返回主目录），方便玩家随时切换到其他功能。
  - 在聊天框直接输入 `!buy` / `!ult` / `!xp` 等指令时，可**直达对应子面板**（左上仍保留 `← 返回目录`）。
  - 始终保留 `!xxx fallback` / `!in4 off` 回退经典文字菜单。

---

## 阶段拆解

### 阶段 A — 公共底座与配置持久化（P0）
- [ ] **本地配置持久化 `in4_ui.cfg`**（独立文件，不碰 `ProjectSvenDivision`）：保存 `blurEnabled`、`glassAlpha`（默认 `0.60`）与自定义热键（禁 `Home`）。
- [ ] **抽取公共视觉模块 `src/shd_theme.h/.cpp`**：统一 SHD 橙/琥珀/绿/红配色、毛玻璃底板、统一顶栏对齐、**`← 返回目录` 导航头**、底线页签与 Toast。
- [ ] **多面板路由与主目录骨架 `src/ui_home.h/.cpp`**：`PanelId` 枚举路由（`Home` / `Buy` / `Ult` / `Awaken` / `Mastery` / `XP` / `Tools` / `Admin`），后续每做一个面板只需挂载一个入口卡片和渲染函数。
- [ ] **中文字库自动扫描所有 `catalog/*.json` 与全部 UI 模块文案**，确保新增面板零 `?` 缺字。
- [ ] **`build.bat` 自动化收尾**：自动清理 `dist/*.exp` 与 `dist/*.lib` 并校验 `CreateInterface` 导出。

### 阶段 B — 逐个实现各 `!` 功能面板（P1，先做功能实现）
- [x] **黑山商店 `!buy`**（Phase 1 已完成：28 商品、分类/搜索、`$3000 all` / `$10000 full`、`!rebuy`、`!rtd`、赏金 8 折、真毛玻璃）
- [ ] **武器大招 `!ult`**：`catalog/ult_v1.json`（28 武器 × 3 大招 = 84 项）+ `\x01IN4|` `ULT|` 分片 diff + 纯 `$i_*` IPC 接入 `WeaponMastery.as`（不碰伤害链）。
- [ ] **觉醒商店 `!aw`**：28 武器五阶觉醒进度、觉醒点/皮肤查看与切换、快捷操作。
- [ ] **武器专精 `!wm` / `!fx` / `!record`**：18 组基础专精进度条、个人战斗特效开关与档位、最高纪录面板。
- [ ] **经验值与转生 `!xp`**：非线性升级进度、一键转生、血甲上限强化（分开强化至 300）、11 大转生技能开关（不含已排除的战术闪现）。
- [ ] **常用工具与玩法集合**：`!rtd` 幸运骰子、`!sfx` 音效开关、`!nv` 夜视仪、`!hpbar` 血条、`!goto` 队友传送、`!s` / `!p` 存读点、`!bhop` 连跳、`!event` / `!farm`。
- [ ] **管理员命令面板（严格服务端鉴权）**：
  - 仅服务端在 `HELLO` / `PERM` 确认 `AdminLevel >= ADMIN_YES` 后下发管理员能力位；客户端显隐仅作 UX 展示，**服务端对每条管理员 `.in4_cmd` 再次校验 `AdminLevel >= ADMIN_YES`**。
  - 常用管理快捷操作（如 `!money set/add`、`!wm who/set/max`、`!aw set`、`!ult resetcd/test/stop`、`!farm difficulty`、`!hs`、`!fx stats/pause/resume` 等，破坏性操作带二次确认弹窗）。

### 阶段 C — 功能整合与统一主目录上线（P2）
- [ ] 将所有已实现面板统一接入 `O` 键 **图形化主目录**，完成「主目录 → 子面板 → 返回目录 → 其他子面板」完整流畅切换。
- [ ] 补齐服务端 `In4Bridge.as` 与客户端全部 `catalog/*.json` 的跨仓契约单测与 1:1 索引对齐校验。
- [ ] 统一压测同屏性能、断线/换图状态清理与与 `ProjectSvenDivision` 共存兼容性。

---

## 红线与规范（始终遵守）
- 与 `ProjectSvenDivision` 严格隔离：禁碰 `\x01SDIV|` / `.sdiv_hello` / `$i_sdiv_active` / `Home` 键，独立 `ImGuiContext*`。
- 关闭态零每帧锁光标、全 Win32 事件透传原链；`In4Bridge` 严禁 `$s_*` `CustomKeyvalues`，单包 payload `<= 168B` UTF-8 安全截断。
- 实服验证通过后，再将服务端脱敏同步到公开插件仓，客户端发布包同步挂 GitHub Releases。
