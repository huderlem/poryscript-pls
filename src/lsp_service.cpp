#include "lsp_service.h"

#include <optional>
#include <string>
#include <tuple>
#include <vector>

#include "json11.hpp"

#include "plsutil.h"

namespace poryscript::lsp {

struct semanticTokensProviderFull {
    bool Delta = false;

    json11::Json to_json() const;
};

static std::tuple<ClientInfo, std::string> ClientInfoFromJson(const json11::Json& json);
static std::tuple<ClientCapabilities, std::string> ClientCapabilitiesFromJson(const json11::Json& json);
static std::tuple<WorkspaceClientCapabilities, std::string> WorkspaceClientCapabilitiesFromJson(const json11::Json& json);
static std::tuple<TextDocumentClientCapabilities, std::string> TextDocumentClientCapabilitiesFromJson(const json11::Json& json);
static std::tuple<WindowClientCapabilities, std::string> WindowClientCapabilitiesFromJson(const json11::Json& json);
static std::tuple<TextDocumentSyncOptions, std::string> TextDocumentSyncOptionsFromJson(const json11::Json& json);
static std::tuple<SaveOptions, std::string> SaveOptionsFromJson(const json11::Json& json);
static json11::Json SemanticTokensProviderFullToJson(const SemanticTokensProviderFull& o);
static std::tuple<CompletionContext, std::string> CompletionContextFromJson(const json11::Json& json);
static std::tuple<CodeActionContext, std::string> CodeActionContextFromJson(const json11::Json& json);
static std::tuple<TextDocumentContentChangeEvent, std::string> TextDocumentContentChangeEventFromJson(const json11::Json& json);
static std::tuple<FileEvent, std::string> FileEventFromJson(const json11::Json& json);

std::tuple<InitializeParams, std::string> InitializeParamsFromJson(const json11::Json& json)
{
    InitializeParams params;
    std::string err;
    jsonStructDecoder d(json, "lsp.InitializeParams", err);
    params.ProcessID = d.Int("processId");
    params.RootPath = d.String("rootPath");
    params.RootURI = d.String("rootUri", "lsp.DocumentURI");
    params.ClientInfo = d.Struct("clientInfo", ClientInfoFromJson);
    params.Trace = d.String("trace", "lsp.Trace");
    params.InitializationOptions = d.Interface("initializationOptions");
    params.Capabilities = d.Struct("capabilities", ClientCapabilitiesFromJson);
    // Go gives an error for a number here.
    params.WorkDoneToken = d.Struct("workDoneToken", IntegerOrStringFromJson);
    return {params, err};
}

json11::Json Registration::to_json() const
{
    json11::Json::object object;
    object["id"] = ID;
    object["method"] = Method;
    if (!RegisterOptions.is_null()) {
        object["registerOptions"] = RegisterOptions;
    }
    return object;
}

json11::Json RegistrationParams::to_json() const
{
    json11::Json::object object;
    object["registrations"] = jsonNullable(Registrations);
    return object;
}

std::tuple<DefinitionParams, std::string> DefinitionParamsFromJson(const json11::Json& json)
{
    DefinitionParams params;
    std::string err;
    jsonStructDecoder d(json, "lsp.DefinitionParams", err);
    params.TextDocumentPositionParams.TextDocument = d.Struct("textDocument", TextDocumentIdentifierFromJson);
    params.TextDocumentPositionParams.Position = d.Struct("position", PositionFromJson);
    // Go gives an error for a number here.
    params.WorkDoneProgressParams.WorkDoneToken = d.Struct("workDoneToken", IntegerOrStringFromJson);
    params.PartialResultParams.ID = d.Struct("id", IDFromJson);
    params.PartialResultParams.Patch = d.Interface("patch");
    return {params, err};
}

static std::tuple<ClientInfo, std::string> ClientInfoFromJson(const json11::Json& json)
{
    ClientInfo info;
    std::string err;
    jsonStructDecoder d(json, "lsp.ClientInfo", err);
    info.Name = d.String("name");
    info.Version = d.String("version");
    return {info, err};
}

static std::tuple<ClientCapabilities, std::string> ClientCapabilitiesFromJson(const json11::Json& json)
{
    ClientCapabilities capabilities;
    std::string err;
    jsonStructDecoder d(json, "lsp.ClientCapabilities", err);
    capabilities.Workspace = d.Struct("workspace", WorkspaceClientCapabilitiesFromJson);
    capabilities.TextDocument = d.Struct("textDocument", TextDocumentClientCapabilitiesFromJson);
    capabilities.Window = d.Struct("window", WindowClientCapabilitiesFromJson);
    capabilities.Experimental = d.Interface("experimental");
    capabilities.XFilesProvider = d.Bool("xfilesProvider");
    capabilities.XContentProvider = d.Bool("xcontentProvider");
    capabilities.XCacheProvider = d.Bool("xcacheProvider");
    return {capabilities, err};
}

static std::tuple<WorkspaceClientCapabilities, std::string> WorkspaceClientCapabilitiesFromJson(const json11::Json& json)
{
    WorkspaceClientCapabilities capabilities;
    std::string err;
    jsonStructDecoder d(json, "lsp.WorkspaceClientCapabilities", err);

    jsonStructDecoder workspaceEdit = d.Anonymous("workspaceEdit");
    capabilities.WorkspaceEdit.DocumentChanges = workspaceEdit.Bool("documentChanges");
    capabilities.WorkspaceEdit.ResourceOperations = workspaceEdit.StringSlice("resourceOperations");

    capabilities.ApplyEdit = d.Bool("applyEdit");

    jsonStructDecoder symbol = d.Anonymous("symbol");
    jsonStructDecoder symbolKind = symbol.Anonymous("symbolKind");
    capabilities.Symbol.SymbolKind.ValueSet = symbolKind.IntSlice("valueSet");

    jsonStructDecoder executeCommand = d.Anonymous("executeCommand");
    if (!executeCommand.json.is_null()) {
        capabilities.ExecuteCommand = WorkspaceClientCapabilities::ExecuteCommandStruct();
        capabilities.ExecuteCommand->DynamicRegistration = executeCommand.Bool("dynamicRegistration");
    }

    jsonStructDecoder didChangeWatchedFiles = d.Anonymous("didChangeWatchedFiles");
    if (!didChangeWatchedFiles.json.is_null()) {
        capabilities.DidChangeWatchedFiles = WorkspaceClientCapabilities::DidChangeWatchedFilesStruct();
        capabilities.DidChangeWatchedFiles->DynamicRegistration = didChangeWatchedFiles.Bool("dynamicRegistration");
    }

    capabilities.WorkspaceFolders = d.Bool("workspaceFolders");

    capabilities.Configuration = d.Bool("configuration");
    return {capabilities, err};
}

static std::tuple<TextDocumentClientCapabilities, std::string> TextDocumentClientCapabilitiesFromJson(const json11::Json& json)
{
    TextDocumentClientCapabilities capabilities;
    std::string err;
    jsonStructDecoder d(json, "lsp.TextDocumentClientCapabilities", err);

    jsonStructDecoder declaration = d.Anonymous("declaration");
    if (!declaration.json.is_null()) {
        capabilities.Declaration = TextDocumentClientCapabilities::DeclarationStruct();
        capabilities.Declaration->LinkSupport = declaration.Bool("linkSupport");
    }

    jsonStructDecoder definition = d.Anonymous("definition");
    if (!definition.json.is_null()) {
        capabilities.Definition = TextDocumentClientCapabilities::DefinitionStruct();
        capabilities.Definition->LinkSupport = definition.Bool("linkSupport");
    }

    jsonStructDecoder implementation = d.Anonymous("implementation");
    if (!implementation.json.is_null()) {
        capabilities.Implementation = TextDocumentClientCapabilities::ImplementationStruct();
        capabilities.Implementation->LinkSupport = implementation.Bool("linkSupport");
        capabilities.Implementation->DynamicRegistration = implementation.Bool("dynamicRegistration");
    }

    jsonStructDecoder typeDefinition = d.Anonymous("typeDefinition");
    if (!typeDefinition.json.is_null()) {
        capabilities.TypeDefinition = TextDocumentClientCapabilities::TypeDefinitionStruct();
        capabilities.TypeDefinition->LinkSupport = typeDefinition.Bool("linkSupport");
    }

    jsonStructDecoder synchronization = d.Anonymous("synchronization");
    if (!synchronization.json.is_null()) {
        capabilities.Synchronization = TextDocumentClientCapabilities::SynchronizationStruct();
        capabilities.Synchronization->WillSave = synchronization.Bool("willSave");
        capabilities.Synchronization->DidSave = synchronization.Bool("didSave");
        capabilities.Synchronization->WillSaveWaitUntil = synchronization.Bool("willSaveWaitUntil");
    }

    jsonStructDecoder documentSymbol = d.Anonymous("documentSymbol");
    jsonStructDecoder symbolKind = documentSymbol.Anonymous("symbolKind");
    capabilities.DocumentSymbol.SymbolKind.ValueSet = symbolKind.IntSlice("valueSet");
    capabilities.DocumentSymbol.HierarchicalDocumentSymbolSupport = documentSymbol.Bool("hierarchicalDocumentSymbolSupport");

    jsonStructDecoder formatting = d.Anonymous("formatting");
    if (!formatting.json.is_null()) {
        capabilities.Formatting = TextDocumentClientCapabilities::FormattingStruct();
        capabilities.Formatting->DynamicRegistration = formatting.Bool("dynamicRegistration");
    }

    jsonStructDecoder rangeFormatting = d.Anonymous("rangeFormatting");
    if (!rangeFormatting.json.is_null()) {
        capabilities.RangeFormatting = TextDocumentClientCapabilities::RangeFormattingStruct();
        capabilities.RangeFormatting->DynamicRegistration = rangeFormatting.Bool("dynamicRegistration");
    }

    jsonStructDecoder rename = d.Anonymous("rename");
    if (!rename.json.is_null()) {
        capabilities.Rename = TextDocumentClientCapabilities::RenameStruct();
        capabilities.Rename->DynamicRegistration = rename.Bool("dynamicRegistration");
        capabilities.Rename->PrepareSupport = rename.Bool("prepareSupport");
    }

    jsonStructDecoder semanticHighlightingCapabilities = d.Anonymous("semanticHighlightingCapabilities");
    if (!semanticHighlightingCapabilities.json.is_null()) {
        capabilities.SemanticHighlightingCapabilities = TextDocumentClientCapabilities::SemanticHighlightingCapabilitiesStruct();
        capabilities.SemanticHighlightingCapabilities->SemanticHighlighting = semanticHighlightingCapabilities.Bool("semanticHighlighting");
    }

    jsonStructDecoder codeAction = d.Anonymous("codeAction");
    capabilities.CodeAction.DynamicRegistration = codeAction.Bool("dynamicRegistration");
    capabilities.CodeAction.IsPreferredSupport = codeAction.Bool("isPreferredSupport");
    jsonStructDecoder codeActionLiteralSupport = codeAction.Anonymous("codeActionLiteralSupport");
    jsonStructDecoder codeActionKind = codeActionLiteralSupport.Anonymous("codeActionKind");
    capabilities.CodeAction.CodeActionLiteralSupport.CodeActionKind.ValueSet = codeActionKind.StringSlice("valueSet", "[]lsp.CodeActionKind");

    jsonStructDecoder completion = d.Anonymous("completion");
    jsonStructDecoder completionItem = completion.Anonymous("completionItem");
    capabilities.Completion.CompletionItem.DocumentationFormat = completionItem.StringSlice("documentationFormat", "[]lsp.DocumentationFormat");
    capabilities.Completion.CompletionItem.SnippetSupport = completionItem.Bool("snippetSupport");
    jsonStructDecoder completionItemKind = completion.Anonymous("completionItemKind");
    for (int kind : completionItemKind.IntSlice("valueSet", "[]lsp.CompletionItemKind")) {
        capabilities.Completion.CompletionItemKind.ValueSet.push_back(CompletionItemKind(kind));
    }
    capabilities.Completion.ContextSupport = completion.Bool("contextSupport");

    jsonStructDecoder signatureHelp = d.Anonymous("signatureHelp");
    if (!signatureHelp.json.is_null()) {
        capabilities.SignatureHelp = TextDocumentClientCapabilities::SignatureHelpStruct();
        jsonStructDecoder signatureInformation = signatureHelp.Anonymous("signatureInformation");
        jsonStructDecoder parameterInformation = signatureInformation.Anonymous("parameterInformation");
        capabilities.SignatureHelp->SignatureInformation.ParameterInformation.LabelOffsetSupport = parameterInformation.Bool("labelOffsetSupport");
    }

    jsonStructDecoder documentLink = d.Anonymous("documentLink");
    if (!documentLink.json.is_null()) {
        capabilities.DocumentLink = TextDocumentClientCapabilities::DocumentLinkStruct();
        capabilities.DocumentLink->DynamicRegistration = documentLink.Bool("dynamicRegistration");
        capabilities.DocumentLink->TooltipSupport = documentLink.Bool("tooltipSupport");
    }

    jsonStructDecoder hover = d.Anonymous("hover");
    if (!hover.json.is_null()) {
        capabilities.Hover = TextDocumentClientCapabilities::HoverStruct();
        capabilities.Hover->ContentFormat = hover.StringSlice("contentFormat");
    }

    jsonStructDecoder foldingRange = d.Anonymous("foldingRange");
    if (!foldingRange.json.is_null()) {
        capabilities.FoldingRange = TextDocumentClientCapabilities::FoldingRangeStruct();
        capabilities.FoldingRange->DynamicRegistration = foldingRange.Bool("dynamicRegistration");
        capabilities.FoldingRange->RangeLimit = foldingRange.Interface("rangeLimit");
        capabilities.FoldingRange->LineFoldingOnly = foldingRange.Bool("lineFoldingOnly");
    }

    jsonStructDecoder callHierarchy = d.Anonymous("callHierarchy");
    if (!callHierarchy.json.is_null()) {
        capabilities.CallHierarchy = TextDocumentClientCapabilities::CallHierarchyStruct();
        capabilities.CallHierarchy->DynamicRegistration = callHierarchy.Bool("dynamicRegistration");
    }

    jsonStructDecoder colorProvider = d.Anonymous("colorProvider");
    if (!colorProvider.json.is_null()) {
        capabilities.ColorProvider = TextDocumentClientCapabilities::ColorProviderStruct();
        capabilities.ColorProvider->DynamicRegistration = colorProvider.Bool("dynamicRegistration");
    }
    return {capabilities, err};
}

static std::tuple<WindowClientCapabilities, std::string> WindowClientCapabilitiesFromJson(const json11::Json& json)
{
    WindowClientCapabilities capabilities;
    std::string err;
    jsonStructDecoder d(json, "lsp.WindowClientCapabilities", err);
    capabilities.WorkDoneProgress = d.Bool("workDoneProgress");
    return {capabilities, err};
}

json11::Json InitializeResult::to_json() const
{
    json11::Json::object object;
    object["capabilities"] = Capabilities;
    return object;
}

json11::Json TextDocumentSyncOptions::to_json() const
{
    json11::Json::object object;
    jsonSetOmitEmpty(object, "openClose", OpenClose);
    object["change"] = Change;
    jsonSetOmitEmpty(object, "willSave", WillSave);
    jsonSetOmitEmpty(object, "willSaveWaitUntil", WillSaveWaitUntil);
    if (Save.has_value()) {
        object["save"] = *Save;
    }
    return object;
}

static std::tuple<TextDocumentSyncOptions, std::string> TextDocumentSyncOptionsFromJson(const json11::Json& json)
{
    TextDocumentSyncOptions opts;
    std::string err;
    jsonStructDecoder d(json, "lsp.TextDocumentSyncOptions", err);
    opts.OpenClose = d.Bool("openClose");
    opts.Change = TextDocumentSyncKind(d.Int("change", "lsp.TextDocumentSyncKind"));
    opts.WillSave = d.Bool("willSave");
    opts.WillSaveWaitUntil = d.Bool("willSaveWaitUntil");
    opts.Save = d.Pointer("save", SaveOptionsFromJson);
    return {opts, err};
}

json11::Json TextDocumentSyncOptionsOrKind::to_json() const
{
    if (Kind.has_value()) {
        return *Kind;
    }
    return jsonNullable(Options);
}

std::tuple<TextDocumentSyncOptionsOrKind, std::string> TextDocumentSyncOptionsOrKindFromJson(const json11::Json& json)
{
    TextDocumentSyncOptionsOrKind v;
    if (json.is_null()) {
        return {v, ""};
    }
    auto [kind, err] = jsonUnmarshalInt(json, "lsp.TextDocumentSyncKind");
    if (err.empty()) {
        // Create equivalent TextDocumentSyncOptions using the same
        // logic as in vscode-languageclient. Also set the Kind field
        // so that JSON-marshaling and unmarshaling are inverse
        // operations (for backward compatibility, preserving the
        // original input but accepting both).
        v.Options.emplace();
        v.Options->OpenClose = true;
        v.Options->Change = TextDocumentSyncKind(kind);
        v.Kind = TextDocumentSyncKind(kind);
        return {v, ""};
    }
    TextDocumentSyncOptions tmp;
    std::tie(tmp, err) = TextDocumentSyncOptionsFromJson(json);
    if (!err.empty()) {
        return {v, err};
    }
    v.Options = tmp;
    return {v, ""};
}

json11::Json SaveOptions::to_json() const
{
    json11::Json::object object;
    object["includeText"] = IncludeText;
    return object;
}

static std::tuple<SaveOptions, std::string> SaveOptionsFromJson(const json11::Json& json)
{
    SaveOptions opts;
    std::string err;
    jsonStructDecoder d(json, "lsp.SaveOptions", err);
    opts.IncludeText = d.Bool("includeText");
    return {opts, err};
}

json11::Json ServerCapabilities::to_json() const
{
    json11::Json::object object;
    if (TextDocumentSync.has_value()) {
        object["textDocumentSync"] = *TextDocumentSync;
    }
    jsonSetOmitEmpty(object, "hoverProvider", HoverProvider);
    if (CompletionProvider.has_value()) {
        object["completionProvider"] = *CompletionProvider;
    }
    if (SignatureHelpProvider.has_value()) {
        object["signatureHelpProvider"] = *SignatureHelpProvider;
    }
    jsonSetOmitEmpty(object, "definitionProvider", DefinitionProvider);
    jsonSetOmitEmpty(object, "typeDefinitionProvider", TypeDefinitionProvider);
    jsonSetOmitEmpty(object, "referencesProvider", ReferencesProvider);
    jsonSetOmitEmpty(object, "documentHighlightProvider", DocumentHighlightProvider);
    jsonSetOmitEmpty(object, "documentSymbolProvider", DocumentSymbolProvider);
    jsonSetOmitEmpty(object, "workspaceSymbolProvider", WorkspaceSymbolProvider);
    jsonSetOmitEmpty(object, "implementationProvider", ImplementationProvider);
    if (CodeActionProvider.has_value()) {
        object["codeActionProvider"] = *CodeActionProvider;
    }
    if (CodeLensProvider.has_value()) {
        object["codeLensProvider"] = *CodeLensProvider;
    }
    jsonSetOmitEmpty(object, "documentFormattingProvider", DocumentFormattingProvider);
    jsonSetOmitEmpty(object, "documentRangeFormattingProvider", DocumentRangeFormattingProvider);
    if (DocumentOnTypeFormattingProvider.has_value()) {
        object["documentOnTypeFormattingProvider"] = *DocumentOnTypeFormattingProvider;
    }
    jsonSetOmitEmpty(object, "renameProvider", RenameProvider);
    if (ExecuteCommandProvider.has_value()) {
        object["executeCommandProvider"] = *ExecuteCommandProvider;
    }
    if (SemanticHighlighting.has_value()) {
        object["semanticHighlighting"] = *SemanticHighlighting;
    }
    if (SemanticTokensProvider.has_value()) {
        object["semanticTokensProvider"] = *SemanticTokensProvider;
    }
    jsonSetOmitEmpty(object, "xworkspaceReferencesProvider", XWorkspaceReferencesProvider);
    jsonSetOmitEmpty(object, "xdefinitionProvider", XDefinitionProvider);
    jsonSetOmitEmpty(object, "xworkspaceSymbolByProperties", XWorkspaceSymbolByProperties);
    if (!Experimental.is_null()) {
        object["experimental"] = Experimental;
    }
    return object;
}

json11::Json CompletionOptions::to_json() const
{
    json11::Json::object object;
    jsonSetOmitEmpty(object, "resolveProvider", ResolveProvider);
    jsonSetOmitEmpty(object, "triggerCharacters", TriggerCharacters);
    return object;
}

json11::Json DocumentOnTypeFormattingOptions::to_json() const
{
    json11::Json::object object;
    object["firstTriggerCharacter"] = FirstTriggerCharacter;
    jsonSetOmitEmpty(object, "moreTriggerCharacter", MoreTriggerCharacter);
    return object;
}

json11::Json CodeActionOptions::to_json() const
{
    json11::Json::object object;
    jsonSetOmitEmpty(object, "resolveProvider", ResolveProvider);
    return object;
}

json11::Json CodeLensOptions::to_json() const
{
    json11::Json::object object;
    jsonSetOmitEmpty(object, "resolveProvider", ResolveProvider);
    return object;
}

json11::Json SignatureHelpOptions::to_json() const
{
    json11::Json::object object;
    jsonSetOmitEmpty(object, "triggerCharacters", TriggerCharacters);
    return object;
}

json11::Json ExecuteCommandOptions::to_json() const
{
    json11::Json::object object;
    object["commands"] = jsonNullable(Commands);
    return object;
}

json11::Json SemanticHighlightingOptions::to_json() const
{
    json11::Json::object object;
    json11::Json::array scopes;
    for (const std::optional<std::vector<std::string>>& scope : Scopes) {
        scopes.push_back(jsonNullable(scope));
    }
    jsonSetOmitEmpty(object, "scopes", scopes);
    return object;
}

json11::Json semanticTokensProviderFull::to_json() const
{
    json11::Json::object object;
    jsonSetOmitEmpty(object, "delta", Delta);
    return object;
}

// MarshalJSON implements json.Marshaler.
static json11::Json SemanticTokensProviderFullToJson(const SemanticTokensProviderFull& o)
{
    if (o == STPFNone) {
        return false;
    }
    if (o == STPFFull) {
        return true;
    }
    semanticTokensProviderFull newSemanticTokensProviderFull;
    newSemanticTokensProviderFull.Delta = o == STPFFullDelta;
    return newSemanticTokensProviderFull;
}

json11::Json SemanticTokensLegend::to_json() const
{
    json11::Json::object object;
    object["tokenTypes"] = jsonNullable(TokenTypes);
    object["tokenModifiers"] = jsonNullable(TokenModifiers);
    return object;
}

json11::Json SemanticTokensOptions::to_json() const
{
    json11::Json::object object;
    object["legend"] = Legend;
    jsonSetOmitEmpty(object, "range", Range);
    if (!Full.empty()) {
        object["full"] = SemanticTokensProviderFullToJson(Full);
    }
    jsonSetOmitEmpty(object, "workDoneProgress", WorkDoneProgress);
    jsonSetOmitEmpty(object, "document_selector", DocumentSelector);
    object["id"] = ID;
    return object;
}

std::tuple<SemanticTokensParams, std::string> SemanticTokensParamsFromJson(const json11::Json& json)
{
    SemanticTokensParams params;
    std::string err;
    jsonStructDecoder d(json, "lsp.SemanticTokensParams", err);
    params.TextDocument = d.Struct("textDocument", TextDocumentIdentifierFromJson);
    // Go gives an error for a number here.
    params.WorkDoneToken = d.Struct("workDoneToken", IntegerOrStringFromJson);
    // Go gives an error for a number here.
    params.PartialResultToken = d.Struct("partialResultToken", IntegerOrStringFromJson);
    return {params, err};
}

json11::Json SemanticTokens::to_json() const
{
    json11::Json::object object;
    jsonSetOmitEmpty(object, "resultId", ResultID);
    object["data"] = nullptr;
    if (Data.has_value()) {
        object["data"] = std::vector<double>(Data->begin(), Data->end());
    }
    return object;
}

json11::Json CompletionItem::to_json() const
{
    json11::Json::object object;
    object["label"] = Label;
    jsonSetOmitEmpty(object, "kind", Kind);
    jsonSetOmitEmpty(object, "detail", Detail);
    jsonSetOmitEmpty(object, "documentation", Documentation);
    jsonSetOmitEmpty(object, "sortText", SortText);
    jsonSetOmitEmpty(object, "filterText", FilterText);
    jsonSetOmitEmpty(object, "insertText", InsertText);
    jsonSetOmitEmpty(object, "insertTextFormat", InsertTextFormat);
    if (TextEdit.has_value()) {
        object["textEdit"] = *TextEdit;
    }
    if (!Data.is_null()) {
        object["data"] = Data;
    }
    return object;
}

static std::tuple<CompletionContext, std::string> CompletionContextFromJson(const json11::Json& json)
{
    CompletionContext context;
    std::string err;
    jsonStructDecoder d(json, "lsp.CompletionContext", err);
    context.TriggerKind = CompletionTriggerKind(d.Int("triggerKind", "lsp.CompletionTriggerKind"));
    context.TriggerCharacter = d.String("triggerCharacter");
    return {context, err};
}

std::tuple<CompletionParams, std::string> CompletionParamsFromJson(const json11::Json& json)
{
    CompletionParams params;
    std::string err;
    jsonStructDecoder d(json, "lsp.CompletionParams", err);
    params.TextDocumentPositionParams.TextDocument = d.Struct("textDocument", TextDocumentIdentifierFromJson);
    params.TextDocumentPositionParams.Position = d.Struct("position", PositionFromJson);
    params.Context = d.Struct("context", CompletionContextFromJson);
    return {params, err};
}

std::tuple<SignatureHelpParams, std::string> SignatureHelpParamsFromJson(const json11::Json& json)
{
    SignatureHelpParams params;
    std::string err;
    jsonStructDecoder d(json, "lsp.SignatureHelpParams", err);
    params.TextDocumentPositionParams.TextDocument = d.Struct("textDocument", TextDocumentIdentifierFromJson);
    params.TextDocumentPositionParams.Position = d.Struct("position", PositionFromJson);
    // Go gives an error for a number here.
    params.WorkDoneProgressParams.WorkDoneToken = d.Struct("workDoneToken", IntegerOrStringFromJson);
    params.Context = d.Struct("context", CompletionContextFromJson);
    return {params, err};
}

json11::Json SignatureHelp::to_json() const
{
    json11::Json::object object;
    object["signatures"] = jsonNullable(Signatures);
    object["activeSignature"] = ActiveSignature;
    object["activeParameter"] = ActiveParameter;
    return object;
}

json11::Json SignatureInformation::to_json() const
{
    json11::Json::object object;
    object["label"] = Label;
    jsonSetOmitEmpty(object, "documentation", Documentation);
    jsonSetOmitEmpty(object, "parameters", Parameters);
    return object;
}

json11::Json ParameterInformation::to_json() const
{
    json11::Json::object object;
    object["label"] = Label;
    object["documentation"] = Documentation;
    return object;
}

json11::Json ConfigurationParams::to_json() const
{
    json11::Json::object object;
    object["items"] = jsonNullable(Items);
    return object;
}

json11::Json ConfigurationItem::to_json() const
{
    json11::Json::object object;
    jsonSetOmitEmpty(object, "scopeUri", ScopeURI);
    jsonSetOmitEmpty(object, "section", Section);
    return object;
}

static std::tuple<CodeActionContext, std::string> CodeActionContextFromJson(const json11::Json& json)
{
    CodeActionContext context;
    std::string err;
    jsonStructDecoder d(json, "lsp.CodeActionContext", err);
    context.Diagnostics = d.Slice("diagnostics", "[]lsp.Diagnostic", DiagnosticFromJson);
    return {context, err};
}

std::tuple<CodeActionParams, std::string> CodeActionParamsFromJson(const json11::Json& json)
{
    CodeActionParams params;
    std::string err;
    jsonStructDecoder d(json, "lsp.CodeActionParams", err);
    params.TextDocument = d.Struct("textDocument", TextDocumentIdentifierFromJson);
    params.Range = d.Struct("range", RangeFromJson);
    params.Context = d.Struct("context", CodeActionContextFromJson);
    return {params, err};
}

json11::Json CodeAction::to_json() const
{
    json11::Json::object object;
    object["title"] = Title;
    jsonSetOmitEmpty(object, "kind", Kind);
    jsonSetOmitEmpty(object, "diagnostics", Diagnostics);
    jsonSetOmitEmpty(object, "isPreferred", IsPreferred);
    if (Edit.has_value()) {
        object["edit"] = *Edit;
    }
    if (Command.has_value()) {
        object["command"] = *Command;
    }
    if (Data.has_value()) {
        object["data"] = *Data;
    }
    return object;
}

std::tuple<CodeAction, std::string> CodeActionFromJson(const json11::Json& json)
{
    CodeAction action;
    std::string err;
    jsonStructDecoder d(json, "lsp.CodeAction", err);
    action.Title = d.String("title");
    action.Kind = d.String("kind", "lsp.CodeActionKind");
    action.Diagnostics = d.Slice("diagnostics", "[]lsp.Diagnostic", DiagnosticFromJson);
    action.IsPreferred = d.Bool("isPreferred");
    action.Edit = d.Pointer("edit", WorkspaceEditFromJson);
    action.Command = d.Pointer("command", CommandFromJson);
    action.Data = d.RawMessage("data");
    return {action, err};
}

std::tuple<DidOpenTextDocumentParams, std::string> DidOpenTextDocumentParamsFromJson(const json11::Json& json)
{
    DidOpenTextDocumentParams params;
    std::string err;
    jsonStructDecoder d(json, "lsp.DidOpenTextDocumentParams", err);
    params.TextDocument = d.Struct("textDocument", TextDocumentItemFromJson);
    return {params, err};
}

std::tuple<DidChangeTextDocumentParams, std::string> DidChangeTextDocumentParamsFromJson(const json11::Json& json)
{
    DidChangeTextDocumentParams params;
    std::string err;
    jsonStructDecoder d(json, "lsp.DidChangeTextDocumentParams", err);
    params.TextDocument = d.Struct("textDocument", VersionedTextDocumentIdentifierFromJson);
    params.ContentChanges = d.Slice("contentChanges", "[]lsp.TextDocumentContentChangeEvent", TextDocumentContentChangeEventFromJson);
    return {params, err};
}

static std::tuple<TextDocumentContentChangeEvent, std::string> TextDocumentContentChangeEventFromJson(const json11::Json& json)
{
    TextDocumentContentChangeEvent event;
    std::string err;
    jsonStructDecoder d(json, "lsp.TextDocumentContentChangeEvent", err);
    event.Range = d.Pointer("range", RangeFromJson);
    event.RangeLength = d.Uint("rangeLength");
    event.Text = d.String("text");
    return {event, err};
}

std::tuple<DidChangeConfigurationParams, std::string> DidChangeConfigurationParamsFromJson(const json11::Json& json)
{
    DidChangeConfigurationParams params;
    std::string err;
    jsonStructDecoder d(json, "lsp.DidChangeConfigurationParams", err);
    params.Settings = d.Interface("settings");
    return {params, err};
}

static std::tuple<FileEvent, std::string> FileEventFromJson(const json11::Json& json)
{
    FileEvent event;
    std::string err;
    jsonStructDecoder d(json, "lsp.FileEvent", err);
    event.URI = d.String("uri", "lsp.DocumentURI");
    event.Type = d.Int("type");
    return {event, err};
}

std::tuple<DidChangeWatchedFilesParams, std::string> DidChangeWatchedFilesParamsFromJson(const json11::Json& json)
{
    DidChangeWatchedFilesParams params;
    std::string err;
    jsonStructDecoder d(json, "lsp.DidChangeWatchedFilesParams", err);
    params.Changes = d.Slice("changes", "[]lsp.FileEvent", FileEventFromJson);
    return {params, err};
}

json11::Json PublishDiagnosticsParams::to_json() const
{
    json11::Json::object object;
    object["uri"] = URI;
    object["diagnostics"] = jsonNullable(Diagnostics);
    return object;
}

}  // namespace poryscript::lsp
