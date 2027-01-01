#pragma once
#include <string>
#include <string_view>

namespace in4 {

// Translates Universal Menu display text according to the active UI language.
// Priority:
//   1. Inline bilingual syntax "中文;;English" (works for any custom server .cfg)
//   2. If !english: return raw text as-is
//   3. Exact English lookup dictionary for built-in/scanned plugin templates
//   4. Dynamic pattern translator (e.g. "已安装 N 个插件", "触发插件指令 <cmd>")
//   5. Bilingual section header cleaner ("ENGLISH / 中文" -> "ENGLISH")
//   6. Fallback: return raw text unchanged
std::string LocalizeUniversalText(std::string_view raw, bool english);

} // namespace in4
