# `In4UniversalMenu.as` — 全服通用声明式 O 键菜单服务端引擎

无需改写你的既有插件，只需 **3 步**即可让任意 Sven Co-op 5.26 服务器拥有支持鼠标交互、毛玻璃风格、自动分片缓存与安全白名单保护的 `O` 键图形菜单（配套客户端 `in4-menu-ui` `v3.0.0+`）。

## 1. 三步部署

1. 将本目录的 `In4UniversalMenu.as` 复制到：
   `svencoop/scripts/plugins/In4UniversalMenu.as`
2. 将 `in4_universal_menu.cfg` 复制到：
   `svencoop/scripts/plugins/cfg/in4_universal_menu.cfg`（并按需编辑）
3. 在 `svencoop/default_plugins.txt` 添加：
   ```text
   "plugin"
   {
       "name"     "In4UniversalMenu"
       "script"   "In4UniversalMenu"
   }
   ```
   重启或换图生效；之后修改 `.cfg` 只需管理员输入 **`!umenu reload`** 即可热重载。

## 2. 配置语法速查

```ini
[server]
server_id = my_server           # 仅允许 [a-zA-Z0-9_-]，用于客户端本地缓存文件名
server_name = 我的服务器
title = 服务器菜单
auto_maps = 1                   # 自动读取 mapvote.txt / mapvote.cfg 生成可搜索地图页
auto_maps_max = 300
map_cmd = say nom {map}
chat_triggers = !menu, /menu

[page:general]
kicker = QUICK
title = 常用功能
desc = 一键常用指令
accent = orange                 # orange / amber / green / red / cyan / muted
admin = 0                       # 1 = 仅管理员可见并独立编译下发
searchable = 1
cols = 4
layout = grid                   # grid / list / maps

[section:general:vote]
title = VOTE / 投票
cols = 4
# item = <类型>|<标题>|<副标题>|<命令>|<标志>|<强调色>|<扩展字段>
item = cmd|发起换图|发送 rtv|say rtv|close|orange|
item = input|提名地图|输入图名|say nom {input}|0|green|输入地图名...
item = confirm|自杀重生|5s 二次确认|kill|close|red|
item = toggle|开关示例|示例切换|act:refresh_vars|act|amber|demo_var
item = kpi|当前地图|| |0|orange|{map}
```

## 3. 安全模型与隔离说明

- **协议前缀**：`\x01IN4|`（`TextMsg` / `HUD_PRINTCONSOLE`），单包 `<= 168B` UTF-8 安全截断；未启用玩家零发包。
- **双版本清单**：普通玩家收到的清单已物理剔除所有 `admin = 1` 页面、分区与条目；所有 `act:*` 动作仍在服务端 `IsAdmin(p)` 二次鉴权。
- **客户端白名单**：客户端默认拒绝 `quit`、`bind`、`exec`、`alias`、`connect`、`rcon`、`cl_*`、`in4_ui_*`、`.sdiv_*`、`.in4_hello` 以及 `;` / `"` / 控制字符注入。
- **零冲突**：不占 HUD 文字通道 `1~4`，不写入任何 `$s_*` `CustomKeyvalues`，与 `ProjectSvenDivision` 完全隔离。

## 4. 扩展自定义动作与实时变量

在 `In4UniversalMenu.as` 的 `HandleCustomAction(CBasePlayer@ p, const string& in actionId, const string& in arg)` 中添加你的 `if (actionId == "...")` 分支即可；如需下发自定义实时变量，调用：

```angelscript
SendWire(p, "UMV|my_key|my_value", true);
```
