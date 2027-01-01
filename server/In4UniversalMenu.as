// In4UniversalMenu.as — Universal Declarative O-Key Menu Engine for Sven Co-op 5.26 (pure LF)
// Compatible with any Sven Co-op 5.26 server (zero dependency on In4-specific plugins).
//
// Features:
//   - Wire prefix: \x01IN4| (TextMsg / HUD_PRINTCONSOLE, payload <= 168B, UTF-8 safe)
//   - Handshake:   .in4_hello <0|1> [clientVer]  (HELLO|2|0|umenu|0|<permFlags>)
//   - Commands:    .in4_ucmd hit|pull|act|sync
//   - Config:      scripts/plugins/cfg/in4_universal_menu.cfg
//                  (fallback: scripts/plugins/store/in4_universal_menu.cfg, then built-in default)
//   - Dual builds: Compiles separate Public & Admin manifests (FNV-1a 32-bit hash + Base64URL chunks)
//   - Auto maps:   Optional mapvote.txt / mapvote.cfg loader (auto_maps = 1, capped at auto_maps_max)
//   - Live vars:   Diff-pushes UMV|map, UMV|players, UMV|server (only when changed!)
//   - Safe:        ZERO $s_* CustomKeyvalues, ZERO HUD text channels 1~4, ZERO CTextMenu crashes
//   - Opt-in:      Players who never activate receive ZERO \x01IN4| packets.
//   - Persist:     scripts/plugins/store/in4_um_<steamKey>.txt

const string UM_PREFIX         = "\x01IN4|";
const uint   UM_MAX_PAYLOAD    = 168;
const int    UM_PROTO_VER      = 2;
const int    UM_SCHEMA_VER     = 1;
const uint   UM_CHUNK_CHARS    = 140;
const int    UM_MAX_CHUNKS     = 600;
const int    UM_MAX_RAW_BYTES  = 65536;
const int    UM_MAX_PAGES      = 24;
const int    UM_MAX_SECS_PAGE  = 32;
const int    UM_MAX_ITEMS      = 1024;
const float  UM_STREAM_TICK    = 0.10f;
const int    UM_CHUNKS_PER_TICK= 4;
const float  UM_VARS_INTERVAL  = 2.0f;
const float  UM_ACT_COOLDOWN   = 0.20f;
const float  UM_SYNC_COOLDOWN  = 0.50f;
const string UM_STORE_DIR      = "scripts/plugins/store/";
const string UM_CFG_PRIMARY    = "scripts/plugins/cfg/in4_universal_menu.cfg";
const string UM_CFG_FALLBACK   = "scripts/plugins/store/in4_universal_menu.cfg";
const string UM_MAPVOTE_TXT    = "scripts/plugins/cfg/mapvote.txt";
const string UM_MAPVOTE_CFG    = "mapvote.cfg";
const string UM_B64URL         = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
const string UM_HEX_CHARS      = "0123456789abcdef";

class UmItem
{
    int    kind   = 0;   // 0=cmd 1=confirm 2=toggle 3=input 4=nav 5=kpi 6=text 7=map
    string id     = "";
    string label  = "";
    string sub    = "";
    string cmd    = "";
    uint   flags  = 0;   // bit0=close bit1=admin bit2=act
    int    accent = 0;   // 0=orange 1=amber 2=green 3=red 4=cyan 5=muted
    string extra  = "";
}

class UmSection
{
    string title         = "";
    int    cols          = 4;
    bool   adminOnly     = false;
    string requirePlugin = "";
    array<UmItem@> items;
}

class UmPage
{
    string id            = "";
    string kicker        = "UNIVERSAL";
    string title         = "";
    string desc          = "";
    string cmdHint       = "";
    int    accent        = 0;
    bool   adminOnly     = false;
    bool   searchable    = false;
    int    cols          = 4;
    int    layout        = 0; // 0=grid 1=list 2=maps
    string requirePlugin = "";
    array<UmSection@> sections;
}

class UmMenuDef
{
    int    schemaVer    = UM_SCHEMA_VER;
    string serverId     = "universal_srv";
    string serverName   = "Sven Co-op Server";
    string title        = "服务器菜单";
    string subtitle     = "SHD // UNIVERSAL TERMINAL";
    string badge        = "通用模式";
    string footerHint   = "[O]/[ESC] 关闭  |  安全白名单已启用";
    int    homeCols     = 2;
    bool   autoMaps     = true;
    int    autoMapsMax  = 300;
    bool   autoPresets  = true;
    string mapCmdTmpl   = "say nom {map}";
    array<string> chatTriggers;
    array<UmPage@> pages;

    int FindPageIdx(const string& in pageId)
    {
        for (uint i = 0; i < pages.length(); ++i)
        {
            if (pages[i].id == pageId) return int(i);
        }
        return -1;
    }

    uint TotalItems()
    {
        uint total = 0;
        for (uint p = 0; p < pages.length(); ++p)
            for (uint s = 0; s < pages[p].sections.length(); ++s)
                total += pages[p].sections[s].items.length();
        return total;
    }
}

class UmCompiled
{
    string raw       = "";
    string hashHex   = "";
    int    rawBytes  = 0;
    int    menuVer   = 1;
    array<string> chunks;

    void Clear()
    {
        raw = "";
        hashHex = "";
        rawBytes = 0;
        chunks.resize(0);
    }
}

class UmPlayerState
{
    bool   active        = false;
    bool   streaming     = false;
    bool   streamAdmin   = false;
    string streamHash    = "";
    int    streamCursor  = 0;
    int    umaSeq        = 0;
    float  nextActAt     = 0.0f;
    float  nextSyncAt    = 0.0f;
    string lastMapVar    = "";
    string lastPlrVar    = "";
    string lastSrvVar    = "";
    string lastPlgVar    = "";

    void ResetStream()
    {
        streaming = false;
        streamHash = "";
        streamCursor = 0;
    }

    void ResetVars()
    {
        lastMapVar = "";
        lastPlrVar = "";
        lastSrvVar = "";
        lastPlgVar = "";
    }

    void ResetCooldowns()
    {
        nextActAt = 0.0f;
        nextSyncAt = 0.0f;
    }
}

UmMenuDef                g_cfg;
UmCompiled               g_pubManifest;
UmCompiled               g_admManifest;
array<string>            g_loadedPlugins;
int                      g_menuVer      = 1;
array<UmPlayerState@>    g_um(33);
CClientCommand@          g_cmdHello     = null;
CClientCommand@          g_cmdUcmd      = null;
CScheduledFunction@      g_streamTimer  = null;
CScheduledFunction@      g_varsTimer    = null;

void PluginInit()
{
    g_Module.ScriptInfo.SetAuthor("in4-menu-ui");
    g_Module.ScriptInfo.SetContactInfo("In4UniversalMenu v1.0 - Universal Declarative O-Key Menu Engine");

    for (uint i = 1; i < g_um.length(); ++i)
        @g_um[i] = UmPlayerState();

    g_Hooks.RegisterHook(Hooks::Player::ClientPutInServer, @OnJoin);
    g_Hooks.RegisterHook(Hooks::Player::ClientDisconnect,  @OnLeave);
    g_Hooks.RegisterHook(Hooks::Player::ClientSay,         @OnChat);
    g_Hooks.RegisterHook(Hooks::Game::MapChange,           @OnMapChange);

    @g_cmdHello = CClientCommand("in4_hello", "Universal UI handshake (0|1)", @OnCmdHello);
    @g_cmdUcmd  = CClientCommand("in4_ucmd",  "Universal UI action command",  @OnCmdUcmd);
}

void MapInit()
{
    StopTimers();
    RebuildMenus(false);
    for (uint i = 1; i < g_um.length(); ++i)
    {
        if (g_um[i] !is null)
        {
            g_um[i].ResetStream();
            g_um[i].ResetVars();
            g_um[i].ResetCooldowns();
        }
    }
    @g_streamTimer = g_Scheduler.SetInterval("TickStream", UM_STREAM_TICK, g_Scheduler.REPEAT_INFINITE_TIMES);
    @g_varsTimer   = g_Scheduler.SetInterval("TickVars",   UM_VARS_INTERVAL, g_Scheduler.REPEAT_INFINITE_TIMES);
}

HookReturnCode OnMapChange(const string& in nextMap)
{
    for (int i = 1; i <= g_Engine.maxClients; ++i)
    {
        CBasePlayer@ p = g_PlayerFuncs.FindPlayerByIndex(i);
        if (p !is null && IsActivePlayer(p, i))
            SendWire(p, "CLOSE|umenu", true);
        if (g_um[i] !is null)
            g_um[i].ResetStream();
    }
    StopTimers();
    return HOOK_CONTINUE;
}

void PluginExit()
{
    StopTimers();
}

void StopTimers()
{
    if (g_streamTimer !is null && !g_streamTimer.HasBeenRemoved())
        g_Scheduler.RemoveTimer(g_streamTimer);
    @g_streamTimer = null;

    if (g_varsTimer !is null && !g_varsTimer.HasBeenRemoved())
        g_Scheduler.RemoveTimer(g_varsTimer);
    @g_varsTimer = null;
}

// ==================== Hash, Base64URL & Wire Helpers ====================

uint32 Fnv1a32(const string& in s)
{
    uint32 h = 2166136261;
    const uint len = s.Length();
    for (uint i = 0; i < len; ++i)
    {
        uint8 b = s[i];
        h ^= uint32(b);
        h *= 16777619;
    }
    return h;
}

string FormatHex8(uint32 val)
{
    string outStr = "";
    for (int k = 0; k < 8; ++k)
    {
        uint nibble = (val >> uint((7 - k) * 4)) & 0xF;
        outStr += UM_HEX_CHARS.SubString(nibble, 1);
    }
    return outStr;
}

string Base64UrlEncode(const string& in raw)
{
    string outStr = "";
    const uint n = raw.Length();
    uint i = 0;
    while (i + 3 <= n)
    {
        uint32 b0 = uint32(uint8(raw[i]));
        uint32 b1 = uint32(uint8(raw[i + 1]));
        uint32 b2 = uint32(uint8(raw[i + 2]));
        uint32 triple = (b0 << 16) | (b1 << 8) | b2;
        outStr += UM_B64URL.SubString((triple >> 18) & 0x3F, 1);
        outStr += UM_B64URL.SubString((triple >> 12) & 0x3F, 1);
        outStr += UM_B64URL.SubString((triple >> 6)  & 0x3F, 1);
        outStr += UM_B64URL.SubString( triple        & 0x3F, 1);
        i += 3;
    }
    uint rem = n - i;
    if (rem == 1)
    {
        uint32 b0 = uint32(uint8(raw[i]));
        outStr += UM_B64URL.SubString((b0 >> 2) & 0x3F, 1);
        outStr += UM_B64URL.SubString((b0 << 4) & 0x3F, 1);
    }
    else if (rem == 2)
    {
        uint32 b0 = uint32(uint8(raw[i]));
        uint32 b1 = uint32(uint8(raw[i + 1]));
        uint32 triple = (b0 << 16) | (b1 << 8);
        outStr += UM_B64URL.SubString((triple >> 18) & 0x3F, 1);
        outStr += UM_B64URL.SubString((triple >> 12) & 0x3F, 1);
        outStr += UM_B64URL.SubString((triple >> 6)  & 0x3F, 1);
    }
    return outStr;
}

string CleanField(const string& in s)
{
    string outStr = s;
    outStr.Replace("\t", " ");
    outStr.Replace("\r", "");
    outStr.Replace("\n", " ");
    return outStr;
}

string CleanWireVal(const string& in s)
{
    string outStr = s;
    outStr.Replace("|", "/");
    outStr.Replace("\r", "");
    outStr.Replace("\n", " ");
    return outStr;
}

string TruncateUtf8(const string& in s, uint maxBytes)
{
    uint len = s.Length();
    if (len <= maxBytes) return s;
    uint cut = maxBytes;
    while (cut > 0)
    {
        uint8 ch = s[cut];
        if ((ch & 0xC0) != 0x80) break;
        --cut;
    }
    return s.SubString(0, cut);
}

string SanitizeServerId(const string& in raw)
{
    if (raw.IsEmpty()) return "universal_srv";
    string outStr = "";
    uint limit = raw.Length() < 32 ? raw.Length() : 32;
    for (uint i = 0; i < limit; ++i)
    {
        uint8 c = raw[i];
        bool ok = (c >= 0x30 && c <= 0x39)
               || (c >= 0x41 && c <= 0x5A)
               || (c >= 0x61 && c <= 0x7A)
               || c == 0x5F || c == 0x2D;
        if (ok) outStr += raw.SubString(i, 1);
    }
    return outStr.IsEmpty() ? "universal_srv" : outStr;
}

bool ParseBool(const string& in raw)
{
    string s = raw;
    s.Trim();
    s.ToLowercase();
    return s == "1" || s == "true" || s == "yes" || s == "on";
}

int ParseAccent(const string& in raw)
{
    string s = raw; s.Trim(); s.ToLowercase();
    if (s == "1" || s == "amber") return 1;
    if (s == "2" || s == "green") return 2;
    if (s == "3" || s == "red")   return 3;
    if (s == "4" || s == "cyan")  return 4;
    if (s == "5" || s == "muted" || s == "gray") return 5;
    return 0;
}

int ParseLayout(const string& in raw)
{
    string s = raw; s.Trim(); s.ToLowercase();
    if (s == "1" || s == "list") return 1;
    if (s == "2" || s == "maps") return 2;
    return 0;
}

int ParseKind(const string& in raw)
{
    string s = raw; s.Trim(); s.ToLowercase();
    if (s == "1" || s == "confirm") return 1;
    if (s == "2" || s == "toggle")  return 2;
    if (s == "3" || s == "input")   return 3;
    if (s == "4" || s == "nav")     return 4;
    if (s == "5" || s == "kpi")     return 5;
    if (s == "6" || s == "text")    return 6;
    if (s == "7" || s == "map")     return 7;
    return 0;
}

uint ParseFlags(const string& in raw)
{
    string s = raw; s.Trim();
    if (s.IsEmpty() || s == "0" || s == "-") return 0;
    uint mask = 0;
    array<string>@ parts = s.Split(",");
    for (uint i = 0; i < parts.length(); ++i)
    {
        string t = parts[i]; t.Trim(); t.ToLowercase();
        if (t == "close") mask |= 1;
        else if (t == "admin") mask |= 2;
        else if (t == "act") mask |= 4;
        else
        {
            int n = atoi(t);
            if (n > 0 && t == "" + n) mask |= uint(n);
        }
    }
    return mask;
}

int ClampInt(int v, int lo, int hi)
{
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

string SteamKey(CBasePlayer@ p)
{
    if (p is null) return "";
    string id = g_EngineFuncs.GetPlayerAuthId(p.edict());
    if (id.IsEmpty() || id == "STEAM_ID_PENDING" || id == "UNKNOWN"
        || id == "BOT" || id == "STEAM_ID_LAN" || id == "VALVE_ID_LAN")
        return "";
    if (id.Length() > 6 && id.SubString(0, 6) == "STEAM_")
        id = id.SubString(6);
    id.Replace(":", "_");
    return id;
}

string PrefPath(const string& in key)
{
    return UM_STORE_DIR + "in4_um_" + key + ".txt";
}

int LoadPref(CBasePlayer@ p)
{
    string key = SteamKey(p);
    if (key.IsEmpty()) return -1;
    File@ f = g_FileSystem.OpenFile(PrefPath(key), OpenFile::READ);
    if (f is null || !f.IsOpen()) return 0;
    string line; f.ReadLine(line); f.Close();
    line.Trim();
    return (line == "1") ? 1 : 0;
}

void SavePref(CBasePlayer@ p, bool enabled)
{
    string key = SteamKey(p);
    if (key.IsEmpty()) return;
    File@ f = g_FileSystem.OpenFile(PrefPath(key), OpenFile::WRITE);
    if (f is null || !f.IsOpen()) return;
    f.Write(enabled ? "1\n" : "0\n");
    f.Close();
}

bool IsActivePlayer(CBasePlayer@ p, int id)
{
    if (p is null || !p.IsConnected() || (p.pev.flags & FL_FAKECLIENT) != 0)
        return false;
    if (id < 1 || id >= int(g_um.length()) || g_um[id] is null)
        return false;
    return g_um[id].active;
}

bool IsAdmin(CBasePlayer@ p)
{
    return p !is null && g_PlayerFuncs.AdminLevel(p) >= ADMIN_YES;
}

void SendWire(CBasePlayer@ p, const string& in payload, bool reliable = true)
{
    if (p is null || !p.IsConnected() || (p.pev.flags & FL_FAKECLIENT) != 0) return;
    if (!IsActivePlayer(p, p.entindex()) || payload.IsEmpty()) return;

    string clean = payload;
    clean.Replace("\r", "");
    clean.Replace("\n", " ");
    string safe = TruncateUtf8(clean, UM_MAX_PAYLOAD);
    if (safe.IsEmpty()) return;

    NetworkMessage m(reliable ? MSG_ONE : MSG_ONE_UNRELIABLE, NetworkMessages::TextMsg, p.edict());
        m.WriteByte(HUD_PRINTCONSOLE);
        m.WriteString(UM_PREFIX + safe);
    m.End();
}

void SendToast(CBasePlayer@ p, int level, const string& in text)
{
    if (!IsActivePlayer(p, p.entindex())) return;
    UmPlayerState@ st = g_um[p.entindex()];
    if (++st.umaSeq > 999999) st.umaSeq = 1;
    string safeTxt = TruncateUtf8(CleanWireVal(text), 120);
    SendWire(p, "UMA|" + st.umaSeq + "|" + ClampInt(level, 0, 2) + "|" + safeTxt, true);
}

void SendHello(CBasePlayer@ p)
{
    int permFlags = IsAdmin(p) ? 1 : 0;
    SendWire(p, "HELLO|" + UM_PROTO_VER + "|0|umenu|0|" + permFlags, true);
}

// ==================== Config Loader & Manifest Builder ====================

UmMenuDef BuildDefaultConfig()
{
    UmMenuDef def;
    def.chatTriggers.insertLast("!menu");
    def.chatTriggers.insertLast("/menu");

    UmPage pg;
    pg.id = "general";
    pg.kicker = "SERVER MENU";
    pg.title = "常用功能";
    pg.desc = "实时状态与常用服务器指令";
    pg.cmdHint = "rtv / medic / drop";
    pg.accent = 0;
    pg.cols = 4;

    UmSection sStatus;
    sStatus.title = "LIVE STATUS / 服务器状态";
    sStatus.cols = 3;
    UmItem k1; k1.kind = 5; k1.id = "k_map"; k1.label = "当前地图"; k1.extra = "{map}"; k1.accent = 0;
    UmItem k2; k2.kind = 5; k2.id = "k_plr"; k2.label = "在线人数"; k2.extra = "{players}"; k2.accent = 2;
    UmItem k3; k3.kind = 5; k3.id = "k_srv"; k3.label = "服务器";   k3.extra = "{server}"; k3.accent = 4;
    sStatus.items.insertLast(@k1);
    sStatus.items.insertLast(@k2);
    sStatus.items.insertLast(@k3);
    pg.sections.insertLast(@sStatus);

    UmSection sAct;
    sAct.title = "QUICK ACTIONS / 快捷指令";
    sAct.cols = 4;
    UmItem a1; a1.kind = 0; a1.id = "a_rtv";   a1.label = "换图投票 (rtv)";     a1.sub = "发起换图投票";     a1.cmd = "say rtv";   a1.flags = 1; a1.accent = 0;
    UmItem a2; a2.kind = 0; a2.id = "a_unrtv"; a2.label = "取消投票 (unrtv)";   a2.sub = "撤回当前投票";     a2.cmd = "say unrtv"; a2.flags = 0; a2.accent = 1;
    UmItem a3; a3.kind = 0; a3.id = "a_med";   a3.label = "呼叫治疗 (medic)";   a3.sub = "请求队友支援";     a3.cmd = "medic";     a3.flags = 0; a3.accent = 2;
    UmItem a4; a4.kind = 1; a4.id = "a_kill";  a4.label = "自杀重生 (kill)";    a4.sub = "卡住时重生";       a4.cmd = "kill";      a4.flags = 1; a4.accent = 3;
    sAct.items.insertLast(@a1);
    sAct.items.insertLast(@a2);
    sAct.items.insertLast(@a3);
    sAct.items.insertLast(@a4);
    pg.sections.insertLast(@sAct);
    def.pages.insertLast(@pg);

    return def;
}

int AppendItemFromLine(UmMenuDef@ def, UmSection@ sec, const string& in val, int seq)
{
    if (def.TotalItems() >= uint(UM_MAX_ITEMS)) return seq;
    array<string>@ f = val.Split("|");
    if (f.length() < 2) return seq;
    UmItem it;
    int nextSeq = seq + 1;
    it.id = "u" + nextSeq;
    it.kind = ParseKind(f[0]);
    string lbl = f[1]; lbl.Trim(); it.label = CleanField(lbl);
    if (f.length() >= 3) { string s = f[2]; s.Trim(); it.sub = CleanField(s); }
    if (f.length() >= 4) { string s = f[3]; s.Trim(); it.cmd = CleanField(s); }
    if (f.length() >= 5) { it.flags = ParseFlags(f[4]); }
    if (f.length() >= 6) { it.accent = ParseAccent(f[5]); }
    if (f.length() >= 7) { string s = f[6]; s.Trim(); it.extra = CleanField(s); }
    sec.items.insertLast(@it);
    return nextSeq;
}

bool LoadConfigFile(const string& in path, UmMenuDef@ outDef)
{
    File@ f = g_FileSystem.OpenFile(path, OpenFile::READ);
    if (f is null || !f.IsOpen()) return false;

    UmMenuDef def;
    int curType = 0; // 0=none 1=server 2=page 3=section
    int curPage = -1;
    int curSec  = -1;
    int itemSeq = 0;

    while (!f.EOFReached())
    {
        string rawLine;
        f.ReadLine(rawLine);
        rawLine.Trim();
        if (rawLine.IsEmpty() || rawLine.SubString(0, 1) == "#" || rawLine.SubString(0, 1) == ";")
            continue;

        if (rawLine.Length() >= 2 && rawLine.SubString(0, 1) == "[" && rawLine.SubString(rawLine.Length() - 1, 1) == "]")
        {
            string hdr = rawLine.SubString(1, rawLine.Length() - 2);
            hdr.Trim();
            string lo = hdr; lo.ToLowercase();
            if (lo == "server")
            {
                curType = 1; curPage = -1; curSec = -1;
            }
            else if (lo.Find("page:") == 0)
            {
                string pid = hdr.SubString(5); pid.Trim();
                if (pid.IsEmpty() || def.pages.length() >= uint(UM_MAX_PAGES)) { curType = 0; continue; }
                int ex = def.FindPageIdx(pid);
                if (ex < 0)
                {
                    UmPage pg; pg.id = pid; pg.title = pid;
                    curPage = int(def.pages.length());
                    def.pages.insertLast(@pg);
                }
                else curPage = ex;
                curSec = -1; curType = 2;
            }
            else if (lo.Find("section:") == 0)
            {
                string rest = hdr.SubString(8); rest.Trim();
                uint col = rest.Find(":");
                string pid = (col == String::INVALID_INDEX) ? rest : rest.SubString(0, col);
                pid.Trim();
                int ex = def.FindPageIdx(pid);
                if (ex < 0 || def.pages[ex].sections.length() >= uint(UM_MAX_SECS_PAGE)) { curType = 0; continue; }
                curPage = ex;
                UmSection sec;
                sec.cols = def.pages[ex].cols;
                sec.adminOnly = def.pages[ex].adminOnly;
                curSec = int(def.pages[ex].sections.length());
                def.pages[ex].sections.insertLast(@sec);
                curType = 3;
            }
            else curType = 0;
            continue;
        }

        uint eq = rawLine.Find("=");
        if (eq == String::INVALID_INDEX) continue;
        string key = rawLine.SubString(0, eq); key.Trim(); key.ToLowercase();
        string val = rawLine.SubString(eq + 1); val.Trim();

        if (curType == 1)
        {
            if (key == "server_id") def.serverId = SanitizeServerId(val);
            else if (key == "server_name") def.serverName = CleanField(val);
            else if (key == "title") def.title = CleanField(val);
            else if (key == "subtitle") def.subtitle = CleanField(val);
            else if (key == "badge") def.badge = CleanField(val);
            else if (key == "footer" || key == "footer_hint") def.footerHint = CleanField(val);
            else if (key == "home_cols") def.homeCols = ClampInt(atoi(val), 1, 3);
            else if (key == "auto_maps") def.autoMaps = ParseBool(val);
            else if (key == "auto_maps_max") def.autoMapsMax = ClampInt(atoi(val), 0, 600);
            else if (key == "auto_presets") def.autoPresets = ParseBool(val);
            else if (key == "map_cmd") def.mapCmdTmpl = CleanField(val);
            else if (key == "chat_triggers")
            {
                def.chatTriggers.resize(0);
                array<string>@ ts = val.Split(",");
                for (uint ti = 0; ti < ts.length(); ++ti)
                {
                    string t = ts[ti]; t.Trim(); t.ToLowercase();
                    if (!t.IsEmpty()) def.chatTriggers.insertLast(t);
                }
            }
        }
        else if (curType == 2 && curPage >= 0)
        {
            UmPage@ pg = def.pages[curPage];
            if (key == "kicker") pg.kicker = CleanField(val);
            else if (key == "title") pg.title = CleanField(val);
            else if (key == "desc") pg.desc = CleanField(val);
            else if (key == "cmd_hint" || key == "hint") pg.cmdHint = CleanField(val);
            else if (key == "accent") pg.accent = ParseAccent(val);
            else if (key == "admin" || key == "admin_only") pg.adminOnly = ParseBool(val);
            else if (key == "require_plugin") pg.requirePlugin = CleanField(val);
            else if (key == "searchable" || key == "search") pg.searchable = ParseBool(val);
            else if (key == "cols") pg.cols = ClampInt(atoi(val), 1, 6);
            else if (key == "layout") pg.layout = ParseLayout(val);
            else if (key == "item")
            {
                if (pg.sections.length() == 0)
                {
                    UmSection ds; ds.title = pg.title; ds.cols = pg.cols; ds.adminOnly = pg.adminOnly;
                    pg.sections.insertLast(@ds);
                }
                itemSeq = AppendItemFromLine(@def, @pg.sections[pg.sections.length() - 1], val, itemSeq);
            }
        }
        else if (curType == 3 && curPage >= 0 && curSec >= 0)
        {
            UmSection@ sec = def.pages[curPage].sections[curSec];
            if (key == "title") sec.title = CleanField(val);
            else if (key == "cols") sec.cols = ClampInt(atoi(val), 1, 6);
            else if (key == "admin" || key == "admin_only") sec.adminOnly = ParseBool(val);
            else if (key == "require_plugin") sec.requirePlugin = CleanField(val);
            else if (key == "item") itemSeq = AppendItemFromLine(@def, @sec, val, itemSeq);
        }
    }
    f.Close();

    if (def.chatTriggers.length() == 0)
    {
        def.chatTriggers.insertLast("!menu");
        def.chatTriggers.insertLast("/menu");
    }
    if (def.pages.length() == 0) return false;
    outDef = def;
    return true;
}

void AppendAutoMapsPage(UmMenuDef@ def)
{
    if (!def.autoMaps || def.autoMapsMax <= 0) return;
    if (def.FindPageIdx("maps") >= 0 || def.pages.length() >= uint(UM_MAX_PAGES)) return;

    File@ f = g_FileSystem.OpenFile(UM_MAPVOTE_TXT, OpenFile::READ);
    if (f is null || !f.IsOpen())
        @f = g_FileSystem.OpenFile(UM_MAPVOTE_CFG, OpenFile::READ);
    if (f is null || !f.IsOpen()) return;

    UmPage pg;
    pg.id = "maps";
    pg.kicker = "MAP NOMINATION";
    pg.title = "地图池提名";
    pg.desc = "自动读取 mapvote 列表，支持实时搜索与分类";
    pg.cmdHint = "nom / rtv";
    pg.accent = 2;
    pg.searchable = true;
    pg.cols = 4;
    pg.layout = 2;

    UmSection sec;
    sec.title = "MAPS / 可提名地图";
    sec.cols = 4;

    array<string> seen;
    int count = 0;
    while (!f.EOFReached() && count < def.autoMapsMax && def.TotalItems() + uint(count) < uint(UM_MAX_ITEMS))
    {
        string ln;
        f.ReadLine(ln);
        ln.Trim();
        if (ln.IsEmpty() || ln.SubString(0, 1) == "#" || ln.SubString(0, 1) == ";") continue;
        if (ln.Length() >= 2 && ln.SubString(0, 2) == "//") continue;

        string loLn = ln;
        loLn.ToLowercase();
        if (loLn.Find("addvotemap ") == 0)
        {
            ln = ln.SubString(11);
            ln.Trim();
        }
        else if (loLn.Find("addvotemap\t") == 0)
        {
            ln = ln.SubString(11);
            ln.Trim();
        }
        if (ln.IsEmpty()) continue;

        // Take first token as map name
        array<string>@ tok = ln.Split(" ");
        string mname = tok.length() > 0 ? tok[0] : ln;
        mname.Trim();
        if (mname.IsEmpty() || mname.SubString(0, 1) == "-") continue;
        mname = CleanField(mname);
        mname.Replace("|", "");
        if (mname.IsEmpty()) continue;

        string lowKey = mname;
        lowKey.ToLowercase();
        if (seen.find(lowKey) >= 0) continue;
        seen.insertLast(lowKey);

        string cat = "Other";
        if (lowKey.Find("hl_") == 0) cat = "HL1";
        else if (lowKey.Find("of_") == 0 || lowKey.Find("opfor") == 0) cat = "OpFor";
        else if (lowKey.Find("ba_") == 0 || lowKey.Find("bs_") == 0) cat = "BlueShift";
        else if (lowKey.Find("sc_") == 0 || lowKey.Find("svencoop") == 0) cat = "Official";

        string cmd = def.mapCmdTmpl;
        cmd.Replace("{map}", mname);

        UmItem it;
        it.kind = 7;
        it.id = "m_" + count;
        it.label = mname;
        it.sub = "点击提名此地图";
        it.cmd = cmd;
        it.flags = 0;
        it.accent = 2;
        it.extra = cat;
        sec.items.insertLast(@it);
        ++count;
    }
    f.Close();

    if (count > 0)
    {
        pg.sections.insertLast(@sec);
        def.pages.insertLast(@pg);
    }
}

void RefreshLoadedPlugins()
{
    g_loadedPlugins.resize(0);
    array<string>@ rawList = g_PluginManager.GetPluginList();
    if (rawList is null) return;
    for (uint i = 0; i < rawList.length(); ++i)
    {
        string nm = rawList[i];
        nm.Trim();
        nm.ToLowercase();
        if (!nm.IsEmpty() && g_loadedPlugins.find(nm) < 0)
            g_loadedPlugins.insertLast(nm);
    }
}

bool HasAnyLoadedPlugin(const string& in csvList)
{
    string trimmed = csvList;
    trimmed.Trim();
    if (trimmed.IsEmpty()) return true;
    array<string>@ parts = trimmed.Split(",");
    for (uint i = 0; i < parts.length(); ++i)
    {
        string want = parts[i];
        want.Trim();
        want.ToLowercase();
        if (want.IsEmpty()) continue;
        for (uint j = 0; j < g_loadedPlugins.length(); ++j)
        {
            if (g_loadedPlugins[j] == want || g_loadedPlugins[j].Find(want) != String::INVALID_INDEX)
                return true;
        }
    }
    return false;
}

bool CsvTokenCovered(const string& in existingCsv, const string& in wantCsv)
{
    string ex = existingCsv; ex.Trim();
    string wn = wantCsv; wn.Trim();
    if (ex.IsEmpty() || wn.IsEmpty()) return false;
    array<string>@ exParts = ex.Split(",");
    array<string>@ wnParts = wn.Split(",");
    for (uint i = 0; i < wnParts.length(); ++i)
    {
        string w = wnParts[i]; w.Trim(); w.ToLowercase();
        if (w.IsEmpty()) continue;
        for (uint j = 0; j < exParts.length(); ++j)
        {
            string e = exParts[j]; e.Trim(); e.ToLowercase();
            if (e.IsEmpty()) continue;
            if (e == w || e.Find(w) != String::INVALID_INDEX || w.Find(e) != String::INVALID_INDEX)
                return true;
        }
    }
    return false;
}

bool HasPluginCoverage(UmMenuDef@ def, const string& in csvToken)
{
    for (uint pi = 0; pi < def.pages.length(); ++pi)
    {
        UmPage@ pg = def.pages[pi];
        if (CsvTokenCovered(pg.requirePlugin, csvToken)) return true;
        for (uint si = 0; si < pg.sections.length(); ++si)
        {
            if (CsvTokenCovered(pg.sections[si].requirePlugin, csvToken)) return true;
        }
    }
    return false;
}

UmItem@ MakePresetItem(int kind, const string& in id, const string& in label, const string& in sub,
                       const string& in cmd, uint flags, int accent, const string& in extra = "")
{
    UmItem it;
    it.kind = kind; it.id = id; it.label = label; it.sub = sub;
    it.cmd = cmd; it.flags = flags; it.accent = accent; it.extra = extra;
    return @it;
}

void AppendAutoPresets(UmMenuDef@ def)
{
    if (!def.autoPresets) return;

    // 1. Promote feature-rich public plugins to dedicated top-level Home pages (if not already covered).
    if (HasAnyLoadedPlugin("rockthevote,rtv")
        && !HasPluginCoverage(def, "rockthevote,rtv")
        && def.FindPageIdx("rtv_hub") < 0
        && def.pages.length() < uint(UM_MAX_PAGES))
    {
        UmPage rpg;
        rpg.id = "rtv_hub";
        rpg.kicker = "ROCK THE VOTE";
        rpg.title = "换图与投票";
        rpg.desc = "发起换图投票、地图提名与历史战绩查询";
        rpg.cmdHint = "rtv / nom / .vote";
        rpg.accent = 0;
        rpg.searchable = true;
        rpg.cols = 3;
        rpg.layout = 0;
        rpg.requirePlugin = "rockthevote,rtv";

        UmSection rs;
        rs.title = "VOTING / 换图与投票";
        rs.cols = 3;
        rs.requirePlugin = "rockthevote,rtv";
        rs.items.insertLast(MakePresetItem(0, "ap_rtv", "发起换图 (rtv)", "发起或参与换图投票（关闭面板显示投票）", "say rtv", 1, 0));
        rs.items.insertLast(MakePresetItem(0, "ap_nom_menu", "打开提名菜单 (nom)", "弹出地图提名选单（配合接管模式可鼠标点选）", "say nom", 1, 2));
        rs.items.insertLast(MakePresetItem(0, "ap_rvote", "重开投票界面 (.vote)", "重新打开当前进行中的投票菜单", ".vote", 1, 4));
        rs.items.insertLast(MakePresetItem(0, "ap_unnom", "撤回我的提名 (unnom)", "取消已提名的地图", "say unnom", 0, 1));
        rs.items.insertLast(MakePresetItem(0, "ap_unrtv", "撤回换图投票 (unrtv)", "取消已发起的 RTV 投票", "say unrtv", 0, 1));
        rs.items.insertLast(MakePresetItem(0, "ap_lnom", "查看当前提名 (listnom)", "在聊天栏显示本局已被提名的地图", "say listnom", 0, 4));
        rpg.sections.insertLast(@rs);

        UmSection rq;
        rq.title = "MAP QUERY / 地图查询";
        rq.cols = 2;
        rq.requirePlugin = "rockthevote,rtv";
        rq.items.insertLast(MakePresetItem(3, "ap_nom", "搜索并提名地图 (nom)", "输入地图名关键词后直接提名", "say nom {input}", 1, 2, "输入地图名关键词..."));
        rq.items.insertLast(MakePresetItem(0, "ap_mstat", "当前地图统计 (.mapstats)", "查看当前地图的历史游玩次数与时长", ".mapstats", 0, 4));
        rq.items.insertLast(MakePresetItem(0, "ap_rmaps", "最近玩过的图 (.recentmaps)", "列出服务器最近游玩过的地图", ".recentmaps", 0, 4));
        rq.items.insertLast(MakePresetItem(0, "ap_nmaps", "最久未玩的图 (.newmaps)", "列出最久没玩过的冷门/新地图", ".newmaps", 0, 4));
        rpg.sections.insertLast(@rq);

        def.pages.insertLast(@rpg);
    }

    // 2. Group lightweight 1-2 command public plugins into a single compact page (skipping already covered plugins).
    if (def.FindPageIdx("detected") < 0 && def.pages.length() < uint(UM_MAX_PAGES))
    {
        UmPage pg;
        pg.id = "detected";
        pg.kicker = "UTILITY PLUGINS";
        pg.title = "实用扩展插件";
        pg.desc = "自动探测到的轻量级服务器插件快捷入口";
        pg.cmdHint = "AUTO DETECTED";
        pg.accent = 4;
        pg.searchable = true;
        pg.cols = 4;
        pg.layout = 0;

        if (HasAnyLoadedPlugin("antirush") && !HasPluginCoverage(def, "antirush"))
        {
            UmSection s; s.title = "ANTI RUSH / 防冲关进度"; s.cols = 2; s.requirePlugin = "antirush";
            s.items.insertLast(MakePresetItem(0, "ap_rush", "查看防冲关进度 (.rush)", "显示还需多少人到终点", ".rush", 0, 1));
            s.items.insertLast(MakePresetItem(0, "ap_rushv", "防冲关版本 (.rush version)", "查看 AntiRush 版本", ".rush version", 0, 5));
            pg.sections.insertLast(@s);
        }
        if (HasAnyLoadedPlugin("teleport") && !HasPluginCoverage(def, "teleport"))
        {
            UmSection s; s.title = "TELEPORT / 存读点传送"; s.cols = 2; s.requirePlugin = "teleport";
            s.items.insertLast(MakePresetItem(0, "ap_save_tp", "保存位置 (/s)", "记录当前位置（不可蹲下）", "say /s", 0, 2));
            s.items.insertLast(MakePresetItem(0, "ap_load_tp", "返回存点 (/p)", "瞬回上次保存位置", "say /p", 0, 0));
            pg.sections.insertLast(@s);
        }
        if (HasAnyLoadedPlugin("vox") && !HasPluginCoverage(def, "vox"))
        {
            UmSection s; s.title = "VOX / 语音播报"; s.cols = 2; s.requirePlugin = "vox";
            s.items.insertLast(MakePresetItem(3, "ap_vox", "播放语音 (!vox)", "输入 VOX 关键词全服播放", "say !vox {input}", 0, 1, "如: alert"));
            pg.sections.insertLast(@s);
        }
        if (HasAnyLoadedPlugin("maplightnightvision") && !HasPluginCoverage(def, "maplightnightvision"))
        {
            UmSection s; s.title = "NIGHT VISION / 无卡顿夜视仪"; s.cols = 2; s.requirePlugin = "maplightnightvision";
            s.items.insertLast(MakePresetItem(0, "ap_mlnv", "切换夜视 (.nightvision)", "开关地图高亮夜视", ".nightvision", 0, 2));
            pg.sections.insertLast(@s);
        }
        if (HasAnyLoadedPlugin("speedometer") && !HasPluginCoverage(def, "speedometer"))
        {
            UmSection s; s.title = "SPEEDOMETER / 速度计 HUD"; s.cols = 2; s.requirePlugin = "speedometer";
            s.items.insertLast(MakePresetItem(0, "ap_spd", "开关速度计 (/speed)", "切换个人速度计显示", "say /speed", 0, 4));
            pg.sections.insertLast(@s);
        }
        if (HasAnyLoadedPlugin("playermodellist") && !HasPluginCoverage(def, "playermodellist"))
        {
            UmSection s; s.title = "PLAYER MODELS / 模型查看"; s.cols = 2; s.requirePlugin = "playermodellist";
            s.items.insertLast(MakePresetItem(0, "ap_mlst", "查看在线模型 (.listmodels)", "输出全员模型名与颜色", ".listmodels", 0, 4));
            pg.sections.insertLast(@s);
        }
        if (HasAnyLoadedPlugin("goto") && !HasPluginCoverage(def, "goto"))
        {
            UmSection s; s.title = "GOTO / 传送队友"; s.cols = 2; s.requirePlugin = "goto";
            s.items.insertLast(MakePresetItem(0, "ap_goto", "传送队友 (!goto)", "打开选人菜单", "say !goto", 1, 2));
            pg.sections.insertLast(@s);
        }
        if (HasAnyLoadedPlugin("saveload") && !HasPluginCoverage(def, "saveload"))
        {
            UmSection s; s.title = "SAVELOAD / 存读点"; s.cols = 2; s.requirePlugin = "saveload";
            s.items.insertLast(MakePresetItem(0, "ap_save", "保存位置 (!s)", "保存当前位置", "say !s", 0, 2));
            s.items.insertLast(MakePresetItem(0, "ap_load", "返回存点 (!p)", "瞬回保存位置", "say !p", 0, 0));
            pg.sections.insertLast(@s);
        }
        if (HasAnyLoadedPlugin("rollthedice,rtd") && !HasPluginCoverage(def, "rollthedice,rtd"))
        {
            UmSection s; s.title = "RTD / 幸运骰子"; s.cols = 2; s.requirePlugin = "rollthedice,rtd";
            s.items.insertLast(MakePresetItem(0, "ap_rtd", "摇幸运骰子 (!rtd)", "触发随机效果", "say !rtd", 0, 0));
            pg.sections.insertLast(@s);
        }
        if (HasAnyLoadedPlugin("personalnightvision,nightvision")
            && !HasAnyLoadedPlugin("maplightnightvision")
            && !HasPluginCoverage(def, "personalnightvision,nightvision"))
        {
            UmSection s; s.title = "NIGHT VISION / 个人夜视仪"; s.cols = 3; s.requirePlugin = "personalnightvision,nightvision";
            s.items.insertLast(MakePresetItem(0, "ap_nv", "切换夜视 (!nv)", "开关夜视仪", "say !nv", 0, 2));
            s.items.insertLast(MakePresetItem(0, "ap_nvoff", "关闭夜视 (!nv off)", "立即关闭", "say !nv off", 0, 5));
            s.items.insertLast(MakePresetItem(0, "ap_nvauto", "自动补光 (!nv auto)", "暗处自动补光", "say !nv auto", 0, 1));
            pg.sections.insertLast(@s);
        }
        if (HasAnyLoadedPlugin("killsoundfx") && !HasPluginCoverage(def, "killsoundfx"))
        {
            UmSection s; s.title = "KILL SOUND / 击杀音效"; s.cols = 2; s.requirePlugin = "killsoundfx";
            s.items.insertLast(MakePresetItem(0, "ap_sfx", "音效开关 (!sfx)", "静音/开启音效", "say !sfx", 0, 0));
            s.items.insertLast(MakePresetItem(0, "ap_sfxt", "试听音效 (!sfx test)", "播放测试音效", "say !sfx test", 0, 2));
            pg.sections.insertLast(@s);
        }
        if (HasAnyLoadedPlugin("buymenu") && !HasPluginCoverage(def, "buymenu"))
        {
            UmSection s; s.title = "SHOP / 商店"; s.cols = 2; s.requirePlugin = "buymenu";
            s.items.insertLast(MakePresetItem(0, "ap_buy", "打开商店 (!buy)", "查看商店菜单", "say !buy", 1, 0));
            pg.sections.insertLast(@s);
        }
        if (HasAnyLoadedPlugin("playermodels,models")
            && !HasAnyLoadedPlugin("playermodellist")
            && !HasPluginCoverage(def, "playermodels,models"))
        {
            UmSection s; s.title = "MODELS / 人物模型"; s.cols = 2; s.requirePlugin = "playermodels,models";
            s.items.insertLast(MakePresetItem(0, "ap_mdl", "模型菜单 (!models)", "切换玩家皮肤", "say !models", 1, 4));
            pg.sections.insertLast(@s);
        }
        if (HasAnyLoadedPlugin("afkdetector,afkkick,kickidleplayers")
            && !HasPluginCoverage(def, "afkdetector,afkkick,kickidleplayers"))
        {
            UmSection s; s.title = "AFK / 挂机保护"; s.cols = 2; s.requirePlugin = "afkdetector,afkkick,kickidleplayers";
            if (HasAnyLoadedPlugin("afkdetector"))
                s.items.insertLast(MakePresetItem(0, "ap_afk", "挂机状态 (!afk)", "查询挂机信息", "say !afk", 0, 1));
            else
                s.items.insertLast(MakePresetItem(6, "ap_kip", "自动踢出挂机已启用", "KickIdlePlayers2 运行中", "", 0, 2));
            pg.sections.insertLast(@s);
        }

        if (pg.sections.length() > 0)
            def.pages.insertLast(@pg);
    }

    // 3. Admin presets for official / community admin plugins (deduplicated against cfg coverage).
    bool needRtvAdmin = HasAnyLoadedPlugin("rockthevote,rtv") && !HasPluginCoverage(def, "rockthevote,rtv");
    bool needPmAdmin  = HasAnyLoadedPlugin("playermanagement") && !HasPluginCoverage(def, "playermanagement");
    bool needEmAdmin  = HasAnyLoadedPlugin("entitymanager") && !HasPluginCoverage(def, "entitymanager");

    if (needRtvAdmin || needPmAdmin)
    {
        int admIdx = def.FindPageIdx("admin");
        if (admIdx < 0 && def.pages.length() < uint(UM_MAX_PAGES))
        {
            UmPage apg; apg.id = "admin"; apg.kicker = "ADMIN CONSOLE"; apg.title = "管理员控制";
            apg.desc = "仅管理员可见"; apg.cmdHint = "ADMIN"; apg.accent = 3; apg.adminOnly = true; apg.cols = 3;
            admIdx = int(def.pages.length());
            def.pages.insertLast(@apg);
        }
        if (admIdx >= 0)
        {
            if (needRtvAdmin && def.pages[admIdx].sections.length() < uint(UM_MAX_SECS_PAGE))
            {
                UmSection s; s.title = "RTV ADMIN / 换图管理"; s.cols = 2; s.adminOnly = true; s.requirePlugin = "rockthevote,rtv";
                s.items.insertLast(MakePresetItem(1, "ap_frtv", "强制发起换图投票 (.forcertv)", "立即强制开始换图投票（5s确认）", ".forcertv", 3, 3));
                s.items.insertLast(MakePresetItem(0, "ap_crtv", "取消当前投票 (.cancelrtv)", "立即中止正在进行的换图投票", ".cancelrtv", 2, 1));
                s.items.insertLast(MakePresetItem(3, "ap_rmap", "强制立即换图 (.map)", "输入目标地图名立即切换", ".map {input}", 3, 3, "输入地图名..."));
                s.items.insertLast(MakePresetItem(3, "ap_snmap", "指定下一张地图 (.set_nextmap)", "修改下一局地图循环目标", ".set_nextmap {input}", 2, 1, "输入地图名..."));
                def.pages[admIdx].sections.insertLast(@s);
            }
            if (needPmAdmin && def.pages[admIdx].sections.length() < uint(UM_MAX_SECS_PAGE))
            {
                // Use cols = 2 so the 4 wide Input boxes form a clean 2x2 grid.
                UmSection s; s.title = "PLAYER MANAGEMENT / 官方玩家管理"; s.cols = 2; s.adminOnly = true; s.requirePlugin = "playermanagement";
                s.items.insertLast(MakePresetItem(3, "ap_pm_slap", "拍打玩家 (slap)", "输入伤害或留参", "say !admin_slap {input}", 2, 1, "玩家名/伤害"));
                s.items.insertLast(MakePresetItem(3, "ap_pm_slay", "处死玩家 (slay)", "输入目标玩家名", "say !admin_slay {input}", 2, 3, "目标玩家名"));
                s.items.insertLast(MakePresetItem(3, "ap_pm_kick", "踢出玩家 (kick)", "输入目标玩家名", "say !admin_kick {input}", 2, 3, "目标玩家名"));
                s.items.insertLast(MakePresetItem(3, "ap_pm_hp", "设血量 (sethealth)", "输入目标与血量", "say !admin_sethealth {input}", 2, 2, "玩家名 100"));
                def.pages[admIdx].sections.insertLast(@s);
            }
        }
    }

    // 4. Promote EntityManager to a dedicated admin Home page (if not already covered).
    if (needEmAdmin && def.FindPageIdx("ent_mgr") < 0 && def.pages.length() < uint(UM_MAX_PAGES))
    {
        UmPage epg;
        epg.id = "ent_mgr";
        epg.kicker = "ENTITY MANAGER";
        epg.title = "实体调试管理";
        epg.desc = "仅管理员可见：实体与武器调试工具";
        epg.cmdHint = "ENTITY DEBUG";
        epg.accent = 3;
        epg.adminOnly = true;
        epg.searchable = true;
        epg.cols = 3;
        epg.layout = 0;
        epg.requirePlugin = "entitymanager";

        UmSection s;
        s.title = "ENTITY MANAGER / 实体调试";
        s.cols = 3;
        s.adminOnly = true;
        s.requirePlugin = "entitymanager";
        s.items.insertLast(MakePresetItem(0, "ap_em_le", "列出实体 (!listentities)", "输出当前实体列表", "say !listentities", 2, 4));
        s.items.insertLast(MakePresetItem(0, "ap_em_lw", "列出武器 (!listweapons)", "输出武器列表", "say !listweapons", 2, 4));
        s.items.insertLast(MakePresetItem(1, "ap_em_ra", "复活全员 (!respawnallplayers)", "立即复活所有玩家", "say !respawnallplayers", 2, 2));
        epg.sections.insertLast(@s);
        def.pages.insertLast(@epg);
    }
}

void CompileManifest(UmMenuDef@ def, bool includeAdmin, UmCompiled@ outComp)
{
    outComp.Clear();
    string raw = "M\t" + def.schemaVer
               + "\t" + CleanField(def.serverId)
               + "\t" + CleanField(def.title)
               + "\t" + CleanField(def.subtitle)
               + "\t" + CleanField(def.badge)
               + "\t" + CleanField(def.footerHint)
               + "\t" + ClampInt(def.homeCols, 1, 3) + "\n";

    for (int pagePass = 0; pagePass < 2; ++pagePass)
    {
        bool wantAdminPage = (pagePass == 1);
        if (wantAdminPage && !includeAdmin) break;

        for (uint pi = 0; pi < def.pages.length(); ++pi)
        {
            UmPage@ pg = def.pages[pi];
            if (pg.adminOnly != wantAdminPage) continue;
            if (!HasAnyLoadedPlugin(pg.requirePlugin)) continue;

            raw += "P\t" + CleanField(pg.id)
                 + "\t" + CleanField(pg.kicker)
                 + "\t" + CleanField(pg.title)
                 + "\t" + CleanField(pg.desc)
                 + "\t" + CleanField(pg.cmdHint)
                 + "\t" + ClampInt(pg.accent, 0, 5)
                 + "\t" + (pg.adminOnly ? "1" : "0")
                 + "\t" + (pg.searchable ? "1" : "0")
                 + "\t" + ClampInt(pg.cols, 1, 6)
                 + "\t" + ClampInt(pg.layout, 0, 2) + "\n";

            int outSecIdx = 0;
            for (int secPass = 0; secPass < 2; ++secPass)
            {
                bool wantAdminSec = (secPass == 1);
                if (wantAdminSec && !includeAdmin) break;

                for (uint si = 0; si < pg.sections.length(); ++si)
                {
                    UmSection@ sec = pg.sections[si];
                    if (sec.adminOnly != wantAdminSec) continue;
                    if (!HasAnyLoadedPlugin(sec.requirePlugin)) continue;

                    raw += "S\t" + CleanField(pg.id)
                         + "\t" + CleanField(sec.title)
                         + "\t" + ClampInt(sec.cols, 1, 6)
                         + "\t" + (sec.adminOnly ? "1" : "0") + "\n";

                    for (uint ii = 0; ii < sec.items.length(); ++ii)
                    {
                        UmItem@ it = sec.items[ii];
                        if (!includeAdmin && (it.flags & 2) != 0) continue;

                        raw += "I\t" + CleanField(pg.id)
                             + "\t" + outSecIdx
                             + "\t" + ClampInt(it.kind, 0, 7)
                             + "\t" + CleanField(it.id)
                             + "\t" + CleanField(it.label)
                             + "\t" + CleanField(it.sub)
                             + "\t" + CleanField(it.cmd)
                             + "\t" + it.flags
                             + "\t" + ClampInt(it.accent, 0, 5)
                             + "\t" + CleanField(it.extra) + "\n";
                    }
                    ++outSecIdx;
                }
            }
        }
    }

    if (raw.Length() > uint(UM_MAX_RAW_BYTES))
    {
        g_Log.PrintF("[In4UM] WARNING: manifest exceeded " + UM_MAX_RAW_BYTES + " bytes (" + raw.Length() + "), truncating omitted.\n");
    }

    outComp.raw      = raw;
    outComp.rawBytes = int(raw.Length());
    outComp.hashHex  = FormatHex8(Fnv1a32(raw));
    outComp.menuVer  = g_menuVer;

    string b64 = Base64UrlEncode(raw);
    uint pos = 0;
    uint totalLen = b64.Length();
    while (pos < totalLen && outComp.chunks.length() < uint(UM_MAX_CHUNKS))
    {
        uint take = totalLen - pos;
        if (take > UM_CHUNK_CHARS) take = UM_CHUNK_CHARS;
        outComp.chunks.insertLast(b64.SubString(pos, take));
        pos += take;
    }
}

void RebuildMenus(bool bumpVersion)
{
    if (bumpVersion) ++g_menuVer;
    RefreshLoadedPlugins();
    UmMenuDef loaded;
    if (LoadConfigFile(UM_CFG_PRIMARY, @loaded))
        g_cfg = loaded;
    else if (LoadConfigFile(UM_CFG_FALLBACK, @loaded))
        g_cfg = loaded;
    else
        g_cfg = BuildDefaultConfig();

    AppendAutoPresets(@g_cfg);
    AppendAutoMapsPage(@g_cfg);
    CompileManifest(@g_cfg, false, @g_pubManifest);
    CompileManifest(@g_cfg, true,  @g_admManifest);
    g_Log.PrintF("[In4UM] Ready v" + g_menuVer
                 + " srv=" + g_cfg.serverId
                 + " plugins=" + g_loadedPlugins.length()
                 + " pub=" + g_pubManifest.rawBytes + "B/" + g_pubManifest.chunks.length() + "C hash=" + g_pubManifest.hashHex
                 + " adm=" + g_admManifest.rawBytes + "B/" + g_admManifest.chunks.length() + "C hash=" + g_admManifest.hashHex + "\n");
}

// ==================== Streaming & Live Variables ====================

void SendHeader(CBasePlayer@ p)
{
    UmCompiled@ comp = IsAdmin(p) ? @g_admManifest : @g_pubManifest;
    SendWire(p, "UMH|" + g_cfg.serverId + "|" + comp.hashHex + "|" + comp.rawBytes
                + "|" + comp.chunks.length() + "|" + g_menuVer + "|0", true);
}

void PushLiveVars(CBasePlayer@ p, UmPlayerState@ st, bool force)
{
    string curMap = CleanWireVal(string(g_Engine.mapname));
    int online = 0;
    for (int i = 1; i <= g_Engine.maxClients; ++i)
    {
        CBasePlayer@ q = g_PlayerFuncs.FindPlayerByIndex(i);
        if (q !is null && q.IsConnected()) ++online;
    }
    string plrStr = "" + online + "/" + g_Engine.maxClients;
    string srvStr = CleanWireVal(g_cfg.serverName);
    string plgStr = "" + g_loadedPlugins.length();

    if (force || curMap != st.lastMapVar)
    {
        st.lastMapVar = curMap;
        SendWire(p, "UMV|map|" + TruncateUtf8(curMap, 64), true);
    }
    if (force || plrStr != st.lastPlrVar)
    {
        st.lastPlrVar = plrStr;
        SendWire(p, "UMV|players|" + plrStr, true);
    }
    if (force || srvStr != st.lastSrvVar)
    {
        st.lastSrvVar = srvStr;
        SendWire(p, "UMV|server|" + TruncateUtf8(srvStr, 64), true);
    }
    if (force || plgStr != st.lastPlgVar)
    {
        st.lastPlgVar = plgStr;
        SendWire(p, "UMV|plugins|" + plgStr, true);
    }
}

void TickStream()
{
    for (int i = 1; i <= g_Engine.maxClients; ++i)
    {
        CBasePlayer@ p = g_PlayerFuncs.FindPlayerByIndex(i);
        if (!IsActivePlayer(p, i)) continue;
        UmPlayerState@ st = g_um[i];
        if (!st.streaming) continue;

        UmCompiled@ comp = st.streamAdmin ? @g_admManifest : @g_pubManifest;
        if (comp.hashHex != st.streamHash)
        {
            st.ResetStream();
            continue;
        }
        int sent = 0;
        while (sent < UM_CHUNKS_PER_TICK && st.streamCursor < int(comp.chunks.length()))
        {
            SendWire(p, "UMC|" + comp.hashHex + "|" + st.streamCursor + "|" + comp.chunks[st.streamCursor], true);
            ++st.streamCursor;
            ++sent;
        }
        if (st.streamCursor >= int(comp.chunks.length()))
        {
            SendWire(p, "UMEND|" + comp.hashHex, true);
            st.ResetStream();
        }
    }
}

void TickVars()
{
    for (int i = 1; i <= g_Engine.maxClients; ++i)
    {
        CBasePlayer@ p = g_PlayerFuncs.FindPlayerByIndex(i);
        if (!IsActivePlayer(p, i)) continue;
        PushLiveVars(p, g_um[i], false);
    }
}

void ApplyState(CBasePlayer@ p, bool enable, bool persist)
{
    if (p is null || !p.IsConnected() || (p.pev.flags & FL_FAKECLIENT) != 0) return;
    const int id = p.entindex();
    if (id < 1 || id >= int(g_um.length()) || g_um[id] is null) return;
    UmPlayerState@ st = g_um[id];

    if (!enable && st.active) SendWire(p, "CLOSE|umenu", true);
    st.active = enable;
    st.ResetStream();
    st.ResetVars();

    CustomKeyvalues@ kv = p.GetCustomKeyvalues();
    if (kv !is null) kv.SetKeyvalue("$i_in4_active", enable ? 1 : 0);

    if (persist) SavePref(p, enable);
    if (enable)
    {
        SendHello(p);
        SendHeader(p);
        PushLiveVars(p, st, true);
    }
}

void RestorePrefDelayed(EHandle hPlr, int attempt)
{
    CBasePlayer@ p = cast<CBasePlayer@>(hPlr.GetEntity());
    if (p is null || !p.IsConnected()) return;
    int pref = LoadPref(p);
    if (pref < 0)
    {
        if (attempt < 3) g_Scheduler.SetTimeout("RestorePrefDelayed", 2.0f, hPlr, attempt + 1);
        return;
    }
    if (pref == 1) ApplyState(p, true, false);
}

// ==================== Custom Server Action Extension Point ====================

void HandleCustomAction(CBasePlayer@ p, const string& in actionId, const string& in arg)
{
    if (actionId == "reload_menu")
    {
        if (!IsAdmin(p))
        {
            SendToast(p, 2, "仅管理员可重载菜单配置");
            return;
        }
        RebuildMenus(true);
        for (int i = 1; i <= g_Engine.maxClients; ++i)
        {
            CBasePlayer@ q = g_PlayerFuncs.FindPlayerByIndex(i);
            if (!IsActivePlayer(q, i)) continue;
            SendHeader(q);
            PushLiveVars(q, g_um[i], true);
        }
        SendToast(p, 0, "已重载菜单配置 (v" + g_menuVer + ")");
        return;
    }
    if (actionId == "refresh_vars")
    {
        if (IsActivePlayer(p, p.entindex()))
            PushLiveVars(p, g_um[p.entindex()], true);
        SendToast(p, 0, "已刷新实时状态变量");
        return;
    }

    // Add your own server actions here (always verify IsAdmin(p) for privileged actions!).
    SendToast(p, 1, "未注册的服务端动作: " + actionId);
}

// ==================== Hooks & Client Commands ====================

HookReturnCode OnJoin(CBasePlayer@ p)
{
    if (p is null) return HOOK_CONTINUE;
    const int id = p.entindex();
    if (id >= 1 && id < int(g_um.length()) && g_um[id] !is null)
    {
        g_um[id].active = false;
        g_um[id].ResetStream();
        g_um[id].ResetVars();
        g_um[id].ResetCooldowns();
    }
    g_Scheduler.SetTimeout("RestorePrefDelayed", 1.5f, EHandle(p), 1);
    return HOOK_CONTINUE;
}

HookReturnCode OnLeave(CBasePlayer@ p)
{
    if (p is null) return HOOK_CONTINUE;
    const int id = p.entindex();
    if (id >= 1 && id < int(g_um.length()) && g_um[id] !is null)
    {
        g_um[id].active = false;
        g_um[id].ResetStream();
        g_um[id].ResetVars();
    }
    return HOOK_CONTINUE;
}

void OnCmdHello(const CCommand@ args)
{
    CBasePlayer@ p = g_ConCommandSystem.GetCurrentPlayer();
    if (p is null || !p.IsConnected() || (p.pev.flags & FL_FAKECLIENT) != 0) return;
    int enable = (args.ArgC() >= 2) ? atoi(args.Arg(1)) : 1;
    ApplyState(p, enable == 1, true);
}

void OnCmdUcmd(const CCommand@ args)
{
    CBasePlayer@ p = g_ConCommandSystem.GetCurrentPlayer();
    if (p is null || !p.IsConnected() || (p.pev.flags & FL_FAKECLIENT) != 0) return;
    const int id = p.entindex();
    if (!IsActivePlayer(p, id) || args.ArgC() < 2) return;

    UmPlayerState@ st = g_um[id];
    if (st.nextSyncAt > g_Engine.time + UM_SYNC_COOLDOWN + 2.0f) st.nextSyncAt = 0.0f;
    if (st.nextActAt  > g_Engine.time + UM_ACT_COOLDOWN + 2.0f)  st.nextActAt  = 0.0f;

    string op = args.Arg(1);
    op.ToLowercase();

    if (op == "hit")
    {
        st.ResetStream();
        PushLiveVars(p, st, false);
        return;
    }
    if (op == "pull" && args.ArgC() >= 3)
    {
        string wantHash = args.Arg(2); wantHash.ToLowercase();
        int startChunk = (args.ArgC() >= 4) ? atoi(args.Arg(3)) : 0;
        bool adm = IsAdmin(p);
        UmCompiled@ comp = adm ? @g_admManifest : @g_pubManifest;
        if (wantHash != comp.hashHex)
        {
            SendHeader(p);
            return;
        }
        st.streaming = true;
        st.streamAdmin = adm;
        st.streamHash = comp.hashHex;
        st.streamCursor = ClampInt(startChunk, 0, int(comp.chunks.length()));
        return;
    }
    if (op == "sync")
    {
        if (g_Engine.time < st.nextSyncAt) return;
        st.nextSyncAt = g_Engine.time + UM_SYNC_COOLDOWN;
        SendHello(p);
        SendHeader(p);
        PushLiveVars(p, st, true);
        return;
    }
    if (op == "act" && args.ArgC() >= 3)
    {
        if (g_Engine.time < st.nextActAt)
        {
            SendToast(p, 1, "操作过快，请稍后再试");
            return;
        }
        st.nextActAt = g_Engine.time + UM_ACT_COOLDOWN;
        string actId = args.Arg(2);
        string actArg = (args.ArgC() >= 4) ? args.Arg(3) : "";
        HandleCustomAction(p, actId, actArg);
    }
}

HookReturnCode OnChat(SayParameters@ args)
{
    const CCommand@ cmd = args.GetArguments();
    if (cmd.ArgC() < 1) return HOOK_CONTINUE;
    string head = cmd[0]; head.ToLowercase();

    CBasePlayer@ p = args.GetPlayer();
    if (p is null || !p.IsConnected()) return HOOK_CONTINUE;
    const int id = p.entindex();

    if (head == "!umenu" || head == "/umenu")
    {
        args.ShouldHide = true;
        string sub = (cmd.ArgC() >= 2) ? cmd[1] : "status";
        sub.ToLowercase();
        if (sub == "on")
        {
            ApplyState(p, true, true);
            g_PlayerFuncs.ClientPrint(p, HUD_PRINTTALK, "[In4UM] 已开启通用图形菜单，按 O 键打开。\n");
        }
        else if (sub == "off")
        {
            ApplyState(p, false, true);
            g_PlayerFuncs.ClientPrint(p, HUD_PRINTTALK, "[In4UM] 已关闭通用图形菜单。\n");
        }
        else if (sub == "sync")
        {
            if (!IsActivePlayer(p, id)) ApplyState(p, true, true);
            else { SendHello(p); SendHeader(p); PushLiveVars(p, g_um[id], true); }
            g_PlayerFuncs.ClientPrint(p, HUD_PRINTTALK, "[In4UM] 已重新同步菜单配置。\n");
        }
        else if (sub == "reload")
        {
            if (!IsAdmin(p))
            {
                g_PlayerFuncs.ClientPrint(p, HUD_PRINTTALK, "[In4UM] 仅管理员可执行 reload。\n");
                return HOOK_HANDLED;
            }
            RebuildMenus(true);
            for (int i = 1; i <= g_Engine.maxClients; ++i)
            {
                CBasePlayer@ q = g_PlayerFuncs.FindPlayerByIndex(i);
                if (!IsActivePlayer(q, i)) continue;
                SendHeader(q);
                PushLiveVars(q, g_um[i], true);
            }
            g_PlayerFuncs.ClientPrint(p, HUD_PRINTTALK, "[In4UM] 菜单配置已热重载 (v" + g_menuVer + ")。\n");
        }
        else
        {
            string s = IsActivePlayer(p, id) ? "已激活" : "未开启";
            g_PlayerFuncs.ClientPrint(p, HUD_PRINTTALK, "[In4UM] 状态: " + s + " | v" + g_menuVer + " | !umenu on/off/sync/reload\n");
        }
        return HOOK_HANDLED;
    }

    for (uint ti = 0; ti < g_cfg.chatTriggers.length(); ++ti)
    {
        if (head == g_cfg.chatTriggers[ti])
        {
            if (IsActivePlayer(p, id))
            {
                args.ShouldHide = true;
                SendWire(p, "UMOPEN|home", true);
                return HOOK_HANDLED;
            }
            else
            {
                g_PlayerFuncs.ClientPrint(p, HUD_PRINTTALK, "[In4UM] 装有 in4-menu-ui 的玩家可按 O 键或输入 !umenu on 启用图形菜单。\n");
            }
            break;
        }
    }
    return HOOK_CONTINUE;
}
