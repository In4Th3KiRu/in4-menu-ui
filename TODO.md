# Phase 2 待办清单（Roadmap）

> 目标：在已跑通的 Phase 1（`!buy` 黑山军火终端、`v1.4.2`）基础上，复用同一套 **`shd_blur` + SHD 橙半透明毛玻璃视觉规范** 与 **`\x01IN4|` 独立协议**，逐步补齐服务器常用交互菜单的图形化体验。

## 优先级 P0 — 基础体验与配置持久化
- [ ] **毛玻璃与界面设置持久化**（`in4_ui.cfg`，独立文件不碰 `ProjectSvenDivision`）
  - 记住 `blurEnabled`、`glassAlpha`（默认 `0.60`）以及用户自定义热键（禁设 `Home`）。
- [ ] **抽取公共视觉主题模块 `src/shd_theme.h/.cpp`**
  - 将 `kShdOrange` / `kShdAmber` / `kShdGreen` / `kShdRed`、毛玻璃底板、统一顶栏对齐（`DrawShdDiamond` / `DrawAlignedPill`）、底线页签（`DrawUnderlineTab`）抽离出来，供 `!buy` / `!ult` / `!aw` / `!wm` / `!xp` 全系列 100% 复用。
- [ ] **多面板导航壳（统一在 `O` 键终端内切换）**
  - 支持顶层标签或侧边栏在 **商店 `!buy` / 大招 `!ult` / 觉醒 `!aw` / 专精 `!wm` / 转生 `!xp`** 之间无缝切换；聊天指令 `!buy` / `!ult` 等仍可直接跳到对应页签。
- [ ] **Release 自动检查细节**
  - 在 `build.bat` 末尾自动清理 `dist/*.exp` 与 `dist/*.lib`，并校验 `CreateInterface` 导出。

## 优先级 P1 — Phase 2 主力面板：`!ult` 武器大招选择器
- [ ] **静态图鉴 `catalog/ult_v1.json`**
  - 存放 28 把武器 × 3 个大招 = **84 条**静态名称与中文效果描述（与服务端 `WeaponMastery.as` 索引 1:1 对齐，并带 `ult_ver` 版本校验）。
- [ ] **协议扩展（`\x01IN4|` v1，单包仍严控 `<= 168B` UTF-8 安全截断）**
  - 下行：`ULT|...`（当前手持武器 idx、`autoU`、28 把武器解锁位掩码与当前选中大招分片 diff，未激活者零发包）。
  - 下行：`OPEN|ult`、`ACK|ult|<seq>|<code>|<wpnIdx>|<slot>`。
  - 上行：`.in4_cmd ult <wpnIdx> <0|1|2>`、`.in4_cmd ult auto <0|1>`、`.in4_cmd sync ult`。
- [ ] **服务端最小接线（纯 `$i_*` IPC，严禁 `$s_*`）**
  - `In4Bridge.as` 新增 `ult` scope 命令白名单与分片 diff 推送；`WeaponMastery.as` 保留 `!ult` 原版 `CTextMenu` 双轨回退（`!ult fallback` / `!in4 off`）。
  - 务必在不改动伤害链结算的前提下接入，并补齐离线契约单测与跨仓 JSON 1:1 对齐校验。
- [ ] **客户端 `src/ui_ult.h/.cpp`**
  - 高亮显示当前手持武器、左侧 28 武器可搜索列表、右侧 3 张大招卡片（已解锁/锁定态/当前选中态）、`自动装备大招` 开关。

## 优先级 P2 — 后续面板规划（Phase 3+）
- [ ] **`!xp` 转生与技能面板**：等级/经验进度、转生币强化血甲上限（分开强化至 300）、11 大转生技能开关与状态（不含已排除的战术闪现）。
- [ ] **`!wm` / `!aw` 专精与觉醒面板**：18 组基础专精进度条、28 把武器五阶觉醒进度与收藏总览。
- [ ] **中文字库自动扫描所有 `catalog/*.json` 与全部 UI 模块文案**，确保新增面板零 `?` 缺字。

## 发布与验收红线（始终遵守）
- 与 `ProjectSvenDivision` 严格隔离：禁碰 `\x01SDIV|` / `.sdiv_hello` / `$i_sdiv_active` / `Home` 键，独立 `ImGuiContext*`。
- 关闭态零每帧锁光标、全 Win32 事件透传原链；服务端保持 100% 权威校验与 `CTextMenu` 回退。
- 实服验证通过后，再将服务端脱敏同步到公开插件仓，客户端发布包同步挂 GitHub Releases。
