#pragma once
#include <string>

namespace in4 {

struct UiConfig {
    bool  blurEnabled      = true;
    float glassAlpha       = 0.60f;
    std::string hotkey     = "O";
    bool  takeoverShowMenu = true;
    bool  englishUi        = false; // default: Chinese (zh)
};

bool LoadUiConfig(const std::string& path, UiConfig& out);
bool SaveUiConfig(const std::string& path, const UiConfig& cfg);

} // namespace in4
