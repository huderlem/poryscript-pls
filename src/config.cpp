#include "config.h"

#include <string>
#include <tuple>
#include <vector>

#include "json11.hpp"

#include "goutil.h"
#include "jsonrpc2.h"
#include "lsp_service.h"
#include "plsutil.h"

namespace poryscript::config {

static std::tuple<TokenIncludeSetting, std::string> TokenIncludeSettingFromJson(const json11::Json& json);

std::tuple<PoryscriptSettings, std::string> PoryscriptSettingsFromJson(const json11::Json& json)
{
    std::string err;
    jsonStructDecoder d(json, "config.PoryscriptSettings", err);
    PoryscriptSettings settings;
    settings.CommandIncludes = d.StringSlice("commandIncludes");
    settings.SymbolIncludes = d.Slice("symbolIncludes", "[]config.TokenIncludeSetting", TokenIncludeSettingFromJson);
    settings.CommandConfigFilepath = d.String("commandConfigFilepath");
    settings.FontConfigFilepath = d.String("fontConfigFilepath");
    return {settings, err};
}

static std::tuple<TokenIncludeSetting, std::string> TokenIncludeSettingFromJson(const json11::Json& json)
{
    std::string err;
    jsonStructDecoder d(json, "config.TokenIncludeSetting", err);
    TokenIncludeSetting setting;
    setting.Expression = d.String("expression");
    setting.Type = d.String("type");
    setting.File = d.String("file");
    return {setting, err};
}

static const PoryscriptSettings defaultPoryscriptSettings = {
    {"asm/macros/event.inc", "asm/macros/movement.inc"},
    {},
    "tools/poryscript/command_config.json",
    "tools/poryscript/font_config.json",
};

void Config::ClearSettings()
{
    FileSettings.clear();
}

std::tuple<PoryscriptSettings, jsonrpc2::error> Config::GetFileSettings(jsonrpc2::Conn& conn, const std::string& filepath)
{
    if (!HasConfigCapability) {
        return {defaultPoryscriptSettings, {}};
    }
    if (auto it = FileSettings.find(filepath); it != FileSettings.end()) {
        return {it->second, {}};
    }
    auto [settings, err] = fetchFileSettings(conn, filepath);
    if (err) {
        return {PoryscriptSettings(), err};
    }
    FileSettings[filepath] = settings;
    return {settings, {}};
}

std::tuple<PoryscriptSettings, jsonrpc2::error> Config::fetchFileSettings(jsonrpc2::Conn& conn, const std::string& filepath) const
{
    lsp::ConfigurationItem newConfigurationItem;
    newConfigurationItem.ScopeURI = filepath;
    newConfigurationItem.Section = "languageServerPoryscript";
    lsp::ConfigurationParams params;
    params.Items = {newConfigurationItem};
    json11::Json result;
    if (jsonrpc2::error err = conn.Call("workspace/configuration", params, result)) {
        return {PoryscriptSettings(), err};
    }
    auto [settings, err] = jsonUnmarshalSlice(result, "[]config.PoryscriptSettings", PoryscriptSettingsFromJson);
    if (!err.empty()) {
        return {PoryscriptSettings(), err};
    }
    if (int(settings.size()) != 1) {
        return {PoryscriptSettings(), fmtSprintf("failed to fetch config settings. Expected result arry to be one element, but received %d elements instead", int(settings.size()))};
    }

    return {settings[0], {}};
}

}  // namespace poryscript::config
