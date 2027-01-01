#include "in4_config.h"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <fstream>
#include <sstream>

namespace in4 {

namespace {

std::string Trim(const std::string& s) {
    size_t a = 0;
    while (a < s.size() && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    size_t b = s.size();
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return s.substr(a, b - a);
}

std::string ToUpper(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::toupper(c));
    });
    return s;
}

} // namespace

bool LoadUiConfig(const std::string& path, UiConfig& out) {
    std::ifstream ifs(path);
    if (!ifs.is_open()) return false;

    std::string line;
    while (std::getline(ifs, line)) {
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = Trim(line.substr(0, eq));
        std::string val = Trim(line.substr(eq + 1));
        if (key == "blur") {
            out.blurEnabled = (val != "0" && val != "false");
        } else if (key == "glass_alpha") {
            try {
                float a = std::stof(val);
                out.glassAlpha = std::clamp(a, 0.35f, 0.90f);
            } catch (...) {}
        } else if (key == "hotkey") {
            std::string u = ToUpper(val);
            if (!u.empty() && u != "HOME") {
                out.hotkey = u;
            }
        } else if (key == "showmenu_ui") {
            out.takeoverShowMenu = (val != "0" && val != "false");
        } else if (key == "lang") {
            std::string u = ToUpper(val);
            out.englishUi = (u == "EN" || u == "ENGLISH" || u == "1" || u == "TRUE");
        }
    }
    return true;
}

bool SaveUiConfig(const std::string& path, const UiConfig& cfg) {
    std::ofstream ofs(path, std::ios::trunc | std::ios::binary);
    if (!ofs.is_open()) return false;
    std::string hk = ToUpper(cfg.hotkey);
    if (hk.empty() || hk == "HOME") hk = "O";
    char alphaBuf[16];
    std::snprintf(alphaBuf, sizeof(alphaBuf), "%.2f", std::clamp(cfg.glassAlpha, 0.35f, 0.90f));
    ofs << "blur=" << (cfg.blurEnabled ? "1" : "0") << "\n"
        << "glass_alpha=" << alphaBuf << "\n"
        << "hotkey=" << hk << "\n"
        << "showmenu_ui=" << (cfg.takeoverShowMenu ? "1" : "0") << "\n"
        << "lang=" << (cfg.englishUi ? "en" : "zh") << "\n";
    return ofs.good();
}

} // namespace in4
