#!/usr/bin/env python3
"""Offline scanner that generates an in4_universal_menu.cfg draft from a Sven Co-op server directory.

Pure Python 3 standard library, UTF-8 / pure LF output.
"""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path
from typing import Dict, List, Optional, Set, Tuple

SKIP_CLIENT_CMDS = {
    "in4_hello",
    "in4_cmd",
    "in4_ucmd",
}

SKIP_CHAT_CMDS = {
    "!in4",
    "/in4",
    "!umenu",
    "/umenu",
    "!sdiv",
    "/sdiv",
}

ADMIN_CMD_PREFIXES = (
    "admin_",
    "force",
    "cancel",
    "kick",
    "ban",
    "slay",
    "slap",
    "set_",
)

PARAM_CMD_PREFIXES = (
    "set",
    "give",
    "spawn",
    "kick",
    "ban",
    "slay",
    "slap",
    "rename",
    "hurt",
    "poll",
    "vox",
)

PARAM_CMD_EXACT = {
    "map",
    "set_nextmap",
    "killclass",
    "killtarget",
    "killinsphere",
    "setkeyvalue",
}

MENU_CMD_KEYWORDS = ("menu", "vote", "shop", "buy", "models")
MENU_CMD_EXACT = {"rtv", "nom"}


def _build_rtv_template(plugin_name: str) -> Dict[str, List[str]]:
    pub_page = [
        "[page:plg_rockthevote]",
        "kicker = ROCK THE VOTE",
        "title = 换图与投票",
        "desc = 发起换图投票、地图提名与历史战绩查询",
        "cmd_hint = rtv / nom / .vote",
        "accent = orange",
        f"require_plugin = {plugin_name}",
        "searchable = 1",
        "cols = 3",
        "layout = grid",
        "",
        "[section:plg_rockthevote:vote]",
        "title = VOTING / 换图与投票",
        f"require_plugin = {plugin_name}",
        "cols = 3",
        "item = cmd|发起换图 (rtv)|发起或参与换图投票（关闭面板显示投票）|say rtv|close|orange|",
        "item = cmd|打开提名菜单 (nom)|弹出地图提名选单（配合接管模式可鼠标点选）|say nom|close|green|",
        "item = cmd|重开投票界面 (.vote)|重新打开当前进行中的投票菜单|.vote|close|cyan|",
        "item = cmd|撤回我的提名 (unnom)|取消已提名的地图|say unnom|0|amber|",
        "item = cmd|撤回换图投票 (unrtv)|取消已发起的 RTV 投票|say unrtv|0|amber|",
        "item = cmd|查看当前提名 (listnom)|在聊天栏显示本局已被提名的地图|say listnom|0|cyan|",
        "",
        "[section:plg_rockthevote:query]",
        "title = MAP QUERY & POLL / 地图查询与自定义投票",
        f"require_plugin = {plugin_name}",
        "cols = 2",
        "item = input|搜索并提名地图 (nom)|输入地图名关键词后直接提名|say nom {input}|close|green|输入地图名关键词...",
        "item = input|查询地图记录 (.mapstats)|查看指定地图的历史游玩统计|.mapstats {input}|0|cyan|输入地图名（留空查当前图可点右侧）",
        "item = cmd|当前地图统计 (.mapstats)|查看当前地图的历史游玩次数与时长|.mapstats|0|cyan|",
        "item = cmd|最近玩过的图 (.recentmaps)|列出服务器最近游玩过的地图|.recentmaps|0|cyan|",
        "item = cmd|最久未玩的图 (.newmaps)|列出最久没玩过的冷门/新地图|.newmaps|0|cyan|",
        "item = input|发起自定义投票 (.poll)|输入投票问题发起是非投票（不含空格）|.poll {input}|close|amber|输入投票主题（如 换图吗）...",
        "",
    ]
    adm_sec = [
        "[section:admin:rtv_admin]",
        "title = RTV ADMIN / 换图管理",
        f"require_plugin = {plugin_name}",
        "cols = 2",
        "admin = 1",
        "item = confirm|强制发起换图投票 (.forcertv)|立即强制开始换图投票（5s确认）|.forcertv|admin,close|red|",
        "item = cmd|取消当前投票 (.cancelrtv)|立即中止正在进行的换图投票|.cancelrtv|admin|amber|",
        "item = input|强制立即换图 (.map)|输入目标地图名立即切换|.map {input}|admin,close|red|输入地图名...",
        "item = input|指定下一张地图 (.set_nextmap)|修改下一局地图循环目标|.set_nextmap {input}|admin|amber|输入地图名...",
        "",
    ]
    return {"public_pages": pub_page, "admin_sections": adm_sec}


def _build_entity_manager_template(plugin_name: str) -> Dict[str, List[str]]:
    adm_page = [
        "[page:plg_entitymanager]",
        "kicker = ENTITY MANAGER",
        "title = 实体调试管理",
        "desc = 管理员专用：快捷实体操作与带参调试工具",
        "cmd_hint = ADMIN // ENTITY",
        "accent = red",
        "admin = 1",
        f"require_plugin = {plugin_name}",
        "searchable = 1",
        "cols = 3",
        "layout = grid",
        "",
        "[section:plg_entitymanager:quick]",
        "title = QUICK ACTIONS / 一键调试",
        f"require_plugin = {plugin_name}",
        "cols = 3",
        "admin = 1",
        "item = cmd|列出实体 (!listentities)|输出当前地图实体列表|say !listentities|admin|cyan|",
        "item = cmd|列出武器 (!listweapons)|输出当前地图武器列表|say !listweapons|admin|cyan|",
        "item = cmd|瞄准实体信息 (!listentityinfo)|查看准星所指实体的详细键值|say !listentityinfo|admin|cyan|",
        "item = confirm|复活全部玩家 (!respawnallplayers)|立即复活所有已阵亡玩家|say !respawnallplayers|admin|green|",
        "item = cmd|玩家可穿透 (!makeplayersnonsolid)|关闭玩家间碰撞体积|say !makeplayersnonsolid|admin|amber|",
        "item = cmd|恢复玩家碰撞 (!makeplayerssolid)|恢复玩家间碰撞体积|say !makeplayerssolid|admin|amber|",
        "item = cmd|触发前方实体 (!triggerahead)|触发准星正前方目标实体|say !triggerahead|admin|orange|",
        "item = confirm|移除瞄准实体 (!removetarget)|删除准星所指实体（5s确认）|say !removetarget|admin|red|",
        "item = confirm|击杀其他玩家 (!killallbutme)|处死除自己外的所有玩家（5s确认）|say !killallbutme|admin|red|",
        "item = confirm|击杀全员 (!killallplayers)|处死当前全部玩家（5s确认）|say !killallplayers|admin|red|",
        "",
        "[section:plg_entitymanager:params]",
        "title = PARAMETERIZED / 带参调试",
        f"require_plugin = {plugin_name}",
        "cols = 2",
        "admin = 1",
        "item = input|设置自身血量 (!sethealth)|输入血量数值|say !sethealth {input}|admin|green|如: 200",
        "item = input|设置自身护甲 (!setarmor)|输入护甲数值|say !setarmor {input}|admin|cyan|如: 100",
        "item = input|设置移动速度 (!speed)|输入速度倍率或数值|say !speed {input}|admin|amber|如: 2",
        "item = input|设置实体缩放 (!setscale)|输入缩放倍率|say !setscale {input}|admin|amber|如: 1.5",
        "item = input|设置目标血量 (!settargethealth)|输入目标实体的新血量|say !settargethealth {input}|admin|orange|如: 500",
        "item = input|修改目标名称 (!renametarget)|为瞄准的实体重命名|say !renametarget {input}|admin|cyan|输入新 targetname...",
        "item = input|按类名击杀 (!killclass)|按实体类名批量清除|say !killclass {input}|admin|red|如: monster_headcrab",
        "item = input|范围击杀 (!killinsphere)|清除指定半径内的实体|say !killinsphere {input}|admin|red|如: 300",
        "item = input|设置实体键值 (!setkeyvalue)|修改瞄准实体键值（key value）|say !setkeyvalue {input}|admin|amber|如: rendermode 1",
        "",
    ]
    return {"admin_pages": adm_page}


def _build_player_mgmt_template(plugin_name: str) -> Dict[str, List[str]]:
    adm_sec = [
        "[section:admin:playermanagement]",
        "title = PLAYER MANAGEMENT / 官方玩家管理",
        f"require_plugin = {plugin_name}",
        "cols = 2",
        "admin = 1",
        "item = input|拍打玩家 (slap)|输入目标玩家名与可选伤害|say !admin_slap {input}|admin|amber|玩家名/伤害",
        "item = input|处死玩家 (slay)|输入目标玩家名立即处死|say !admin_slay {input}|admin|red|目标玩家名",
        "item = input|踢出玩家 (kick)|输入目标玩家名踢出服务器|say !admin_kick {input}|admin|red|目标玩家名",
        "item = input|设置血量 (sethealth)|输入目标玩家名与血量数值|say !admin_sethealth {input}|admin|green|玩家名 100",
        "",
    ]
    return {"admin_sections": adm_sec}


def _simple_pub_section(sec_id: str, title: str, plugin_name: str, items: List[str]) -> Dict[str, List[str]]:
    sec = [
        f"[section:plugins:{sec_id}]",
        f"title = {title}",
        f"require_plugin = {plugin_name}",
        "cols = 2",
    ]
    sec.extend(items)
    sec.append("")
    return {"public_sections": sec}


KNOWN_PLUGINS = {
    "rockthevote": _build_rtv_template,
    "rtv": _build_rtv_template,
    "entitymanager": _build_entity_manager_template,
    "playermanagement": _build_player_mgmt_template,
    "teleport": lambda name: _simple_pub_section(
        "teleport",
        "TELEPORT / 存读点传送",
        name,
        [
            "item = cmd|保存当前位置 (/s)|记录站立位置（不可蹲下）|say /s|0|green|",
            "item = cmd|返回保存位置 (/p)|瞬移回上次保存的位置|say /p|0|orange|",
        ],
    ),
    "vox": lambda name: _simple_pub_section(
        "vox",
        "VOX / 语音播报",
        name,
        [
            "item = input|播放语音播报 (!vox)|输入 VOX 词条全服广播语音|say !vox {input}|0|amber|如: alert / bizwarn",
        ],
    ),
    "antirush": lambda name: _simple_pub_section(
        "antirush",
        "ANTI RUSH / 防冲关进度",
        name,
        [
            "item = cmd|查看防冲关进度 (.rush)|显示还需多少队友到达终点|.rush|0|amber|",
            "item = cmd|防冲关版本 (.rush version)|查看 AntiRush 当前版本|.rush version|0|muted|",
        ],
    ),
    "maplightnightvision": lambda name: _simple_pub_section(
        "maplightnightvision",
        "NIGHT VISION / 无卡顿夜视仪",
        name,
        [
            "item = cmd|切换地图夜视 (.nightvision)|开关地图高亮夜视效果|.nightvision|0|green|",
        ],
    ),
    "speedometer": lambda name: _simple_pub_section(
        "speedometer",
        "SPEEDOMETER / 速度计 HUD",
        name,
        [
            "item = cmd|开关速度计 HUD (/speed)|切换个人速度计显示|say /speed|0|cyan|",
        ],
    ),
    "playermodellist": lambda name: _simple_pub_section(
        "playermodellist",
        "PLAYER MODELS / 在线模型",
        name,
        [
            "item = cmd|查看全员人物模型 (.listmodels)|列出所有在线玩家模型与颜色|.listmodels|0|cyan|",
        ],
    ),
    "kickidleplayers2": lambda name: _simple_pub_section(
        "kickidleplayers2",
        "AFK / 挂机保护",
        name,
        [
            "item = text|挂机自动踢出已运行|KickIdlePlayers2 后台保护中| |0|green|",
        ],
    ),
}


def strip_cpp_comments(text: str) -> str:
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    text = re.sub(r"//[^\n]*", "", text)
    return text


def parse_default_plugins(path: Path) -> List[Dict[str, str]]:
    if not path.is_file():
        return []
    raw = path.read_text(encoding="utf-8", errors="replace")
    cleaned = strip_cpp_comments(raw)
    plugins: List[Dict[str, str]] = []
    for match in re.finditer(r'"plugin"\s*\{([^}]*)\}', cleaned, flags=re.I | re.S):
        body = match.group(1)
        entry: Dict[str, str] = {}
        for kv in re.finditer(r'"([^"]+)"\s+"([^"]*)"', body):
            entry[kv.group(1).strip().lower()] = kv.group(2).strip()
        if entry.get("name") and entry.get("script"):
            plugins.append(entry)
    return plugins


def scan_as_commands(script_path: Path, concommand_ns: str = "") -> Tuple[List[Tuple[str, str]], List[str]]:
    if not script_path.is_file():
        return [], []
    raw = script_path.read_text(encoding="utf-8", errors="replace")
    cleaned = strip_cpp_comments(raw)

    dot_cmds: List[Tuple[str, str]] = []
    seen_dot: Set[str] = set()
    for m in re.finditer(r'CClientCommand(?:\s+[A-Za-z_]\w*)?\s*\(\s*"([^"]+)"\s*,\s*"([^"]*)"', cleaned):
        name = m.group(1).strip()
        desc = m.group(2).strip().replace("|", "/").replace("\r", "").replace("\n", " ")
        low = name.lower()
        if not name or low in SKIP_CLIENT_CMDS or low.startswith("sdiv_"):
            continue
        # In Sven Co-op AngelScript, CClientCommand always registers as ".<name>" (concommandns applies to CConCommand).
        full = f".{name}"
        if not re.fullmatch(r"\.[a-zA-Z0-9_-]{1,32}", full):
            continue
        if full.lower() not in seen_dot:
            seen_dot.add(full.lower())
            dot_cmds.append((full, desc))

    chat_cmds: List[str] = []
    seen_chat: Set[str] = set()
    chat_patterns = [
        r'==\s*"([!/][a-zA-Z][a-zA-Z0-9_-]{0,20})"',
        r'\.Find\(\s*"([!/][a-zA-Z][a-zA-Z0-9_-]{0,20})"',
        r'ChatCommand\s*\(\s*"([!/][a-zA-Z][a-zA-Z0-9_-]{0,24})"',
        r'==\s*"(rtv|unrtv|nom|unnom|listnom|maplist|nominate)"',
    ]
    for pat in chat_patterns:
        for m in re.finditer(pat, cleaned, flags=re.I):
            tok = m.group(1).strip()
            low = tok.lower()
            if low in SKIP_CHAT_CMDS or low.startswith("!sdiv") or low.startswith("/sdiv"):
                continue
            if low not in seen_chat:
                seen_chat.add(low)
                chat_cmds.append(tok)

    return dot_cmds, chat_cmds


def _cmd_base_name(cmd: str) -> str:
    return cmd.lstrip(".!/").lower()


def _is_likely_admin(cmd: str, desc: str, plugin_is_admin: bool) -> bool:
    if plugin_is_admin:
        return True
    base = _cmd_base_name(cmd)
    if base.startswith(ADMIN_CMD_PREFIXES):
        return True
    if "admin" in desc.lower():
        return True
    return False


def _is_likely_param(cmd: str) -> bool:
    base = _cmd_base_name(cmd)
    return base in PARAM_CMD_EXACT or base.startswith(PARAM_CMD_PREFIXES)


def _is_likely_menu(cmd: str) -> bool:
    base = _cmd_base_name(cmd)
    return base in MENU_CMD_EXACT or any(kw in base for kw in MENU_CMD_KEYWORDS)


def _format_heuristic_item(cmd: str, desc: str, is_chat: bool, is_admin: bool) -> Tuple[str, bool]:
    is_param = _is_likely_param(cmd)
    is_menu = _is_likely_menu(cmd)
    flags_list: List[str] = []
    if is_admin:
        flags_list.append("admin")
    if is_menu:
        flags_list.append("close")
    flags = ",".join(flags_list) if flags_list else "0"

    clean_desc = desc.strip()
    if not clean_desc:
        clean_desc = f"输入参数后执行 {cmd}" if is_param else f"执行 {cmd}"

    send_cmd = f"say {cmd}" if is_chat else cmd
    if is_param:
        accent = "red" if is_admin else "amber"
        return f"item = input|{cmd}|{clean_desc}|{send_cmd} {{input}}|{flags}|{accent}|输入参数...", True

    accent = "red" if is_admin else ("green" if is_chat else "cyan")
    return f"item = cmd|{cmd}|{clean_desc}|{send_cmd}|{flags}|{accent}|", False


def _build_heuristic_entries(
    name: str,
    sec_id: str,
    plugin_is_admin: bool,
    dot_slice: List[Tuple[str, str]],
    chat_slice: List[str],
    promote_threshold: int,
) -> Dict[str, List[str]]:
    pub_items: List[str] = []
    adm_items: List[str] = []
    pub_has_input = False
    adm_has_input = False

    for full_cmd, desc in dot_slice:
        is_adm = _is_likely_admin(full_cmd, desc, plugin_is_admin)
        line, has_inp = _format_heuristic_item(full_cmd, desc, is_chat=False, is_admin=is_adm)
        if is_adm:
            adm_items.append(line)
            adm_has_input = adm_has_input or has_inp
        else:
            pub_items.append(line)
            pub_has_input = pub_has_input or has_inp

    for ch in chat_slice:
        is_adm = _is_likely_admin(ch, "", plugin_is_admin)
        line, has_inp = _format_heuristic_item(ch, "", is_chat=True, is_admin=is_adm)
        if is_adm:
            adm_items.append(line)
            adm_has_input = adm_has_input or has_inp
        else:
            pub_items.append(line)
            pub_has_input = pub_has_input or has_inp

    out: Dict[str, List[str]] = {}
    if len(pub_items) >= promote_threshold:
        page_id = f"plg_{sec_id[:20]}"
        cols = 2 if pub_has_input else 3
        preview = [c[0] for c in dot_slice[:2]] + chat_slice[:2]
        hint = " / ".join(preview[:3]) or name
        out["public_pages"] = [
            f"[page:{page_id}]",
            f"kicker = PLUGIN // {name.upper()}",
            f"title = {name}",
            f"desc = 插件独立功能页（共 {len(pub_items)} 条指令，支持搜索）",
            f"cmd_hint = {hint}",
            "accent = cyan",
            f"require_plugin = {name}",
            "searchable = 1",
            f"cols = {cols}",
            "layout = grid",
            "",
            f"[section:{page_id}:cmds]",
            f"title = COMMANDS / {name} ({len(pub_items)})",
            f"require_plugin = {name}",
            f"cols = {cols}",
            *pub_items,
            "",
        ]
    elif pub_items:
        cols = 2 if pub_has_input else 3
        out["public_sections"] = [
            f"[section:plugins:{sec_id}]",
            f"title = {name}",
            f"require_plugin = {name}",
            f"cols = {cols}",
            *pub_items,
            "",
        ]

    if len(adm_items) >= promote_threshold:
        page_id = f"plg_{sec_id[:20]}"
        cols = 2 if adm_has_input else 3
        out["admin_pages"] = [
            f"[page:{page_id}]",
            f"kicker = PLUGIN // {name.upper()}",
            f"title = {name}",
            f"desc = 管理员插件独立页（共 {len(adm_items)} 条指令，支持搜索）",
            "cmd_hint = ADMIN",
            "accent = red",
            "admin = 1",
            f"require_plugin = {name}",
            "searchable = 1",
            f"cols = {cols}",
            "layout = grid",
            "",
            f"[section:{page_id}:cmds]",
            f"title = ADMIN COMMANDS / {name} ({len(adm_items)})",
            f"require_plugin = {name}",
            f"cols = {cols}",
            "admin = 1",
            *adm_items,
            "",
        ]
    elif adm_items:
        cols = 2 if adm_has_input else 3
        out["admin_sections"] = [
            f"[section:admin:{sec_id}]",
            f"title = {name}",
            f"require_plugin = {name}",
            f"cols = {cols}",
            "admin = 1",
            *adm_items,
            "",
        ]

    return out


def generate_cfg(
    svencoop_dir: Path,
    server_id: str,
    server_name: str,
) -> Tuple[str, int, int, int]:
    dp_path = svencoop_dir / "default_plugins.txt"
    plugins = parse_default_plugins(dp_path)
    plugins_root = svencoop_dir / "scripts" / "plugins"

    safe_id = re.sub(r"[^a-zA-Z0-9_-]", "_", server_id)[:32] or "my_svencoop"
    safe_name = server_name.replace("\n", " ").replace("\r", "").replace("|", "/").strip() or "My Sven Co-op Server"

    lines: List[str] = [
        "# Generated by tools/gen_universal_cfg.py (UTF-8 / pure LF)",
        "# Review, rename labels, or remove unwanted commands, then run `!umenu reload` in-game.",
        "",
        "[server]",
        f"server_id = {safe_id}",
        f"server_name = {safe_name}",
        "title = 通用功能菜单",
        "subtitle = SHD // UNIVERSAL TERMINAL",
        "badge = {map}",
        "footer_hint = [O]/[ESC] 关闭  |  !umenu on/off 开关图形菜单",
        "home_cols = 2",
        "auto_maps = 1",
        "auto_maps_max = 300",
        "auto_presets = 1",
        "map_cmd = say nom {map}",
        "chat_triggers = !menu, /menu",
        "",
        "[page:general]",
        "kicker = LIVE & QUICK",
        "title = 常用功能",
        "desc = 实时状态与基础指令（已安装 {plugins} 个插件）",
        "cmd_hint = rtv / medic / drop",
        "accent = orange",
        "cols = 4",
        "layout = grid",
        "",
        "[section:general:status]",
        "title = SERVER STATUS / 实时状态",
        "cols = 3",
        "item = kpi|当前地图|| |0|orange|{map}",
        "item = kpi|在线人数|| |0|green|{players}",
        "item = kpi|已载插件|| |0|cyan|{plugins}",
        "",
        "[section:general:base]",
        "title = TEAM & SURVIVAL / 常用基础指令",
        "cols = 4",
        "item = cmd|发起换图 (rtv)|向聊天框发送 rtv|say rtv|close|orange|",
        "item = cmd|取消投票 (unrtv)|撤回当前换图投票|say unrtv|0|amber|",
        "item = input|提名指定地图|输入地图名后发送提名|say nom {input}|close|green|输入地图名...",
        "item = cmd|呼救治疗 (medic)|提示队友需要治疗|medic|0|green|",
        "item = cmd|丢弃武器 (drop)|丢下当前手持武器|drop|0|amber|",
        "item = cmd|切换旁观 (spectate)|进入观察者视角|spectate|close|cyan|",
        "item = confirm|自杀重生 (kill)|卡死时重生 (5s 确认)|kill|close|red|",
        "item = cmd|原生投票 (votemenu)|打开 Sven Co-op 原生投票|votemenu|close|muted|",
        "",
    ]

    PROMOTE_CMD_THRESHOLD = 4

    public_pages: List[str] = []
    admin_pages: List[str] = []
    public_sections: List[str] = []
    admin_sections: List[str] = []
    total_dot = 0
    total_chat = 0

    for pl in plugins:
        name = pl["name"]
        low_name = name.lower()
        script_rel = pl["script"].replace("\\", "/")
        if low_name in {"in4universalmenu", "in4bridge", "sdivbridge"}:
            continue
        is_admin = "ADMIN" in pl.get("adminlevel", "").upper()
        ns = pl.get("concommandns", "")
        script_path = plugins_root / f"{script_rel}.as"
        dot_cmds, chat_cmds = scan_as_commands(script_path, ns)
        total_dot += len(dot_cmds[:24])
        total_chat += len(chat_cmds[:24])

        if low_name in KNOWN_PLUGINS:
            rendered = KNOWN_PLUGINS[low_name](name)
            public_pages.extend(rendered.get("public_pages", []))
            public_sections.extend(rendered.get("public_sections", []))
            admin_pages.extend(rendered.get("admin_pages", []))
            admin_sections.extend(rendered.get("admin_sections", []))
            continue

        if not dot_cmds and not chat_cmds:
            continue

        sec_id = re.sub(r"[^a-zA-Z0-9_]", "_", low_name)[:24] or "plugin"
        rendered = _build_heuristic_entries(
            name=name,
            sec_id=sec_id,
            plugin_is_admin=is_admin,
            dot_slice=dot_cmds[:24],
            chat_slice=chat_cmds[:24],
            promote_threshold=PROMOTE_CMD_THRESHOLD,
        )
        public_pages.extend(rendered.get("public_pages", []))
        public_sections.extend(rendered.get("public_sections", []))
        admin_pages.extend(rendered.get("admin_pages", []))
        admin_sections.extend(rendered.get("admin_sections", []))

    lines.extend(public_pages)

    if public_sections:
        lines.extend([
            "[page:plugins]",
            "kicker = UTILITY PLUGINS",
            "title = 实用插件指令",
            "desc = 轻量级插件自动扫描聚合（按需删改）",
            "cmd_hint = AUTO SCAN",
            "accent = cyan",
            "searchable = 1",
            "cols = 2",
            "layout = grid",
            "",
        ])
        lines.extend(public_sections)

    lines.extend([
        "[page:admin]",
        "kicker = ADMIN CONSOLE",
        "title = 管理员控制",
        "desc = 仅管理员可见，所有敏感操作服务端二次校验",
        "cmd_hint = ADMIN",
        "accent = red",
        "admin = 1",
        "cols = 3",
        "layout = grid",
        "",
        "[section:admin:ops]",
        "title = MENU MANAGEMENT / 菜单维护",
        "cols = 3",
        "item = confirm|热重载菜单配置|重新读取 .cfg 并向在线玩家下发新版本|act:reload_menu|admin,act|red|",
        "item = cmd|强制刷新变量|立即推送一次地图与人数变量|act:refresh_vars|admin,act|amber|",
        "item = nav|返回常用功能|跳转到通用快捷指令页| |0|cyan|general",
        "",
    ])
    lines.extend(admin_sections)
    lines.extend(admin_pages)

    return "\n".join(lines).rstrip() + "\n", len(plugins), total_dot, total_chat


def main(argv: Optional[List[str]] = None) -> int:
    parser = argparse.ArgumentParser(description="Generate in4_universal_menu.cfg from a Sven Co-op server directory.")
    parser.add_argument("--svencoop", required=True, help="Path to the svencoop/ directory containing default_plugins.txt")
    parser.add_argument("--out", required=True, help="Output path for generated in4_universal_menu.cfg")
    parser.add_argument("--server-id", default="my_svencoop", help="Cache identifier [a-zA-Z0-9_-] (<=32 chars)")
    parser.add_argument("--server-name", default="My Sven Co-op Server", help="Display server name")
    parser.add_argument("--dry-run", action="store_true", help="Print summary without writing output file")
    args = parser.parse_args(argv)

    sv_dir = Path(args.svencoop)
    if not sv_dir.is_dir():
        print(f"[ERROR] svencoop directory not found: {sv_dir}", file=sys.stderr)
        return 1

    cfg_text, n_plugins, n_dot, n_chat = generate_cfg(sv_dir, args.server_id, args.server_name)
    print(f"Scanned {n_plugins} plugin(s) from default_plugins.txt: found {n_dot} dot-cmd(s), {n_chat} chat-cmd(s).")

    if args.dry_run:
        return 0

    out_path = Path(args.out)
    out_path.parent.mkdir(parents=True, exist_ok=True)
    with open(out_path, "w", encoding="utf-8", newline="\n") as fp:
        fp.write(cfg_text)
    print(f"Wrote {out_path} ({len(cfg_text.encode('utf-8'))} bytes, UTF-8 LF).")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
