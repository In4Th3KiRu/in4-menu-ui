#include "catalog_loader.h"
#include "in4_net.h"
#include <cassert>
#include <iostream>
#include <string>

#ifndef IN4_CATALOG_PATH
#define IN4_CATALOG_PATH "catalog/shop_v1.json"
#endif

static void TestIsolationAndIgnored() {
    in4::ShopCatalog cat;
    in4::AppState st;
    // ProjectSvenDivision prefix MUST be ignored and passed through!
    assert(in4::HandleWireMessage("\x01SDIV|HELLO|2|In4 DarkRealm|dmg,panel,widgets", cat, st, 1.0) == in4::ParseResult::Ignored);
    assert(in4::HandleWireMessage("plain console text", cat, st, 1.0) == in4::ParseResult::Ignored);
    assert(!st.connected);
}

static void TestUtf8SafeTruncation() {
    // Each Chinese char is 3 bytes in UTF-8: 4 chars = 12 bytes
    const std::string s = "\xE9\xBB\x91\xE5\xB1\xB1\xE5\x95\x86\xE5\xBA\x97";
    assert(in4::TruncateUtf8(s, 5).size() == 3);
    assert(in4::TruncateUtf8(s, 6).size() == 6);
    assert(in4::TruncateUtf8(s, 10).size() == 9);
    assert(in4::TruncateUtf8(s, 12).size() == 12);
}

static void TestCatalogAndProtocolFlow() {
    in4::ShopCatalog cat;
    std::string err;
    assert(in4::LoadShopCatalogFromFile(IN4_CATALOG_PATH, cat, err));
    assert(cat.catalogVer == 1);
    assert(cat.protoVer == 1);
    assert(cat.defaultHotkey == "O");
    assert(cat.items.size() == in4::kShopItemCount);

    const auto* itAll = cat.FindById("all");
    const auto* itFull = cat.FindById("full");
    assert(itAll && itAll->price == 3000 && itAll->idx == 20);
    assert(itFull && itFull->price == 10000 && itFull->idx == 21);

    in4::AppState st;
    assert(in4::HandleWireMessage("\x01IN4|HELLO|1|1|buy", cat, st, 1.0) == in4::ParseResult::Consumed);
    assert(st.connected && st.hasBuyCap && !st.shopVerMismatch);

    assert(in4::HandleWireMessage("\x01IN4|BUY|1|200000|3|300|0", cat, st, 1.1) == in4::ParseResult::Consumed);
    assert(st.buy.valid && st.buy.money == 200000 && st.buy.HasBounty() && st.buy.IsAlive() && !st.buy.HasLast());
    assert(st.buy.maxAp == 300);
    assert(st.buy.FinalPrice(3000) == 2400);

    assert(in4::HandleWireMessage("\x01IN4|ACK|buy|1|0|20|197600", cat, st, 1.2) == in4::ParseResult::Consumed);
    assert(st.buy.money == 197600 && st.toast.active && !st.toast.isError);

    assert(in4::HandleWireMessage("\x01IN4|OPEN|buy", cat, st, 1.3) == in4::ParseResult::Consumed);
    assert(st.openRequested);
    assert(in4::HandleWireMessage("\x01IN4|CLOSE|*", cat, st, 1.4) == in4::ParseResult::Consumed);
    assert(st.closeRequested);

    // Oversized payload rejected cleanly
    std::string tooLong = std::string(in4::kWirePrefix, in4::kWirePrefixLen) + std::string(in4::kMaxPayload + 1, 'A');
    assert(in4::HandleWireMessage(tooLong, cat, st, 1.5) == in4::ParseResult::ConsumedBad);

    // Version mismatch triggers fallback warning state
    assert(in4::HandleWireMessage("\x01IN4|HELLO|1|99|buy", cat, st, 1.6) == in4::ParseResult::Consumed);
    assert(st.shopVerMismatch);

    // Encoders
    assert(in4::EncodeHelloCmd(true) == ".in4_hello 1 1");
    assert(in4::EncodeBuyCmd(20) == ".in4_cmd buy 20");
    assert(in4::EncodeBuyCmd(98) == ".in4_cmd buy 98");
    assert(in4::EncodeBuyCmd(99) == ".in4_cmd buy 99");
    assert(in4::EncodeBuyCmd(0).empty());
    assert(in4::EncodeBuyCmd(50).empty());
    assert(in4::EncodeSyncCmd("buy") == ".in4_cmd sync buy");
}

int main() {
    TestIsolationAndIgnored();
    TestUtf8SafeTruncation();
    TestCatalogAndProtocolFlow();
    std::cout << "in4_protocol_tests: ALL PASSED\n";
    return 0;
}
