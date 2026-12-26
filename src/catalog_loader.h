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

bool LoadWmCatalogFromJson(const std::string& jsonText, WmCatalog& out, std::string& errOut);
bool LoadWmCatalogFromFile(const std::string& path, WmCatalog& out, std::string& errOut);

bool LoadXpCatalogFromJson(const std::string& jsonText, XpCatalog& out, std::string& errOut);
bool LoadXpCatalogFromFile(const std::string& path, XpCatalog& out, std::string& errOut);

bool LoadMapCatalogFromJson(const std::string& jsonText, MapCatalog& out, std::string& errOut);
bool LoadMapCatalogFromFile(const std::string& path, MapCatalog& out, std::string& errOut);

bool LoadFarmCatalogFromJson(const std::string& jsonText, FarmCatalog& out, std::string& errOut);
bool LoadFarmCatalogFromFile(const std::string& path, FarmCatalog& out, std::string& errOut);

} // namespace in4
