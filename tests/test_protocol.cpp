#include "catalog_loader.h"
#include "in4_config.h"
#include "in4_net.h"
#include "shd_layout.h"
#include <cassert>
#include <cstdio>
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
    cfg.blurEnabled = false;
    cfg.glassAlpha = 0.72f;
    cfg.hotkey = "HOME"; // MUST be rejected and coerced to "O"
    assert(in4::SaveUiConfig(tmpPath, cfg));

    in4::UiConfig loaded;
    assert(in4::LoadUiConfig(tmpPath, loaded));
    assert(loaded.blurEnabled == false);
    assert(loaded.glassAlpha > 0.71f && loaded.glassAlpha < 0.73f);
    assert(loaded.hotkey == "O");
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
    assert(itAll && itAll->price == 3000 && itAll->idx == 20);
    assert(itFull && itFull->price == 10000 && itFull->idx == 21);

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

int main() {
    TestIsolationAndIgnored();
    TestUtf8SafeTruncation();
    TestConfigPersistence();
    TestCatalogAndProtocolV2Flow();
    TestAwCatalogAndProtocolV3Flow();
    TestWmCatalogAndProtocolV4Flow();
    TestXpCatalogAndProtocolV5Flow();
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
    std::cout << "in4_protocol_tests (v2.8.0): ALL PASSED\n";
    return 0;
}
