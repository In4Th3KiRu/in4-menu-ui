#pragma once
#include <cstddef>
#include <string>
#include <string_view>

namespace in4 {

struct CmdGuardResult {
    bool allowed = false;
    std::string sanitizedCmd;
    std::string reason;
};

// Strict default-deny whitelist for commands originating from universal / third-party menus.
CmdGuardResult ValidateUniversalCommand(std::string_view rawCmd);

// Sanitizes a user-provided input argument destined for a `{input}` command placeholder.
bool SanitizeUserInputArg(std::string_view rawInput, std::string& outSafe, size_t maxLen = 64);

// Substitutes `{input}` in cmdTemplate with sanitized user input and validates the final command.
CmdGuardResult BuildGuardedInputCommand(std::string_view cmdTemplate, std::string_view rawUserInput);

} // namespace in4
