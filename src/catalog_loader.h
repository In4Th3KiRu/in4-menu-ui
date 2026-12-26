#pragma once
#include "in4_state.h"
#include <string>

namespace in4 {

bool LoadShopCatalogFromJson(const std::string& jsonText, ShopCatalog& out, std::string& errOut);
bool LoadShopCatalogFromFile(const std::string& path, ShopCatalog& out, std::string& errOut);

bool LoadUltCatalogFromJson(const std::string& jsonText, UltCatalog& out, std::string& errOut);
bool LoadUltCatalogFromFile(const std::string& path, UltCatalog& out, std::string& errOut);

bool LoadAwCatalogFromJson(const std::string& jsonText, AwCatalog& out, std::string& errOut);
bool LoadAwCatalogFromFile(const std::string& path, AwCatalog& out, std::string& errOut);

} // namespace in4
