#include "catalog_loader.h"
#include "in4_cmd_guard.h"
#include "in4_config.h"
#include "in4_font.h"
#include "in4_i18n.h"
#include "in4_i18n_in4.h"
#include "in4_net.h"
#include "in4_showmenu.h"
#include "in4_umenu.h"
#include "shd_layout.h"
#include <cassert>
#include <cstdio>
#include <filesystem>
#include <iostream>
#include <string>

#ifndef IN4_CATALOG_PATH
#define IN4_CATALOG_PATH "catalog/shop_v1.json"
#endif

#ifndef IN4_ULT_CATALOG_PATH
#define IN4_ULT_CATALOG_PATH "catalog/ult_v1.json"
#endif

#ifndef IN4_AW_CATALOG_PATH
#define IN4_AW_CATALOG_PATH "catalog/aw_v1.json"
#endif

#ifndef IN4_WM_CATALOG_PATH
#define IN4_WM_CATALOG_PATH "catalog/wm_v1.json"
#endif

#ifndef IN4_XP_CATALOG_PATH
#define IN4_XP_CATALOG_PATH "catalog/xp_v1.json"
#endif

#ifndef IN4_MAPS_CATALOG_PATH
#define IN4_MAPS_CATALOG_PATH "catalog/maps_v1.json"
#endif

#ifndef IN4_FARM_CATALOG_PATH
#define IN4_FARM_CATALOG_PATH "catalog/farm_v1.json"
#endif

#ifndef IN4_UNIVERSAL_CFG_PATH
#define IN4_UNIVERSAL_CFG_PATH "server/in4_universal_menu.cfg"
#endif

static void TestIsolationAndIgnored() {
    in4::ShopCatalog cat;
    in4::AppState st;
    assert(in4::HandleWireMessage("\x01SDIV|HELLO|2|In4 DarkRealm|dmg,panel,widgets", cat, st, 1.0) == in4::ParseResult::Ignored);
    assert(in4::HandleWireMessage("plain console text", cat, st, 1.0) == in4::ParseResult::Ignored);
    assert(!st.connected);
}

static void TestUtf8SafeTruncation() {
    const std::string s = "\xE9\xBB\x91\xE5\xB1\xB1\xE5\x95\x86\xE5\xBA\x97";
    assert(in4::TruncateUtf8(s, 5).size() == 3);
    assert(in4::TruncateUtf8(s, 6).size() == 6);
    assert(in4::TruncateUtf8(s, 10).size() == 9);
    assert(in4::TruncateUtf8(s, 12).size() == 12);
}

static void TestConfigPersistence() {
    const std::string tmpPath = "build-obj/test_in4_ui.cfg";
    in4::UiConfig cfg;
    assert(cfg.englishUi == false); // default: Chinese
    cfg.blurEnabled = false;
    cfg.glassAlpha = 0.72f;
    cfg.hotkey = "HOME"; // MUST be rejected and coerced to "O"
    cfg.englishUi = true;
    assert(in4::SaveUiConfig(tmpPath, cfg));

    in4::UiConfig loaded;
    assert(in4::LoadUiConfig(tmpPath, loaded));
    assert(loaded.blurEnabled == false);
    assert(loaded.glassAlpha > 0.71f && loaded.glassAlpha < 0.73f);
    assert(loaded.hotkey == "O");
    assert(loaded.englishUi == true);

    loaded.englishUi = false;
    assert(in4::SaveUiConfig(tmpPath, loaded));
    in4::UiConfig loadedZh;
    assert(in4::LoadUiConfig(tmpPath, loadedZh));
    assert(loadedZh.englishUi == false);
    std::remove(tmpPath.c_str());
}

static void TestCatalogAndProtocolV2Flow() {
    in4::ShopCatalog shop;
    in4::UltCatalog ult;
    std::string err;
    assert(in4::LoadShopCatalogFromFile(IN4_CATALOG_PATH, shop, err));
    assert(in4::LoadUltCatalogFromFile(IN4_ULT_CATALOG_PATH, ult, err));
    assert(shop.items.size() == in4::kShopItemCount);
    assert(ult.guns.size() == in4::kUltGunCount);

    const auto* itAll = shop.FindById("all");
    const auto* itFull = shop.FindById("full");
    const auto* itCsoFirst = shop.FindById("dualsword");
    const auto* itInsLast = shop.FindById("ins2pzschreck");
    assert(itAll && itAll->price == 3000 && itAll->idx == 20);
    assert(itFull && itFull->price == 10000 && itFull->idx == 21);
    assert(itCsoFirst && itCsoFirst->idx == 29 && itCsoFirst->cat == 3);
    assert(itInsLast && itInsLast->idx == 48 && itInsLast->cat == 4);
    assert(in4::EncodeBuyCmd(29) == ".in4_cmd buy 29");
    assert(in4::EncodeBuyCmd(48) == ".in4_cmd buy 48");
    assert(in4::EncodeBuyCmd(49).empty());

    in4::AppState st;
    // v2 HELLO with ultVer=1 and permFlags=1 (admin)
    assert(in4::HandleWireMessage("\x01IN4|HELLO|1|1|buy,ult|1|1", shop, ult, st, 1.0) == in4::ParseResult::Consumed);
    assert(st.connected && st.hasBuyCap && st.hasUltCap && !st.shopVerMismatch && !st.ultVerMismatch && st.IsAdmin());

    // BUY diff + ACK
    assert(in4::HandleWireMessage("\x01IN4|BUY|1|200000|3|300|0", shop, ult, st, 1.1) == in4::ParseResult::Consumed);
    assert(st.buy.valid && st.buy.money == 200000 && st.buy.FinalPrice(3000) == 2400);
    assert(in4::HandleWireMessage("\x01IN4|ACK|buy|1|0|20|197600", shop, ult, st, 1.2) == in4::ParseResult::Consumed);
    assert(st.buy.money == 197600);

    // ULT single-packet diff (28-char lims + 28-char picks)
    const std::string lims  = "3012000000000000000000000000"; // gun0=rank5(2), gun1=locked(-1), gun2=lv100(0), gun3=rank3(1)
    const std::string picks = "2001000000000000000000000000";
    const std::string ultPkt = "\x01IN4|ULT|5|2|1|" + lims + "|" + picks;
    assert(ultPkt.size() < in4::kWirePrefixLen + in4::kMaxPayload);
    assert(in4::HandleWireMessage(ultPkt, shop, ult, st, 1.3) == in4::ParseResult::Consumed);
    assert(st.ult.valid && st.ult.curGun == 2 && st.ult.IsAuto());
    assert(st.ult.limits[0] == 2 && st.ult.limits[1] == -1 && st.ult.limits[2] == 0 && st.ult.limits[3] == 1);
    assert(st.ult.picks[0] == 2 && st.ult.picks[3] == 1);

    assert(in4::HandleWireMessage("\x01IN4|ACK|ult|1|0|0|2", shop, ult, st, 1.4) == in4::ParseResult::Consumed);
    assert(st.toast.active && !st.toast.isError);

    assert(in4::HandleWireMessage("\x01IN4|OPEN|ult", shop, ult, st, 1.5) == in4::ParseResult::Consumed);
    assert(st.openRequested && st.openTarget == in4::PanelId::Ult);

    // Encoders
    assert(in4::EncodeHelloCmd(true) == ".in4_hello 1 1");
    assert(in4::EncodeBuyCmd(20) == ".in4_cmd buy 20");
    assert(in4::EncodeUltCmd(0, 2) == ".in4_cmd ult 0 2");
    assert(in4::EncodeUltCmd(0, in4::kUltSlotAuto) == ".in4_cmd ult 0 9");
    assert(in4::EncodeUltCmd(28, 0).empty());
    assert(in4::EncodeUltCmd(0, 3).empty());
    assert(in4::EncodeSyncCmd("all") == ".in4_cmd sync all");
    assert(in4::EncodeSyncCmd("ult") == ".in4_cmd sync ult");

    // Version mismatch
    assert(in4::HandleWireMessage("\x01IN4|HELLO|1|1|buy,ult|99|0", shop, ult, st, 1.6) == in4::ParseResult::Consumed);
    assert(st.ultVerMismatch && !st.IsAdmin());
}

static void TestAwCatalogAndProtocolV3Flow() {
    in4::ShopCatalog shop;
    in4::UltCatalog ult;
    in4::AwCatalog aw;
    std::string err;
    assert(in4::LoadShopCatalogFromFile(IN4_CATALOG_PATH, shop, err));
    assert(in4::LoadUltCatalogFromFile(IN4_ULT_CATALOG_PATH, ult, err));
    assert(in4::LoadAwCatalogFromFile(IN4_AW_CATALOG_PATH, aw, err));
    assert(aw.guns.size() == in4::kAwGunCount);
    assert(aw.gates[1] == 500 && aw.gates[5] == 10000);

    in4::AppState st;
    assert(in4::HandleWireMessage("\x01IN4|HELLO|1|1|buy,ult,aw|1|1|1", shop, ult, aw, st, 1.0) == in4::ParseResult::Consumed);
    assert(st.connected && st.hasAwCap && !st.awVerMismatch && st.IsAdmin());

    // AWH: seq=3, curGun=4(.357), coll=2, flags=1|2|(2<<2)=11, ranks 28 chars
    const std::string ranks = "5000500000000000000000000000";
    const std::string awh = "\x01IN4|AWH|3|4|2|11|" + ranks;
    assert(awh.size() < in4::kWirePrefixLen + in4::kMaxPayload);
    assert(in4::HandleWireMessage(awh, shop, ult, aw, st, 1.1) == in4::ParseResult::Consumed);
    assert(st.aw.valid && st.aw.curGun == 4 && st.aw.collection == 2);
    assert(st.aw.IsHudOn() && st.aw.IsFxOn() && st.aw.ModeR() == 2);
    assert(st.aw.ranks[0] == 5 && st.aw.ranks[4] == 5 && st.aw.ranks[1] == 0);

    // AWX part 0 & part 1 (worst-case 7-digit values stay well below 168B!)
    const std::string awx0 = "\x01IN4|AWX|3|0|18500,0,120,0,12000,0,0,0,0,0,0,0,0,0";
    const std::string awx1 = "\x01IN4|AWX|3|1|0,0,0,0,0,0,0,0,0,0,0,0,0,0";
    const std::string worst = "\x01IN4|AWX|999999|0|9999999,9999999,9999999,9999999,9999999,9999999,9999999,9999999,9999999,9999999,9999999,9999999,9999999,9999999";
    assert(worst.size() <= in4::kWirePrefixLen + in4::kMaxPayload);
    assert(in4::HandleWireMessage(awx0, shop, ult, aw, st, 1.2) == in4::ParseResult::Consumed);
    assert(in4::HandleWireMessage(awx1, shop, ult, aw, st, 1.2) == in4::ParseResult::Consumed);
    assert(st.aw.hasPart0 && st.aw.hasPart1 && st.aw.ax[0] == 18500 && st.aw.ax[4] == 12000);

    assert(in4::HandleWireMessage("\x01IN4|ACK|aw|1|4|1", shop, ult, aw, st, 1.3) == in4::ParseResult::Consumed);
    assert(st.toast.active && !st.toast.isError);
    assert(in4::HandleWireMessage("\x01IN4|OPEN|aw", shop, ult, aw, st, 1.4) == in4::ParseResult::Consumed);
    assert(st.openRequested && st.openTarget == in4::PanelId::Aw);

    assert(in4::EncodeAwCmd(1) == ".in4_cmd aw 1 0");
    assert(in4::EncodeAwCmd(2) == ".in4_cmd aw 2 0");
    assert(in4::EncodeAwCmd(3, 1) == ".in4_cmd aw 3 1");
    assert(in4::EncodeAwCmd(3, 4).empty());
    assert(in4::EncodeSyncCmd("aw") == ".in4_cmd sync aw");
}

static void TestWmCatalogAndProtocolV4Flow() {
    in4::ShopCatalog shop;
    in4::UltCatalog ult;
    in4::AwCatalog aw;
    in4::WmCatalog wm;
    std::string err;
    assert(in4::LoadShopCatalogFromFile(IN4_CATALOG_PATH, shop, err));
    assert(in4::LoadUltCatalogFromFile(IN4_ULT_CATALOG_PATH, ult, err));
    assert(in4::LoadAwCatalogFromFile(IN4_AW_CATALOG_PATH, aw, err));
    assert(in4::LoadWmCatalogFromFile(IN4_WM_CATALOG_PATH, wm, err));
    assert(wm.skills.size() == in4::kWmSkillCount);
    assert(wm.fxLabels.size() == 19 && wm.fxPresets.size() == 4 && wm.fxSkins.size() == 6);

    in4::AppState st;
    assert(in4::HandleWireMessage("\x01IN4|HELLO|1|1|buy,ult,aw,wm|1|1|1|1", shop, ult, aw, wm, st, 1.0) == in4::ParseResult::Consumed);
    assert(st.connected && st.hasWmCap && !st.wmVerMismatch && st.IsAdmin());

    assert(in4::HandleWireMessage("\x01IN4|WMH|4|2|7|2|1|259583|0", shop, ult, aw, wm, st, 1.1) == in4::ParseResult::Consumed);
    assert(st.wm.valid && st.wm.curGroup == 2 && st.wm.IsPanelOn() && st.wm.IsFeedOn() && st.wm.IsFxOn());
    assert(st.wm.fxMode == 2 && st.wm.fxColor == 1 && st.wm.IsFxBitOn(0) && st.wm.IsModeFxOn(0));

    const std::string wml = "\x01IN4|WML|4|100,100,100,50,10,0,0,0,0,0,0,0,0,0,0,0,0,0";
    const std::string wmp = "\x01IN4|WMP|4|0,0,0,7,2,0,0,0,0,0,0,0,0,0,0,0,0,0";
    assert(wml.size() <= in4::kWirePrefixLen + in4::kMaxPayload);
    assert(in4::HandleWireMessage(wml, shop, ult, aw, wm, st, 1.2) == in4::ParseResult::Consumed);
    assert(in4::HandleWireMessage(wmp, shop, ult, aw, wm, st, 1.2) == in4::ParseResult::Consumed);
    assert(st.wm.lv[0] == 100 && st.wm.lv[3] == 50 && st.wm.prog[3] == 7);

    assert(in4::HandleWireMessage("\x01IN4|WMR|4|120|95|12|88|20|15400|9200|430", shop, ult, aw, wm, st, 1.3) == in4::ParseResult::Consumed);
    assert(st.wm.total == 120 && st.wm.best == 88 && st.wm.fastest == 430);

    const std::string wmk0 = "\x01IN4|WMK|4|0|500,0,1200,0,15000,0,0,0,0,0,0,0,0,0";
    assert(in4::HandleWireMessage(wmk0, shop, ult, aw, wm, st, 1.4) == in4::ParseResult::Consumed);
    assert(st.wm.kills[4] == 15000);

    assert(in4::HandleWireMessage("\x01IN4|OPEN|fx", shop, ult, aw, wm, st, 1.5) == in4::ParseResult::Consumed);
    assert(st.openRequested && st.openTarget == in4::PanelId::Wm && st.openWmTab == 1);
    assert(in4::HandleWireMessage("\x01IN4|ACK|wm|2|6|2", shop, ult, aw, wm, st, 1.6) == in4::ParseResult::Consumed);
    assert(st.toast.active && !st.toast.isError);

    assert(in4::EncodeWmCmd(1) == ".in4_cmd wm 1 0");
    assert(in4::EncodeWmCmd(4, 3) == ".in4_cmd wm 4 3");
    assert(in4::EncodeWmCmd(6, 18) == ".in4_cmd wm 6 18");
    assert(in4::EncodeWmCmd(6, 19).empty());
    assert(in4::EncodeSyncCmd("wm") == ".in4_cmd sync wm");
}

static void TestXpCatalogAndProtocolV5Flow() {
    in4::ShopCatalog shop; in4::UltCatalog ult; in4::AwCatalog aw; in4::WmCatalog wm; in4::XpCatalog xp;
    std::string err;
    assert(in4::LoadShopCatalogFromFile(IN4_CATALOG_PATH, shop, err));
    assert(in4::LoadUltCatalogFromFile(IN4_ULT_CATALOG_PATH, ult, err));
    assert(in4::LoadAwCatalogFromFile(IN4_AW_CATALOG_PATH, aw, err));
    assert(in4::LoadWmCatalogFromFile(IN4_WM_CATALOG_PATH, wm, err));
    assert(in4::LoadXpCatalogFromFile(IN4_XP_CATALOG_PATH, xp, err));
    assert(xp.skills.size() == in4::kXpSkillCount && xp.auras.size() == 7);

    in4::AppState st;
    assert(in4::HandleWireMessage("\x01IN4|HELLO|1|1|buy,ult,aw,wm,xp|1|1|1|1|1", shop, ult, aw, wm, xp, st, 1.0) == in4::ParseResult::Consumed);
    assert(st.connected && st.hasXpCap && !st.xpVerMismatch && st.IsAdmin());

    assert(in4::HandleWireMessage("\x01IN4|XP1|7|48|203|12345|50000|8800|3|99999", shop, ult, aw, wm, xp, st, 1.1) == in4::ParseResult::Consumed);
    assert(st.xp.valid && st.xp.prestige == 48 && st.xp.level == 203 && st.xp.coins == 3 && st.xp.totalKills == 99999);
    assert(in4::HandleWireMessage("\x01IN4|XP2|7|2047|1023|8|8|7|6|2", shop, ult, aw, wm, xp, st, 1.2) == in4::ParseResult::Consumed);
    assert(st.xp.MaxHp() == 300 && st.xp.MaxAp() == 300 && st.xp.IsSkillUnlocked(10) && !st.xp.IsSkillEnabled(10));
    assert(st.xp.ShowTag() && st.xp.ShowBar() && st.xp.ShowLog() && st.xp.auraStyle == 6 && st.xp.gearStyle == 2);

    assert(in4::HandleWireMessage("\x01IN4|OPEN|xp", shop, ult, aw, wm, xp, st, 1.3) == in4::ParseResult::Consumed);
    assert(st.openRequested && st.openTarget == in4::PanelId::Xp);
    assert(in4::HandleWireMessage("\x01IN4|ACK|xp|1|0|49", shop, ult, aw, wm, xp, st, 1.4) == in4::ParseResult::Consumed);
    assert(st.toast.active && !st.toast.isError);

    assert(in4::EncodeXpCmd(1) == ".in4_cmd xp 1 0");
    assert(in4::EncodeXpCmd(4, 10) == ".in4_cmd xp 4 10");
    assert(in4::EncodeXpCmd(4, 11).empty());
    assert(in4::EncodeXpCmd(10, 6) == ".in4_cmd xp 10 6");
    assert(in4::EncodeSyncCmd("xp") == ".in4_cmd sync xp");
}

static void TestAdaptivePanelLayout() {
    struct Case { float w, h; };
    const Case cases[] = {
        { 1024.0f,  768.0f }, // 4:3
        { 1280.0f,  720.0f }, // 16:9
        { 1280.0f,  800.0f }, // 16:10
        { 1920.0f, 1080.0f }, // 16:9
        { 1920.0f, 1200.0f }, // 16:10
        { 2560.0f, 1440.0f }, // 16:9
        { 2560.0f, 1600.0f }, // 16:10
        { 2880.0f, 1800.0f }, // 16:10
        { 3440.0f, 1440.0f }, // 21:9 ultrawide
        { 3840.0f, 2160.0f }, // 4K 16:9
    };
    for (const auto& c : cases) {
        float x = 0, y = 0, w = 0, h = 0;
        in4::ComputeMainPanelRect(c.w, c.h, x, y, w, h);
        // Must stay inside viewport with centering
        assert(x >= 0.0f && y >= 0.0f);
        assert(x + w <= c.w && y + h <= c.h);
        assert(w / h <= 1.881f);
        // ~80% height on all standard aspect ratios
        assert(h >= c.h * 0.79f && h <= c.h * 0.81f);
        // Scale stays in safe readable range
        float sc = in4::ComputeUiScale(w, h);
        assert(sc >= 0.85f && sc <= 2.20f);
    }
    // 16:9 and 16:10 both get full ~82% width
    float x = 0, y = 0, w = 0, h = 0;
    in4::ComputeMainPanelRect(1920.0f, 1080.0f, x, y, w, h);
    assert(w >= 1570.0f && h >= 860.0f);
    in4::ComputeMainPanelRect(2880.0f, 1800.0f, x, y, w, h);
    assert(w >= 2358.0f && h >= 1436.0f);
    // 21:9 ultrawide gets aspect-capped cleanly instead of stretching 2820px wide
    in4::ComputeMainPanelRect(3440.0f, 1440.0f, x, y, w, h);
    assert(w <= 2170.0f);
}

static void TestCommandSecurityWhitelist() {
    // Allowed commands
    assert(in4::ValidateUniversalCommand("say rtv").allowed);
    assert(in4::ValidateUniversalCommand("say_team need ammo").allowed);
    assert(in4::ValidateUniversalCommand(".nom crossfire").allowed);
    assert(in4::ValidateUniversalCommand(".in4_ucmd act reload_menu").allowed);
    {
        auto r = in4::ValidateUniversalCommand("act:reload_menu");
        assert(r.allowed && r.sanitizedCmd == ".in4_ucmd act reload_menu");
    }
    {
        auto r = in4::ValidateUniversalCommand("act:give_kit alpha");
        assert(r.allowed && r.sanitizedCmd == ".in4_ucmd act give_kit alpha");
    }
    const char* safeZero[] = { "kill", "spectate", "drop", "dropammo", "dropsecammo",
                               "medic", "grenade", "takecover", "followme", "votemenu", "showscores" };
    for (const char* cmd : safeZero) {
        assert(in4::ValidateUniversalCommand(cmd).allowed);
    }

    // Denied commands
    const char* denied[] = {
        "", "   ", "say", "say   ", "kill now",
        "quit", "exit", "_restart", "disconnect", "connect 1.2.3.4", "retry",
        "bind f1 kill", "unbind f1", "unbindall", "alias x quit",
        "exec autoexec.cfg", "writecfg", "setinfo name foo", "name evil", "rate 1000",
        "rcon status", "rcon_password abc", "password abc",
        "cl_cmdrate 10", "gl_wireframe 2", "r_fullbright 1", "in4_ui_key F1", "motd_write x",
        ".sdiv_hello 1", ".sdiv_opt 0", ".SDIV_TEST", ".in4_hello 0", ".IN4_HELLO 1",
        "say hi;quit", "say \"quoted\"", "say line1\nquit", "say line1\rquit", "say a\tb",
        "act:bad;id", "act:bad/id", ".bad!name",
    };
    for (const char* cmd : denied) {
        assert(!in4::ValidateUniversalCommand(cmd).allowed);
    }

    // Oversized & NUL byte
    assert(!in4::ValidateUniversalCommand(std::string(161, 'a')).allowed);
    std::string withNul = "say hi";
    withNul.push_back('\0');
    withNul += "quit";
    assert(!in4::ValidateUniversalCommand(withNul).allowed);

    // Guarded input substitution
    {
        auto r = in4::BuildGuardedInputCommand("say nom {input}", "crossfire");
        assert(r.allowed && r.sanitizedCmd == "say nom crossfire");
    }
    assert(!in4::BuildGuardedInputCommand("say nom {input}", "crossfire;quit").allowed);
    assert(!in4::BuildGuardedInputCommand("say nom {input}", "a|b").allowed);
    assert(!in4::BuildGuardedInputCommand("say nom {input}", "   ").allowed);
    assert(!in4::BuildGuardedInputCommand("quit {input}", "now").allowed);
}

static void TestDynamicGlyphTracker() {
    in4::DynamicGlyphTracker tr;
    const uint16_t base[] = { 0x0020, 0x007E, 0 };
    tr.SeedBaseRanges(base);
    tr.SeedBaseUtf8("测试");
    assert(!tr.FeedUtf8("Hello 测试"));
    assert(!tr.HasPending());

    // Rare CJK + Japanese hiragana + Cyrillic
    assert(tr.FeedUtf8("龍あいПривет"));
    assert(tr.HasPending());
    assert(tr.PendingCount() == 9);

    // Malformed UTF-8 & 4-byte emoji (> U+FFFF) must be skipped safely
    std::string bad;
    bad.push_back(static_cast<char>(0xFF));
    bad.push_back(static_cast<char>(0xC0));
    bad.push_back(static_cast<char>(0xAF));
    bad += "\xF0\x9F\x98\x80"; // 😀
    assert(!tr.FeedUtf8(bad));

    auto ranges = tr.BuildPendingAndExtraRanges();
    assert(!ranges.empty() && ranges.back() == 0);
    assert((ranges.size() - 1) % 2 == 0);
    tr.CommitPending();
    assert(!tr.HasPending());
    assert(tr.ExtraBakedCount() == 9);
    assert(tr.RebuildCount() == 1);
    assert(!tr.FeedUtf8("龍あいПривет"));

    // ResetDynamic clears extras
    tr.ResetDynamic();
    assert(tr.ExtraBakedCount() == 0);
    assert(tr.FeedUtf8("龍"));

    // Cap guard
    std::string many;
    for (uint32_t cp = 0x4E00; cp < 0x7000; ++cp) {
        many.push_back(static_cast<char>(0xE0 | ((cp >> 12) & 0x0F)));
        many.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        many.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    }
    tr.ResetDynamic();
    tr.FeedUtf8(many);
    assert(tr.PendingCount() == in4::DynamicGlyphTracker::kMaxDynamicGlyphs);
}

static void TestUniversalCodecAndChunkCache() {
    // Known FNV-1a 32-bit vectors
    assert(in4::FormatHex8(in4::Fnv1a32("")) == "811c9dc5");
    assert(in4::FormatHex8(in4::Fnv1a32("hello")) == "4f9f2cab");

    // Base64URL UTF-8 round-trip
    const std::string utf8Sample = "你好世界 / In4 Universal! 12345";
    const std::string enc = in4::Base64UrlEncode(utf8Sample);
    assert(enc.find('+') == std::string::npos && enc.find('/') == std::string::npos && enc.find('=') == std::string::npos);
    std::string dec;
    assert(in4::Base64UrlDecode(enc, dec) && dec == utf8Sample);
    assert(!in4::Base64UrlDecode("bad$char", dec));

    // Manifest serialize -> chunk -> UMH / UMC / UMEND wire assembly
    in4::UniversalMenu src = in4::BuildBuiltinFallbackMenu();
    src.serverId = "unit_srv";
    const std::string raw = in4::SerializeUniversalManifest(src);
    const std::string hash = in4::FormatHex8(in4::Fnv1a32(raw));
    const std::string b64 = in4::Base64UrlEncode(raw);

    const size_t chunkSize = in4::kUChunkChars;
    const int totalChunks = static_cast<int>((b64.size() + chunkSize - 1) / chunkSize);

    in4::ShopCatalog emptyShop;
    in4::AppState st;
    const std::string umh = "\x01IN4|UMH|unit_srv|" + hash + "|" + std::to_string(raw.size())
                          + "|" + std::to_string(totalChunks) + "|3|0";
    assert(umh.size() <= in4::kWirePrefixLen + in4::kMaxPayload);
    assert(in4::HandleWireMessage(umh, emptyShop, st, 1.0) == in4::ParseResult::Consumed);
    assert(st.umenu.needsCacheLookup && !st.umenu.ready);

    for (int i = 0; i < totalChunks; ++i) {
        const size_t off = static_cast<size_t>(i) * chunkSize;
        const std::string part = b64.substr(off, chunkSize);
        const std::string umc = "\x01IN4|UMC|" + hash + "|" + std::to_string(i) + "|" + part;
        assert(umc.size() <= in4::kWirePrefixLen + in4::kMaxPayload);
        assert(in4::HandleWireMessage(umc, emptyShop, st, 1.1) == in4::ParseResult::Consumed);
    }
    assert(st.umenu.ready && st.umenu.newlyAssembled && !st.umenu.fromCache);
    assert(st.umenu.menu.pages.size() == src.pages.size());

    // Corrupt hash rejection
    {
        in4::UniversalTransferState badTr;
        badTr.BeginTransfer("unit_srv", "deadbeef", static_cast<int>(raw.size()), 1, 1, 0);
        assert(badTr.AcceptChunk("deadbeef", 0, b64));
        in4::UniversalMenu dummy;
        std::string outRaw, err;
        assert(!badTr.TryAssemble(dummy, outRaw, err));
    }

    // Disk cache save / hit / miss / path traversal rejection / clear
    const std::string cacheDir = "build-obj/test_umenu_cache";
    in4::ClearUniversalCache(cacheDir);
    assert(in4::SanitizeServerId("../evil").empty());
    assert(!in4::SaveUniversalCache(cacheDir, "../evil", hash, 3, 0, raw));
    assert(in4::SaveUniversalCache(cacheDir, "unit_srv", hash, 3, 0, raw));

    in4::UniversalMenu loadedMenu;
    std::string loadedRaw;
    assert(in4::LoadUniversalCache(cacheDir, "unit_srv", hash, static_cast<int>(raw.size()), loadedMenu, loadedRaw));
    assert(loadedRaw == raw && loadedMenu.serverId == "unit_srv");
    assert(!in4::LoadUniversalCache(cacheDir, "unit_srv", "00000000", static_cast<int>(raw.size()), loadedMenu, loadedRaw));
    assert(in4::ClearUniversalCache(cacheDir) == 1);
    std::error_code ec;
    std::filesystem::remove_all(cacheDir, ec);
}

static void TestUniversalIniAndDualModeFlow() {
    in4::UniversalMenu cfgMenu;
    std::string err;
    assert(in4::LoadUniversalConfigIniFromFile(IN4_UNIVERSAL_CFG_PATH, cfgMenu, err));
    assert(cfgMenu.serverId == "demo_universal");
    assert(cfgMenu.pages.size() >= 3);
    assert(cfgMenu.FindPage("general") != nullptr);
    assert(cfgMenu.FindPage("admin") != nullptr && cfgMenu.FindPage("admin")->adminOnly);

    // Universal mode HELLO (shopVer=0, ultVer=0, caps=umenu, admin=1)
    in4::ShopCatalog emptyShop;
    in4::AppState st;
    assert(in4::HandleWireMessage("\x01IN4|HELLO|2|0|umenu|0|1", emptyShop, st, 1.0) == in4::ParseResult::Consumed);
    assert(st.connected && st.hasUmenuCap && !st.HasIn4DeepCaps() && st.IsAdmin());
    assert(st.ActiveMode() == in4::UiMode::Universal);
    assert(!st.shopVerMismatch && !st.ultVerMismatch);

    // UMV + template expansion
    assert(in4::HandleWireMessage("\x01IN4|UMV|map|crossfire", emptyShop, st, 1.1) == in4::ParseResult::Consumed);
    assert(in4::HandleWireMessage("\x01IN4|UMV|players|4/8", emptyShop, st, 1.1) == in4::ParseResult::Consumed);
    assert(in4::ExpandUniversalVars("图:{map} 人:{players} 未知:{foo}", st.umenu.vars) == "图:crossfire 人:4/8 未知:---");

    // UMA toast + UMOPEN
    assert(in4::HandleWireMessage("\x01IN4|UMA|1|1|测试提示", emptyShop, st, 1.2) == in4::ParseResult::Consumed);
    assert(st.toast.active && st.toast.isWarn && st.toast.text == "测试提示");
    assert(in4::HandleWireMessage("\x01IN4|UMOPEN|general", emptyShop, st, 1.3) == in4::ParseResult::Consumed);
    assert(st.openRequested && st.openTarget == in4::PanelId::Universal && st.umenu.pendingOpenPage == "general");

    // UMVCLR & CLOSE|umenu
    assert(in4::HandleWireMessage("\x01IN4|UMVCLR", emptyShop, st, 1.4) == in4::ParseResult::Consumed);
    assert(st.umenu.vars.empty());
    assert(in4::HandleWireMessage("\x01IN4|CLOSE|umenu", emptyShop, st, 1.5) == in4::ParseResult::Consumed);
    assert(st.closeRequested);

    // Hybrid mode (In4 Deep + Universal)
    assert(in4::HandleWireMessage("\x01IN4|HELLO|2|1|buy,ult,umenu|1|0", emptyShop, st, 1.6) == in4::ParseResult::Consumed);
    assert(st.hasBuyCap && st.hasUltCap && st.hasUmenuCap && st.ActiveMode() == in4::UiMode::In4Deep);

    // Encoders
    assert(in4::EncodeUcmdHit("4f9f2cab") == ".in4_ucmd hit 4f9f2cab");
    assert(in4::EncodeUcmdHit("invalid").empty());
    assert(in4::EncodeUcmdPull("4f9f2cab", 5) == ".in4_ucmd pull 4f9f2cab 5");
    assert(in4::EncodeUcmdAct("reload_menu") == ".in4_ucmd act reload_menu");
    assert(in4::EncodeUcmdAct("bad;id").empty());
    assert(in4::EncodeUcmdSync() == ".in4_ucmd sync");
}

static void TestShowMenuParserAndConfig() {
    auto buildPkt = [](uint16_t bits, int8_t time, uint8_t more, const std::string& text) {
        std::vector<uint8_t> buf;
        buf.push_back(static_cast<uint8_t>(bits & 0xFF));
        buf.push_back(static_cast<uint8_t>((bits >> 8) & 0xFF));
        buf.push_back(static_cast<uint8_t>(time));
        buf.push_back(more);
        buf.insert(buf.end(), text.begin(), text.end());
        buf.push_back(0);
        return buf;
    };

    in4::ShowMenuState sm;
    // Multi-chunk ShowMenu with GoldSrc colors, right-align \R, and slot 10 (0.)
    const uint16_t mask = static_cast<uint16_t>((1u << 0) | (1u << 2) | (1u << 9)); // slots 1, 3, 10
    auto c1 = buildPkt(mask, 20, 1, "\\y选择目标\\w\n1. 玩家Alpha\\R[在线]\n");
    auto c2 = buildPkt(mask, 20, 0, "\\d2. 禁用选项\n\\w3. 玩家Beta\n\\r0. 退出");
    assert(in4::HandleShowMenuPacket(c1.data(), c1.size(), sm, 10.0));
    assert(!sm.active);
    assert(in4::HandleShowMenuPacket(c2.data(), c2.size(), sm, 10.0));
    assert(sm.active && sm.title == "选择目标");
    assert(sm.lines.size() == 4);
    assert(sm.lines[0].slot == 1 && sm.lines[0].selectable && sm.lines[0].rightText == "[在线]");
    assert(sm.lines[1].slot == 2 && !sm.lines[1].selectable && sm.lines[1].color == in4::ShowMenuColor::Dim);
    assert(sm.lines[2].slot == 3 && sm.lines[2].selectable);
    assert(sm.lines[3].slot == 10 && sm.lines[3].selectable && sm.lines[3].color == in4::ShowMenuColor::Red);
    assert(!sm.IsExpired(29.0) && sm.IsExpired(30.5));

    // Close packet (validSlots == 0)
    auto cls = buildPkt(0, 0, 0, "");
    assert(in4::HandleShowMenuPacket(cls.data(), cls.size(), sm, 12.0));
    assert(!sm.active);

    // MenuSelect encoder
    assert(in4::EncodeMenuSelectCmd(1) == "menuselect 1");
    assert(in4::EncodeMenuSelectCmd(10) == "menuselect 10");
    assert(in4::EncodeMenuSelectCmd(0).empty());
    assert(in4::EncodeMenuSelectCmd(11).empty());

    // UiConfig showmenu_ui persistence
    const std::string tmpCfg = "build-obj/test_sm_ui.cfg";
    in4::UiConfig cfg;
    cfg.takeoverShowMenu = false;
    assert(in4::SaveUiConfig(tmpCfg, cfg));
    in4::UiConfig loaded;
    assert(in4::LoadUiConfig(tmpCfg, loaded));
    assert(!loaded.takeoverShowMenu);
    std::remove(tmpCfg.c_str());
}

static void TestUniversalI18n() {
    auto hasNonAscii = [](const std::string& s) {
        for (unsigned char c : s) {
            if (c >= 0x80u) return true;
        }
        return false;
    };

    // 1. Inline bilingual syntax "中文;;English"
    assert(in4::LocalizeUniversalText("打开商店;;Open Shop", false) == "打开商店");
    assert(in4::LocalizeUniversalText("打开商店;;Open Shop", true) == "Open Shop");
    assert(in4::LocalizeUniversalText("仅英文;;", false) == "仅英文");
    assert(in4::LocalizeUniversalText("仅英文;;", true) == "仅英文");

    // 2. Bilingual section header cleaning
    assert(in4::LocalizeUniversalText("SERVER STATUS / 实时状态", true) == "SERVER STATUS");
    assert(in4::LocalizeUniversalText("SERVER STATUS / 实时状态", false) == "SERVER STATUS / 实时状态");
    assert(in4::LocalizeUniversalText("VOTING / 换图与投票", true) == "VOTING");
    assert(in4::LocalizeUniversalText("PLAYER MANAGEMENT / 官方玩家管理", true) == "PLAYER MANAGEMENT");

    // 3. Dynamic patterns
    assert(in4::LocalizeUniversalText("实时状态与基础指令（已安装 11 个插件）", true) == "Live status & essential commands (11 plugins loaded)");
    assert(in4::LocalizeUniversalText("插件独立功能页（共 17 条指令，支持搜索）", true) == "Dedicated plugin page (17 commands, searchable)");
    assert(in4::LocalizeUniversalText("管理员插件独立页（共 24 条指令，支持搜索）", true) == "Admin plugin page (24 commands, searchable)");
    assert(in4::LocalizeUniversalText("触发插件指令 !mycmd", true) == "Run plugin command !mycmd");
    assert(in4::LocalizeUniversalText("输入参数后执行 !setval", true) == "Enter args to run !setval");
    assert(in4::LocalizeUniversalText("执行 !ping", true) == "Run !ping");

    // 4. Every text field of server/in4_universal_menu.cfg must have ZERO leftover non-ASCII in EN mode.
    in4::UniversalMenu cfgMenu;
    std::string err;
    assert(in4::LoadUniversalConfigIniFromFile(IN4_UNIVERSAL_CFG_PATH, cfgMenu, err));
    auto checkClean = [&](const std::string& raw, const char* ctx) {
        if (raw.empty()) return;
        std::string en = in4::LocalizeUniversalText(raw, true);
        if (hasNonAscii(en)) {
            std::cerr << "[I18N LEFTOVER] " << ctx << ": raw='" << raw << "' -> en='" << en << "'\n";
            assert(false);
        }
    };
    checkClean(cfgMenu.title, "menu.title");
    checkClean(cfgMenu.subtitle, "menu.subtitle");
    checkClean(cfgMenu.badge, "menu.badge");
    checkClean(cfgMenu.footerHint, "menu.footerHint");
    for (const auto& pg : cfgMenu.pages) {
        checkClean(pg.kicker, "pg.kicker");
        checkClean(pg.title, "pg.title");
        checkClean(pg.desc, "pg.desc");
        checkClean(pg.cmdHint, "pg.cmdHint");
        for (const auto& sec : pg.sections) {
            checkClean(sec.title, "sec.title");
            for (const auto& it : sec.items) {
                checkClean(it.label, "it.label");
                checkClean(it.sub, "it.sub");
                if (it.kind == in4::UniversalItemKind::Input || it.kind == in4::UniversalItemKind::Kpi || it.kind == in4::UniversalItemKind::Map) {
                    checkClean(it.extra, "it.extra");
                }
            }
        }
    }
}

static void TestIn4DeepCatalogI18n() {
    auto hasNonAscii = [](const std::string& s) {
        for (unsigned char c : s) {
            if (c >= 0x80u) return true;
        }
        return false;
    };
    auto checkClean = [&](const std::string& raw, const char* ctx) {
        if (raw.empty()) return;
        std::string en = in4::TranslateIn4Text(raw, true);
        if (hasNonAscii(en)) {
            std::cerr << "[IN4 I18N LEFTOVER] " << ctx << ": raw='" << raw << "' -> en='" << en << "'\n";
            assert(false);
        }
    };

    // Dynamic toast patterns + bilingual header cleaning
    assert(in4::TranslateIn4Text("已购买: M16 突击步枪+榴弹", true) == "Bought: M16 Rifle + GL");
    assert(in4::TranslateIn4Text("已装备 撬棍 大招: 黑山剑圣", true) == "Equipped Crowbar Ult: Blade Master");
    assert(in4::TranslateIn4Text("FORTUNE & MOVEMENT / 幸运骰子与机动传送", true) == "FORTUNE & MOVEMENT");
    assert(in4::TranslateIn4Text("已购买: M16 突击步枪+榴弹", false) == "已购买: M16 突击步枪+榴弹");

    // Verify all 7 JSON catalogs have ZERO leftover non-ASCII bytes in EN mode
    std::string err;
    in4::ShopCatalog shop;
    assert(in4::LoadShopCatalogFromFile(IN4_CATALOG_PATH, shop, err));
    for (const auto& c : shop.categories) checkClean(c.name, "shop.cat");
    for (const auto& it : shop.items) {
        checkClean(it.name, "shop.item.name");
        checkClean(it.ammo, "shop.item.ammo");
        checkClean(it.tag, "shop.item.tag");
    }

    in4::UltCatalog ult;
    assert(in4::LoadUltCatalogFromFile(IN4_ULT_CATALOG_PATH, ult, err));
    for (const auto& g : ult.guns) {
        checkClean(g.name, "ult.gun.name");
        checkClean(g.groupName, "ult.gun.group");
        for (const auto& u : g.ults) {
            checkClean(u.name, "ult.name");
            checkClean(u.brief, "ult.brief");
        }
    }

    in4::AwCatalog aw;
    assert(in4::LoadAwCatalogFromFile(IN4_AW_CATALOG_PATH, aw, err));
    for (const auto& g : aw.guns) {
        checkClean(g.name, "aw.gun.name");
        checkClean(g.crown, "aw.gun.crown");
        for (const auto& st : g.stages) checkClean(st, "aw.stage");
    }

    in4::WmCatalog wm;
    assert(in4::LoadWmCatalogFromFile(IN4_WM_CATALOG_PATH, wm, err));
    for (const auto& sk : wm.skills) {
        checkClean(sk.name, "wm.skill.name");
        checkClean(sk.detail, "wm.skill.detail");
        for (const auto& g : sk.guns) checkClean(g, "wm.skill.gun");
    }
    for (const auto& s : wm.fxLabels) checkClean(s, "wm.fxLabel");
    for (const auto& s : wm.fxPresets) checkClean(s, "wm.fxPreset");
    for (const auto& s : wm.fxSkins) checkClean(s, "wm.fxSkin");
    for (const auto& s : wm.milestones) checkClean(s, "wm.milestone");
    for (const auto& s : wm.gunNames) checkClean(s, "wm.gunName");

    in4::XpCatalog xp;
    assert(in4::LoadXpCatalogFromFile(IN4_XP_CATALOG_PATH, xp, err));
    for (const auto& sk : xp.skills) {
        checkClean(sk.shortName, "xp.skill.short");
        checkClean(sk.brief, "xp.skill.brief");
    }
    for (const auto& s : xp.auras) checkClean(s, "xp.aura");

    in4::MapCatalog mc;
    assert(in4::LoadMapCatalogFromFile(IN4_MAPS_CATALOG_PATH, mc, err));
    for (const auto& c : mc.categories) checkClean(c.name, "maps.cat");

    in4::FarmCatalog fc;
    assert(in4::LoadFarmCatalogFromFile(IN4_FARM_CATALOG_PATH, fc, err));
    for (const auto& s : fc.features) checkClean(s, "farm.feature");
    for (const auto& s : fc.tuning) checkClean(s, "farm.tuning");
    for (const auto& s : fc.traits) checkClean(s, "farm.trait");
    for (const auto& ev : fc.events) {
        checkClean(ev.name, "farm.event.name");
        checkClean(ev.desc, "farm.event.desc");
    }

    // ACK/toast coverage
    for (int c = 0; c <= 12; ++c) {
        checkClean(in4::AckCodeToText(c), "ack.buy");
        checkClean(in4::UltAckCodeToText(c), "ack.ult");
        checkClean(in4::AwAckCodeToText(c), "ack.aw");
        checkClean(in4::WmAckCodeToText(c), "ack.wm");
        checkClean(in4::XpAckCodeToText(c), "ack.xp");
        checkClean(in4::FarmAckCodeToText(c), "ack.farm");
        checkClean(in4::PadmAckCodeToText(c), "ack.padm");
    }
}

int main() {
    TestIsolationAndIgnored();
    TestUtf8SafeTruncation();
    TestConfigPersistence();
    TestCatalogAndProtocolV2Flow();
    TestAwCatalogAndProtocolV3Flow();
    TestWmCatalogAndProtocolV4Flow();
    TestXpCatalogAndProtocolV5Flow();
    TestCommandSecurityWhitelist();
    TestDynamicGlyphTracker();
    TestUniversalCodecAndChunkCache();
    TestUniversalIniAndDualModeFlow();
    TestShowMenuParserAndConfig();
    {
        in4::MapCatalog mc;
        std::string err;
        assert(in4::LoadMapCatalogFromFile(IN4_MAPS_CATALOG_PATH, mc, err));
        assert(mc.maps.size() == 506);
        int hlCount = 0;
        for (const auto& m : mc.maps) {
            if (m.cat == 9) ++hlCount;
        }
        assert(hlCount == 35);
    }
    {
        in4::FarmCatalog fc;
        in4::ShopCatalog shop; in4::AppState st;
        std::string err;
        assert(in4::LoadFarmCatalogFromFile(IN4_FARM_CATALOG_PATH, fc, err));
        assert(fc.features.size() == 15 && fc.tuning.size() == 7 && fc.traits.size() == 50 && fc.events.size() == 12);
        for (int i = 0; i < 12; ++i) {
            assert(fc.events[static_cast<size_t>(i)].id == i + 1);
        }
        assert(in4::HandleWireMessage("\x01IN4|FM1|3|2|1|1|100|32767|95|0|0", shop, st, 1.0) == in4::ParseResult::Consumed);
        assert(st.farm.valid && st.farm.mode == 2 && st.farm.tuned && st.farm.farmPct == 100 && st.farm.IsOptOn(14) && st.farm.IsTraitOn(50));
        assert(in4::HandleWireMessage("\x01IN4|FM2|3|18|40|22|150|1|2|1|0|3|5|12|14|420|2048", shop, st, 1.1) == in4::ParseResult::Consumed);
        assert(st.farm.live == 18 && st.farm.cap == 40 && st.farm.blood && st.farm.peakMs == 14 && st.farm.entCur == 420);
        assert(in4::EncodeFarmCmd(1, 3) == ".in4_cmd farm 1 3");
        assert(in4::EncodeFarmCmd(7, 50) == ".in4_cmd farm 7 50");
        assert(in4::EncodeFarmCmd(7, 51).empty());
        assert(in4::EncodeSyncCmd("farm") == ".in4_cmd sync farm");
        assert(in4::HandleWireMessage("\x01IN4|PLRS|7", shop, st, 1.2) == in4::ParseResult::Consumed);
        assert(in4::HandleWireMessage("\x01IN4|PLR|1|Alpha", shop, st, 1.2) == in4::ParseResult::Consumed);
        assert(in4::HandleWireMessage("\x01IN4|PLR|3|Beta", shop, st, 1.2) == in4::ParseResult::Consumed);
        assert(st.farm.onlinePlayersSeq == 7 && st.farm.onlinePlayers.size() == 2);
        assert(st.farm.onlinePlayers[0].slot == 1 && st.farm.onlinePlayers[0].name == "Alpha");
        assert(st.farm.onlinePlayers[1].slot == 3 && st.farm.onlinePlayers[1].name == "Beta");
        assert(in4::HandleWireMessage("\x01IN4|PLRS|8", shop, st, 1.3) == in4::ParseResult::Consumed);
        assert(st.farm.onlinePlayersSeq == 8 && st.farm.onlinePlayers.empty());

        // PADM live target snapshots (ADM1 / ADMW / ADMA / ACK|padm) & encoders
        assert(in4::HandleWireMessage("\x01IN4|ADM1|12|1|51|186|42|250000|8|7", shop, st, 1.4) == in4::ParseResult::Consumed);
        assert(st.farm.target.valid && st.farm.target.slot == 1 && st.farm.target.prestige == 51 && st.farm.target.level == 186);
        assert(st.farm.target.coins == 42 && st.farm.target.money == 250000 && st.farm.target.hpTier == 8 && st.farm.target.apTier == 7);
        assert(in4::HandleWireMessage("\x01IN4|ADMW|12|1|100,80,50,10,0,0,0,0,0,0,0,0,0,0,0,0,25,100", shop, st, 1.4) == in4::ParseResult::Consumed);
        assert(st.farm.target.hasWm && st.farm.target.wmLv[0] == 100 && st.farm.target.wmLv[1] == 80 && st.farm.target.wmLv[17] == 100);
        assert(in4::HandleWireMessage("\x01IN4|ADMA|12|1|5321000000000000000000000005", shop, st, 1.4) == in4::ParseResult::Consumed);
        assert(st.farm.target.hasAw && st.farm.target.awRank[0] == 5 && st.farm.target.awRank[1] == 3 && st.farm.target.awRank[27] == 5);
        assert(in4::HandleWireMessage("\x01IN4|ACK|padm|1|6|1", shop, st, 1.5) == in4::ParseResult::Consumed);
        assert(st.toast.active && !st.toast.isError);
        assert(in4::HandleWireMessage("\x01IN4|ADM1|0|0|0|0|0|0|0|0", shop, st, 1.6) == in4::ParseResult::Consumed);
        assert(!st.farm.target.valid && st.farm.target.slot == 0);

        assert(in4::EncodePadmInspect(1) == ".in4_cmd padm inspect 1");
        assert(in4::EncodePadmInspect(33).empty());
        assert(in4::EncodePadmXpSet(1, 200, 10) == ".in4_cmd padm xp_set 1 200 10");
        assert(in4::EncodePadmXpSet(0, 200, 10).empty());
        assert(in4::EncodePadmXpAdd(1, 50000) == ".in4_cmd padm xp_add 1 50000");
        assert(in4::EncodePadmCoinSet(1, 20) == ".in4_cmd padm coin_set 1 20");
        assert(in4::EncodePadmCoinAdd(1, -5) == ".in4_cmd padm coin_add 1 -5");
        assert(in4::EncodePadmCoinAdd(1, 0).empty());
        assert(in4::EncodePadmXpReset(1) == ".in4_cmd padm xp_reset 1");
        assert(in4::EncodePadmMoneySet(1, 500000) == ".in4_cmd padm money_set 1 500000");
        assert(in4::EncodePadmMoneyAdd(0, 100000) == ".in4_cmd padm money_add 0 100000");
        assert(in4::EncodePadmWmSet(1, 2, 75) == ".in4_cmd padm wm_set 1 2 75");
        assert(in4::EncodePadmWmSet(0, 0, 100) == ".in4_cmd padm wm_set 0 0 100");
        assert(in4::EncodePadmWmSet(1, 19, 100).empty());
        assert(in4::EncodePadmAwSet(1, -1, 5) == ".in4_cmd padm aw_set 1 -1 5");
        assert(in4::EncodePadmAwSet(1, 28, 5).empty());
        assert(in4::EncodePadmUltOp(1, 1) == ".in4_cmd padm ult_op 1 1");
        assert(in4::EncodePadmUltOp(0, 9).empty());
        assert(in4::EncodePadmHeal(0) == ".in4_cmd padm heal 0");
    }
    TestAdaptivePanelLayout();
    TestUniversalI18n();
    TestIn4DeepCatalogI18n();
    std::cout << "in4_protocol_tests (v3.0.0-universal): ALL PASSED\n";
    return 0;
}
