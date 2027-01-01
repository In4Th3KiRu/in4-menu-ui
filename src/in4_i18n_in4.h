#pragma once
#include <string>
#include <string_view>

namespace in4 {

// Translates In4 Deep Mode catalog, ACK/toast, and bilingual header text
// according to the active UI language.
//   - If !english or raw is pure ASCII: return raw unchanged.
//   - Exact dictionary covers 100% of shop/ult/aw/wm/xp/maps/farm v1 JSON
//     catalog strings and in4_net.cpp ACK toast messages.
//   - Dynamic patterns handle "已购买: <item>" and "已装备 <gun> 大招: <ult>".
//   - Bilingual header cleaner turns "ENGLISH / 中文" into "ENGLISH".
std::string TranslateIn4Text(std::string_view raw, bool english);

} // namespace in4
