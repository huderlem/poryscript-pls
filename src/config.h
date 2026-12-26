#pragma once

#include <map>
#include <string>
#include <tuple>
#include <vector>

#include "json11.hpp"

#include "jsonrpc2.h"

namespace poryscript::config {

struct TokenIncludeSetting {
    std::string Expression;
    std::string Type;
    std::string File;
};

// Settings for the Poryscript language server. These are controlled
// by the client.
struct PoryscriptSettings {
    // Filepaths for script macro definitions.
    std::vector<std::string> CommandIncludes;
    // Filepaths for constant and symbol definitions.
    std::vector<TokenIncludeSetting> SymbolIncludes;
    // Filepath for command config.
    std::string CommandConfigFilepath;
    // Filepath for font width config JSON file (used for line-length validation).
    std::string FontConfigFilepath;
};

// Configuration for the Poryscript language server.
struct Config {
    std::map<std::string, PoryscriptSettings> FileSettings;
    bool HasConfigCapability = false;
    bool HasWorkspaceFolderCapability = false;
    bool HasDiagnosticRelatedInfoCapability = false;

    // Completely clears the cached settings.
    void ClearSettings();

    // GetFileSettings retrieves the PoryscriptSettings associated with the given file.
    // If the client doesn't support configuration, it returns the default settings.
    // Settings are cached on a filepath-by-filepath basis..
    std::tuple<PoryscriptSettings, jsonrpc2::error> GetFileSettings(jsonrpc2::Conn& conn, const std::string& filepath);

    // Fetches the configuration from the client for the given file.
    std::tuple<PoryscriptSettings, jsonrpc2::error> fetchFileSettings(jsonrpc2::Conn& conn, const std::string& filepath) const;
};

// Internal to the config package.

std::tuple<PoryscriptSettings, std::string> PoryscriptSettingsFromJson(const json11::Json& json);

}  // namespace poryscript::config
