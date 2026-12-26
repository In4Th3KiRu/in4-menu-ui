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
    TestAdaptivePanelLayout();
    std::cout << "in4_protocol_tests (v2.1.0): ALL PASSED\n";
    return 0;
}
