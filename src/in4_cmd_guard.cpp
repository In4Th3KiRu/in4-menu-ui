#include "in4_cmd_guard.h"
#include <algorithm>
#include <cctype>

namespace in4 {

namespace {

constexpr size_t kMaxCmdBytes = 160;
constexpr size_t kMaxIdLen    = 32;

std::string_view TrimAsciiSpaces(std::string_view s) noexcept {
    while (!s.empty() && s.front() == ' ') s.remove_prefix(1);
    while (!s.empty() && s.back() == ' ')  s.remove_suffix(1);
    return s;
}

bool HasControlOrInjectionChars(std::string_view s, bool rejectPipe) noexcept {
    for (char ch : s) {
        const auto b = static_cast<unsigned char>(ch);
        if (b < 0x20u || b == 0x7Fu) return true;
        if (ch == ';' || ch == '"') return true;
        if (rejectPipe && ch == '|') return true;
    }
    return false;
}

bool IsSafeIdentChar(char c) noexcept {
    return (c >= 'a' && c <= 'z')
        || (c >= 'A' && c <= 'Z')
        || (c >= '0' && c <= '9')
        || c == '_' || c == '-';
}

bool IsSafeIdent(std::string_view s, size_t maxLen) noexcept {
    if (s.empty() || s.size() > maxLen) return false;
    for (char c : s) {
        if (!IsSafeIdentChar(c)) return false;
    }
    return true;
}

std::string ToLowerAscii(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) {
        out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    }
    return out;
}

bool IsSafeGameplayZeroArg(std::string_view lowerHead) noexcept {
    static constexpr std::string_view kAllowed[] = {
        "kill",
        "spectate",
        "drop",
        "dropammo",
        "dropsecammo",
        "medic",
        "grenade",
        "takecover",
        "followme",
        "votemenu",
        "showscores",
    };
    for (auto entry : kAllowed) {
        if (lowerHead == entry) return true;
    }
    return false;
}

} // namespace

CmdGuardResult ValidateUniversalCommand(std::string_view rawCmd) {
    CmdGuardResult res;
    std::string_view trimmed = TrimAsciiSpaces(rawCmd);
    if (trimmed.empty()) {
        res.reason = "empty command";
        return res;
    }
    if (trimmed.size() > kMaxCmdBytes) {
        res.reason = "command too long";
        return res;
    }
    if (HasControlOrInjectionChars(trimmed, false)) {
        res.reason = "forbidden control or injection character";
        return res;
    }

    const size_t sp = trimmed.find(' ');
    const std::string_view head = (sp == std::string_view::npos) ? trimmed : trimmed.substr(0, sp);
    const std::string_view rest = (sp == std::string_view::npos) ? std::string_view{} : TrimAsciiSpaces(trimmed.substr(sp + 1));
    const std::string lowerHead = ToLowerAscii(head);

    // Class A: Chat command (say / say_team) with non-empty message.
    if (lowerHead == "say" || lowerHead == "say_team") {
        if (rest.empty()) {
            res.reason = "empty chat message";
            return res;
        }
        res.allowed = true;
        res.sanitizedCmd = lowerHead + " " + std::string(rest);
        return res;
    }

    // Class D: Shorthand universal server action (act:<id> [arg]).
    if (lowerHead.size() >= 4 && lowerHead.substr(0, 4) == "act:") {
        const std::string_view actId = head.substr(4);
        if (!IsSafeIdent(actId, kMaxIdLen)) {
            res.reason = "invalid action id";
            return res;
        }
        std::string translated = ".in4_ucmd act " + std::string(actId);
        if (!rest.empty()) {
            translated.push_back(' ');
            translated.append(rest);
        }
        if (translated.size() > kMaxCmdBytes) {
            res.reason = "translated action too long";
            return res;
        }
        res.allowed = true;
        res.sanitizedCmd = std::move(translated);
        return res;
    }

    // Class B: Server dot-command (.<name> [args]).
    if (head.size() >= 2 && head[0] == '.') {
        const std::string_view dotName = head.substr(1);
        if (!IsSafeIdent(dotName, kMaxIdLen)) {
            res.reason = "invalid dot command name";
            return res;
        }
        const std::string lowerDot = ToLowerAscii(dotName);
        // Preserve strict isolation with ProjectSvenDivision and protect bridge opt-out.
        if (lowerDot.size() >= 5 && lowerDot.substr(0, 5) == "sdiv_") {
            res.reason = "reserved sdiv command";
            return res;
        }
        if (lowerDot == "in4_hello") {
            res.reason = "reserved bridge handshake command";
            return res;
        }
        res.allowed = true;
        res.sanitizedCmd = rest.empty()
            ? std::string(head)
            : (std::string(head) + " " + std::string(rest));
        return res;
    }

    // Class C: Safe zero-arg gameplay engine commands.
    if (IsSafeGameplayZeroArg(lowerHead)) {
        if (!rest.empty()) {
            res.reason = "unexpected arguments for zero-arg command";
            return res;
        }
        res.allowed = true;
        res.sanitizedCmd = lowerHead;
        return res;
    }

    res.reason = "command not in security whitelist";
    return res;
}

bool SanitizeUserInputArg(std::string_view rawInput, std::string& outSafe, size_t maxLen) {
    outSafe.clear();
    std::string_view trimmed = TrimAsciiSpaces(rawInput);
    if (trimmed.empty() || trimmed.size() > maxLen) return false;
    if (HasControlOrInjectionChars(trimmed, true)) return false;
    outSafe.assign(trimmed.data(), trimmed.size());
    return true;
}

CmdGuardResult BuildGuardedInputCommand(std::string_view cmdTemplate, std::string_view rawUserInput) {
    CmdGuardResult res;
    std::string safeArg;
    if (!SanitizeUserInputArg(rawUserInput, safeArg)) {
        res.reason = "invalid user input";
        return res;
    }
    const std::string_view placeholder = "{input}";
    const size_t pos = cmdTemplate.find(placeholder);
    std::string built;
    if (pos == std::string_view::npos) {
        built.assign(cmdTemplate.data(), cmdTemplate.size());
        if (!built.empty() && built.back() != ' ') built.push_back(' ');
        built.append(safeArg);
    } else {
        built.reserve(cmdTemplate.size() + safeArg.size());
        built.append(cmdTemplate.substr(0, pos));
        built.append(safeArg);
        built.append(cmdTemplate.substr(pos + placeholder.size()));
    }
    return ValidateUniversalCommand(built);
}

} // namespace in4
