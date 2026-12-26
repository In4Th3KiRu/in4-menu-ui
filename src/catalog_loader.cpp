#include "catalog_loader.h"
#include <cctype>
#include <cstdint>
#include <fstream>
#include <map>
#include <sstream>
#include <variant>

namespace in4 {

namespace {

struct JsonValue {
    using Object = std::map<std::string, JsonValue>;
    using Array  = std::vector<JsonValue>;
    std::variant<std::nullptr_t, bool, int64_t, std::string, Array, Object> data = nullptr;

    bool IsObject() const noexcept { return std::holds_alternative<Object>(data); }
    bool IsArray()  const noexcept { return std::holds_alternative<Array>(data); }
    bool IsString() const noexcept { return std::holds_alternative<std::string>(data); }
    bool IsInt()    const noexcept { return std::holds_alternative<int64_t>(data); }
    bool IsBool()   const noexcept { return std::holds_alternative<bool>(data); }

    const Object& AsObject() const { return std::get<Object>(data); }
    const Array&  AsArray()  const { return std::get<Array>(data); }
    const std::string& AsString() const { return std::get<std::string>(data); }
    int64_t AsInt() const { return std::get<int64_t>(data); }
    bool AsBool()   const noexcept { return std::get<bool>(data); }

    const JsonValue* Get(const char* key) const noexcept {
        if (!IsObject()) return nullptr;
        const auto& obj = AsObject();
        auto it = obj.find(key);
        return (it == obj.end()) ? nullptr : &it->second;
    }
};

class JsonParser {
public:
    explicit JsonParser(std::string_view s) : s_(s) {}

    bool Parse(JsonValue& out, std::string& err) {
        SkipWs();
        if (!ParseValue(out, err)) return false;
        SkipWs();
        if (pos_ != s_.size()) {
            err = "Unexpected trailing characters at pos " + std::to_string(pos_);
            return false;
        }
        return true;
    }

private:
    std::string_view s_;
    size_t pos_ = 0;

    void SkipWs() noexcept {
        while (pos_ < s_.size() && std::isspace(static_cast<unsigned char>(s_[pos_]))) {
            ++pos_;
        }
    }

    bool Consume(char c) noexcept {
        if (pos_ < s_.size() && s_[pos_] == c) {
            ++pos_;
            return true;
        }
        return false;
    }

    bool ParseString(std::string& out, std::string& err) {
        if (!Consume('"')) { err = "Expected '\"'"; return false; }
        out.clear();
        while (pos_ < s_.size()) {
            char c = s_[pos_++];
            if (c == '"') return true;
            if (c == '\\') {
                if (pos_ >= s_.size()) { err = "Truncated escape"; return false; }
                char esc = s_[pos_++];
                switch (esc) {
                    case '"':  out.push_back('"'); break;
                    case '\\': out.push_back('\\'); break;
                    case '/':  out.push_back('/'); break;
                    case 'b':  out.push_back('\b'); break;
                    case 'f':  out.push_back('\f'); break;
                    case 'n':  out.push_back('\n'); break;
                    case 'r':  out.push_back('\r'); break;
                    case 't':  out.push_back('\t'); break;
                    default:   err = "Unsupported escape sequence"; return false;
                }
            } else {
                out.push_back(c);
            }
        }
        err = "Unterminated string";
        return false;
    }

    bool ParseInt(int64_t& out, std::string& err) {
        size_t start = pos_;
        if (pos_ < s_.size() && s_[pos_] == '-') ++pos_;
        if (pos_ >= s_.size() || !std::isdigit(static_cast<unsigned char>(s_[pos_]))) {
            err = "Expected digit at pos " + std::to_string(pos_);
            return false;
        }
        while (pos_ < s_.size() && std::isdigit(static_cast<unsigned char>(s_[pos_]))) ++pos_;
        std::string num(s_.substr(start, pos_ - start));
        try {
            out = std::stoll(num);
        } catch (...) {
            err = "Integer overflow";
            return false;
        }
        return true;
    }

    bool ParseArray(JsonValue& out, std::string& err) {
        if (!Consume('[')) { err = "Expected '['"; return false; }
        JsonValue::Array arr;
        SkipWs();
        if (Consume(']')) { out.data = std::move(arr); return true; }
        while (true) {
            SkipWs();
            JsonValue elem;
            if (!ParseValue(elem, err)) return false;
            arr.push_back(std::move(elem));
            SkipWs();
            if (Consume(']')) break;
            if (!Consume(',')) { err = "Expected ',' or ']'"; return false; }
        }
        out.data = std::move(arr);
        return true;
    }

    bool ParseObject(JsonValue& out, std::string& err) {
        if (!Consume('{')) { err = "Expected '{'"; return false; }
        JsonValue::Object obj;
        SkipWs();
        if (Consume('}')) { out.data = std::move(obj); return true; }
        while (true) {
            SkipWs();
            std::string key;
            if (!ParseString(key, err)) return false;
            SkipWs();
            if (!Consume(':')) { err = "Expected ':'"; return false; }
            SkipWs();
            JsonValue val;
            if (!ParseValue(val, err)) return false;
            obj[std::move(key)] = std::move(val);
            SkipWs();
            if (Consume('}')) break;
            if (!Consume(',')) { err = "Expected ',' or '}'"; return false; }
        }
        out.data = std::move(obj);
        return true;
    }

    bool ParseValue(JsonValue& out, std::string& err) {
        if (pos_ >= s_.size()) { err = "Unexpected EOF"; return false; }
        char c = s_[pos_];
        if (c == '{') return ParseObject(out, err);
        if (c == '[') return ParseArray(out, err);
        if (c == '"') {
            std::string str;
            if (!ParseString(str, err)) return false;
            out.data = std::move(str);
            return true;
        }
        if (c == '-' || std::isdigit(static_cast<unsigned char>(c))) {
            int64_t n = 0;
            if (!ParseInt(n, err)) return false;
            out.data = n;
            return true;
        }
        if (s_.substr(pos_, 4) == "true")  { pos_ += 4; out.data = true; return true; }
        if (s_.substr(pos_, 5) == "false") { pos_ += 5; out.data = false; return true; }
        if (s_.substr(pos_, 4) == "null")  { pos_ += 4; out.data = nullptr; return true; }
        err = "Unexpected character at pos " + std::to_string(pos_);
        return false;
    }
};

std::string ReadWholeFile(const std::string& path, bool& ok) {
    std::ifstream ifs(path, std::ios::binary);
    if (!ifs.is_open()) { ok = false; return {}; }
    std::ostringstream oss;
    oss << ifs.rdbuf();
    ok = true;
    return oss.str();
}

} // namespace

bool LoadShopCatalogFromJson(const std::string& jsonText, ShopCatalog& out, std::string& errOut) {
    JsonValue root;
    JsonParser parser(jsonText);
    if (!parser.Parse(root, errOut)) return false;
    if (!root.IsObject()) { errOut = "Catalog root must be JSON object"; return false; }

    ShopCatalog cat;
    const auto* vVer = root.Get("catalog_ver");
    const auto* vProto = root.Get("proto_ver");
    const auto* vItems = root.Get("items");
    if (!vVer || !vVer->IsInt() || !vProto || !vProto->IsInt() || !vItems || !vItems->IsArray()) {
        errOut = "Missing required fields: catalog_ver / proto_ver / items";
        return false;
    }
    cat.catalogVer = static_cast<int>(vVer->AsInt());
    cat.protoVer = static_cast<int>(vProto->AsInt());

    if (const auto* vKey = root.Get("default_hotkey"); vKey && vKey->IsString()) {
        cat.defaultHotkey = vKey->AsString();
    }

    if (const auto* vCats = root.Get("categories"); vCats && vCats->IsArray()) {
        for (const auto& entry : vCats->AsArray()) {
            const auto* id = entry.Get("id");
            const auto* name = entry.Get("name");
            if (!id || !id->IsInt() || !name || !name->IsString()) continue;
            cat.categories.push_back(ShopCategory{ static_cast<int>(id->AsInt()), name->AsString() });
        }
    }

    for (const auto& entry : vItems->AsArray()) {
        const auto* vIdx   = entry.Get("idx");
        const auto* vId    = entry.Get("id");
        const auto* vName  = entry.Get("name");
        const auto* vPrice = entry.Get("price");
        const auto* vCat   = entry.Get("cat");
        if (!vIdx || !vIdx->IsInt() || !vId || !vId->IsString() || !vName || !vName->IsString()
            || !vPrice || !vPrice->IsInt() || !vCat || !vCat->IsInt()) {
            errOut = "Malformed item entry in catalog";
            return false;
        }
        ShopItem item;
        item.idx   = static_cast<int>(vIdx->AsInt());
        item.id    = vId->AsString();
        item.name  = vName->AsString();
        item.price = static_cast<int>(vPrice->AsInt());
        item.cat   = static_cast<int>(vCat->AsInt());
        if (const auto* vAmmo = entry.Get("ammo"); vAmmo && vAmmo->IsString()) item.ammo = vAmmo->AsString();
        if (const auto* vTag  = entry.Get("tag");  vTag  && vTag->IsString())  item.tag  = vTag->AsString();
        if (const auto* vFeat = entry.Get("featured"); vFeat && vFeat->IsBool()) item.featured = vFeat->AsBool();
        cat.items.push_back(std::move(item));
    }

    if (cat.items.empty()) {
        errOut = "Catalog items array is empty";
        return false;
    }

    out = std::move(cat);
    return true;
}

bool LoadShopCatalogFromFile(const std::string& path, ShopCatalog& out, std::string& errOut) {
    bool ok = false;
    std::string text = ReadWholeFile(path, ok);
    if (!ok) { errOut = "Cannot open catalog file: " + path; return false; }
    return LoadShopCatalogFromJson(text, out, errOut);
}

bool LoadUltCatalogFromJson(const std::string& jsonText, UltCatalog& out, std::string& errOut) {
    JsonValue root;
    JsonParser parser(jsonText);
    if (!parser.Parse(root, errOut)) return false;
    if (!root.IsObject()) { errOut = "Ult catalog root must be JSON object"; return false; }

    const auto* vVer = root.Get("ult_ver");
    const auto* vProto = root.Get("proto_ver");
    const auto* vGuns = root.Get("guns");
    if (!vVer || !vVer->IsInt() || !vProto || !vProto->IsInt() || !vGuns || !vGuns->IsArray()) {
        errOut = "Missing required fields: ult_ver / proto_ver / guns";
        return false;
    }

    UltCatalog cat;
    cat.ultVer = static_cast<int>(vVer->AsInt());
    cat.protoVer = static_cast<int>(vProto->AsInt());

    for (const auto& entry : vGuns->AsArray()) {
        const auto* vIdx   = entry.Get("idx");
        const auto* vTag   = entry.Get("tag");
        const auto* vName  = entry.Get("name");
        const auto* vGrp   = entry.Get("group");
        const auto* vGrpN  = entry.Get("group_name");
        const auto* vUlts  = entry.Get("ults");
        if (!vIdx || !vIdx->IsInt() || !vTag || !vTag->IsString() || !vName || !vName->IsString()
            || !vGrp || !vGrp->IsInt() || !vGrpN || !vGrpN->IsString() || !vUlts || !vUlts->IsArray()
            || vUlts->AsArray().size() != 3) {
            errOut = "Malformed gun entry in ult catalog";
            return false;
        }
        UltGun g;
        g.idx = static_cast<int>(vIdx->AsInt());
        g.tag = vTag->AsString();
        g.name = vName->AsString();
        g.group = static_cast<int>(vGrp->AsInt());
        g.groupName = vGrpN->AsString();
        for (size_t s = 0; s < 3; ++s) {
            const auto& u = vUlts->AsArray()[s];
            const auto* un = u.Get("name");
            const auto* ut = u.Get("time");
            const auto* uw = u.Get("wait");
            const auto* ub = u.Get("brief");
            if (!un || !un->IsString() || !ut || !ut->IsInt() || !uw || !uw->IsInt() || !ub || !ub->IsString()) {
                errOut = "Malformed ult entry in ult catalog";
                return false;
            }
            g.ults[s].slot = static_cast<int>(s);
            g.ults[s].name = un->AsString();
            g.ults[s].timeSec = static_cast<int>(ut->AsInt());
            g.ults[s].waitSec = static_cast<int>(uw->AsInt());
            g.ults[s].brief = ub->AsString();
        }
        cat.guns.push_back(std::move(g));
    }

    if (static_cast<int>(cat.guns.size()) != kUltGunCount) {
        errOut = "Ult catalog must contain exactly 28 guns";
        return false;
    }

    out = std::move(cat);
    return true;
}

bool LoadUltCatalogFromFile(const std::string& path, UltCatalog& out, std::string& errOut) {
    bool ok = false;
    std::string text = ReadWholeFile(path, ok);
    if (!ok) { errOut = "Cannot open ult catalog file: " + path; return false; }
    return LoadUltCatalogFromJson(text, out, errOut);
}

bool LoadAwCatalogFromJson(const std::string& jsonText, AwCatalog& out, std::string& errOut) {
    JsonValue root;
    JsonParser parser(jsonText);
    if (!parser.Parse(root, errOut)) return false;
    if (!root.IsObject()) { errOut = "Aw catalog root must be JSON object"; return false; }

    const auto* vVer   = root.Get("aw_ver");
    const auto* vGates = root.Get("gates");
    const auto* vGuns  = root.Get("guns");
    if (!vVer || !vVer->IsInt() || !vGates || !vGates->IsArray() || vGates->AsArray().size() != 6
        || !vGuns || !vGuns->IsArray()) {
        errOut = "Missing required fields: aw_ver / gates / guns";
        return false;
    }

    AwCatalog cat;
    cat.awVer = static_cast<int>(vVer->AsInt());
    for (size_t i = 0; i < 6; ++i) {
        if (!vGates->AsArray()[i].IsInt()) {
            errOut = "Invalid gate value in aw catalog";
            return false;
        }
        cat.gates[i] = static_cast<int>(vGates->AsArray()[i].AsInt());
    }

    for (const auto& entry : vGuns->AsArray()) {
        const auto* vIdx    = entry.Get("idx");
        const auto* vTag    = entry.Get("tag");
        const auto* vName   = entry.Get("name");
        const auto* vGrp    = entry.Get("group");
        const auto* vCrown  = entry.Get("crown");
        const auto* vStages = entry.Get("stages");
        if (!vIdx || !vIdx->IsInt() || !vTag || !vTag->IsString() || !vName || !vName->IsString()
            || !vGrp || !vGrp->IsInt() || !vCrown || !vCrown->IsString()
            || !vStages || !vStages->IsArray() || vStages->AsArray().size() != 5) {
            errOut = "Malformed gun entry in aw catalog";
            return false;
        }
        AwGun g;
        g.idx   = static_cast<int>(vIdx->AsInt());
        g.tag   = vTag->AsString();
        g.name  = vName->AsString();
        g.group = static_cast<int>(vGrp->AsInt());
        g.crown = vCrown->AsString();
        for (size_t s = 0; s < 5; ++s) {
            if (!vStages->AsArray()[s].IsString()) {
                errOut = "Invalid stage name in aw catalog";
                return false;
            }
            g.stages[s] = vStages->AsArray()[s].AsString();
        }
        cat.guns.push_back(std::move(g));
    }

    if (static_cast<int>(cat.guns.size()) != kAwGunCount) {
        errOut = "Aw catalog must contain exactly 28 guns";
        return false;
    }

    out = std::move(cat);
    return true;
}

bool LoadAwCatalogFromFile(const std::string& path, AwCatalog& out, std::string& errOut) {
    bool ok = false;
    std::string text = ReadWholeFile(path, ok);
    if (!ok) { errOut = "Cannot open aw catalog file: " + path; return false; }
    return LoadAwCatalogFromJson(text, out, errOut);
}

} // namespace in4
