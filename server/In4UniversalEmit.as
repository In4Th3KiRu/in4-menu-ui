// In4UniversalEmit.as — Stateless #include SDK for In4 Universal Menu (Sven Co-op 5.26, pure LF)
// Zero hooks, zero commands, zero per-plugin state arrays, zero $s_* CustomKeyvalues, zero HUD 1~4.
// Safe to #include from multiple plugins simultaneously.
// Reads $i_in4_active written by In4UniversalMenu.as (or In4Bridge.as); inactive players receive ZERO packets.
//
// Usage:
//   #include "In4UniversalEmit"
//   In4UM::SetVar(p, "gold", "12500");
//   In4UM::SetToggle(p, "nv_on", true);
//   In4UM::Toast(p, 0, "Purchased!");
//   In4UM::OpenPage(p, "shop");

namespace In4UM
{

const string WIRE_PREFIX = "\x01IN4|";
const uint   MAX_PAYLOAD = 168;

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

string SanitizeKey(const string& in raw)
{
    string outStr = "";
    uint limit = raw.Length() < 24 ? raw.Length() : 24;
    for (uint i = 0; i < limit; ++i)
    {
        uint8 c = raw[i];
        bool ok = (c >= 0x30 && c <= 0x39)
               || (c >= 0x41 && c <= 0x5A)
               || (c >= 0x61 && c <= 0x7A)
               || c == 0x5F;
        if (ok) outStr += raw.SubString(i, 1);
    }
    return outStr;
}

string SanitizeVal(const string& in raw)
{
    if (raw.IsEmpty()) return "";
    string outStr = raw;
    outStr.Replace("|", "/");
    outStr.Replace("\r", "");
    outStr.Replace("\n", " ");
    return outStr;
}

bool IsActive(CBasePlayer@ p)
{
    if (p is null || !p.IsConnected() || (p.pev.flags & FL_FAKECLIENT) != 0)
        return false;
    CustomKeyvalues@ kv = p.GetCustomKeyvalues();
    if (kv is null || !kv.HasKeyvalue("$i_in4_active"))
        return false;
    return kv.GetKeyvalue("$i_in4_active").GetInteger() != 0;
}

void SendRaw(CBasePlayer@ p, const string& in payload, bool reliable = true)
{
    if (!IsActive(p) || payload.IsEmpty()) return;
    string safe = TruncateUtf8(payload, MAX_PAYLOAD);
    if (safe.IsEmpty()) return;
    NetworkMessage m(reliable ? MSG_ONE : MSG_ONE_UNRELIABLE, NetworkMessages::TextMsg, p.edict());
        m.WriteByte(HUD_PRINTCONSOLE);
        m.WriteString(WIRE_PREFIX + safe);
    m.End();
}

void SetVar(CBasePlayer@ p, const string& in key, const string& in value, bool reliable = true)
{
    string k = SanitizeKey(key);
    if (k.IsEmpty()) return;
    string v = TruncateUtf8(SanitizeVal(value), 120);
    SendRaw(p, "UMV|" + k + "|" + v, reliable);
}

void SetVarInt(CBasePlayer@ p, const string& in key, int val, bool reliable = true)
{
    SetVar(p, key, "" + val, reliable);
}

void SetToggle(CBasePlayer@ p, const string& in key, bool on, bool reliable = true)
{
    SetVar(p, key, on ? "1" : "0", reliable);
}

void ClearVars(CBasePlayer@ p)
{
    SendRaw(p, "UMVCLR", true);
}

// level: 0=ok (green), 1=warn (amber), 2=error (red)
void Toast(CBasePlayer@ p, int level, const string& in text)
{
    int safeLv = (level < 0) ? 0 : ((level > 2) ? 2 : level);
    string msg = TruncateUtf8(SanitizeVal(text), 120);
    if (msg.IsEmpty()) return;
    SendRaw(p, "UMA|0|" + safeLv + "|" + msg, true);
}

void OpenPage(CBasePlayer@ p, const string& in pageId = "home")
{
    string pid = SanitizeVal(pageId);
    if (pid.IsEmpty()) pid = "home";
    SendRaw(p, "UMOPEN|" + TruncateUtf8(pid, 32), true);
}

void CloseMenu(CBasePlayer@ p)
{
    SendRaw(p, "CLOSE|umenu", true);
}

void BroadcastVar(const string& in key, const string& in value)
{
    string k = SanitizeKey(key);
    if (k.IsEmpty()) return;
    string v = TruncateUtf8(SanitizeVal(value), 120);
    for (int i = 1; i <= g_Engine.maxClients; ++i)
    {
        CBasePlayer@ p = g_PlayerFuncs.FindPlayerByIndex(i);
        if (IsActive(p))
            SendRaw(p, "UMV|" + k + "|" + v, true);
    }
}

} // namespace In4UM
