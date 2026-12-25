#pragma once
#include "in4_state.h"
#include <string>

namespace in4 {

bool LoadShopCatalogFromJson(const std::string& jsonText, ShopCatalog& out, std::string& errOut);
bool LoadShopCatalogFromFile(const std::string& path, ShopCatalog& out, std::string& errOut);

} // namespace in4
