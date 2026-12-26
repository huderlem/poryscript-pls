#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <tuple>
#include <vector>

#include "json11.hpp"

#include "lsp_jsonrpc2.h"
#include "lsp_structures.h"
#include "lspext_partial.h"

namespace poryscript::lsp {

struct ClientInfo {
    std::string Name;
    std::string Version;
};

using Trace = std::string;

struct WorkspaceClientCapabilities {
    struct {
        bool DocumentChanges = false;
        std::vector<std::string> ResourceOperations;
    } WorkspaceEdit;

    bool ApplyEdit = false;

    struct {
        struct {
            std::vector<int> ValueSet;
        } SymbolKind;
    } Symbol;

    struct ExecuteCommandStruct {
        bool DynamicRegistration = false;
    };
    std::optional<ExecuteCommandStruct> ExecuteCommand;

    struct DidChangeWatchedFilesStruct {
        bool DynamicRegistration = false;
    };
    std::optional<DidChangeWatchedFilesStruct> DidChangeWatchedFiles;

    bool WorkspaceFolders = false;

    bool Configuration = false;
};

enum CompletionItemKind : int {
    CIKText = 1,
    CIKMethod,
    CIKFunction,
    CIKConstructor,
    CIKField,
    CIKVariable,
    CIKClass,
    CIKInterface,
    CIKModule,
    CIKProperty,
    CIKUnit,
    CIKValue,
    CIKEnum,
    CIKKeyword,
    CIKSnippet,
    CIKColor,
    CIKFile,
    CIKReference,
    CIKFolder,
    CIKEnumMember,
    CIKConstant,
    CIKStruct,
    CIKEvent,
    CIKOperator,
    CIKTypeParameter,
};

using DocumentationFormat = std::string;

static const DocumentationFormat DFPlainText = "plaintext";

using CodeActionKind = std::string;

static const CodeActionKind CAKEmpty = "";
static const CodeActionKind CAKQuickFix = "quickfix";
static const CodeActionKind CAKRefactor = "refactor";
static const CodeActionKind CAKRefactorExtract = "refactor.extract";
static const CodeActionKind CAKRefactorInline = "refactor.inline";
static const CodeActionKind CAKRefactorRewrite = "refactor.rewrite";
static const CodeActionKind CAKSource = "source";
static const CodeActionKind CAKSourceOrganizeImports = "source.organizeImports";

struct TextDocumentClientCapabilities {
    struct DeclarationStruct {
        bool LinkSupport = false;
    };
    std::optional<DeclarationStruct> Declaration;

    struct DefinitionStruct {
        bool LinkSupport = false;
    };
    std::optional<DefinitionStruct> Definition;

    struct ImplementationStruct {
        bool LinkSupport = false;

        bool DynamicRegistration = false;
    };
    std::optional<ImplementationStruct> Implementation;

    struct TypeDefinitionStruct {
        bool LinkSupport = false;
    };
    std::optional<TypeDefinitionStruct> TypeDefinition;

    struct SynchronizationStruct {
        bool WillSave = false;
        bool DidSave = false;
        bool WillSaveWaitUntil = false;
    };
    std::optional<SynchronizationStruct> Synchronization;

    struct {
        struct {
            std::vector<int> ValueSet;
        } SymbolKind;

        bool HierarchicalDocumentSymbolSupport = false;
    } DocumentSymbol;

    struct FormattingStruct {
        bool DynamicRegistration = false;
    };
    std::optional<FormattingStruct> Formatting;

    struct RangeFormattingStruct {
        bool DynamicRegistration = false;
    };
    std::optional<RangeFormattingStruct> RangeFormatting;

    struct RenameStruct {
        bool DynamicRegistration = false;

        bool PrepareSupport = false;
    };
    std::optional<RenameStruct> Rename;

    struct SemanticHighlightingCapabilitiesStruct {
        bool SemanticHighlighting = false;
    };
    std::optional<SemanticHighlightingCapabilitiesStruct> SemanticHighlightingCapabilities;

    struct {
        bool DynamicRegistration = false;

        bool IsPreferredSupport = false;

        struct {
            struct {
                std::vector<lsp::CodeActionKind> ValueSet;
            } CodeActionKind;
        } CodeActionLiteralSupport;
    } CodeAction;

    struct {
        struct {
            std::vector<lsp::DocumentationFormat> DocumentationFormat;
            bool SnippetSupport = false;
        } CompletionItem;

        struct {
            std::vector<lsp::CompletionItemKind> ValueSet;
        } CompletionItemKind;

        bool ContextSupport = false;
    } Completion;

    struct SignatureHelpStruct {
        struct {
            struct {
                bool LabelOffsetSupport = false;
            } ParameterInformation;
        } SignatureInformation;
    };
    std::optional<SignatureHelpStruct> SignatureHelp;

    struct DocumentLinkStruct {
        bool DynamicRegistration = false;

        bool TooltipSupport = false;
    };
    std::optional<DocumentLinkStruct> DocumentLink;

    struct HoverStruct {
        std::vector<std::string> ContentFormat;
    };
    std::optional<HoverStruct> Hover;

    struct FoldingRangeStruct {
        bool DynamicRegistration = false;

        json11::Json RangeLimit;

        bool LineFoldingOnly = false;
    };
    std::optional<FoldingRangeStruct> FoldingRange;

    struct CallHierarchyStruct {
        bool DynamicRegistration = false;
    };
    std::optional<CallHierarchyStruct> CallHierarchy;

    struct ColorProviderStruct {
        bool DynamicRegistration = false;
    };
    std::optional<ColorProviderStruct> ColorProvider;
};

struct WindowClientCapabilities {
    bool WorkDoneProgress = false;
};

struct ClientCapabilities {
    WorkspaceClientCapabilities Workspace;
    TextDocumentClientCapabilities TextDocument;
    WindowClientCapabilities Window;
    json11::Json Experimental;

    // Below are Sourcegraph extensions. They do not live in lspext since
    // they are extending the field InitializeParams.Capabilities

    // XFilesProvider indicates the client provides support for
    // workspace/xfiles. This is a Sourcegraph extension.
    bool XFilesProvider = false;

    // XContentProvider indicates the client provides support for
    // textDocument/xcontent. This is a Sourcegraph extension.
    bool XContentProvider = false;

    // XCacheProvider indicates the client provides support for cache/get
    // and cache/set.
    bool XCacheProvider = false;
};

struct InitializeParams {
    int ProcessID = 0;

    // RootPath is DEPRECATED in favor of the RootURI field.
    std::string RootPath;

    DocumentURI RootURI;
    lsp::ClientInfo ClientInfo;
    lsp::Trace Trace;
    json11::Json InitializationOptions;
    ClientCapabilities Capabilities;

    json11::Json WorkDoneToken = "";
};

std::tuple<InitializeParams, std::string> InitializeParamsFromJson(const json11::Json& json);

struct Registration {
    std::string ID;
    std::string Method;
    json11::Json RegisterOptions;

    json11::Json to_json() const;
};

struct RegistrationParams {
    std::optional<std::vector<Registration>> Registrations;

    json11::Json to_json() const;
};

struct DefinitionParams {
    lsp::TextDocumentPositionParams TextDocumentPositionParams;
    lsp::WorkDoneProgressParams WorkDoneProgressParams;
    lspext::PartialResultParams PartialResultParams;
};

std::tuple<DefinitionParams, std::string> DefinitionParamsFromJson(const json11::Json& json);

// TextDocumentSyncKind is a DEPRECATED way to describe how text
// document syncing works. Use TextDocumentSyncOptions instead (or the
// Options field of TextDocumentSyncOptionsOrKind if you need to
// support JSON-(un)marshaling both).
enum TextDocumentSyncKind : int {
    TDSKNone = 0,
    TDSKFull = 1,
    TDSKIncremental = 2,
};

struct SaveOptions {
    bool IncludeText = false;

    json11::Json to_json() const;
};

struct TextDocumentSyncOptions {
    bool OpenClose = false;
    TextDocumentSyncKind Change = TDSKNone;
    bool WillSave = false;
    bool WillSaveWaitUntil = false;
    std::optional<SaveOptions> Save;

    json11::Json to_json() const;
};

// TextDocumentSyncOptions holds either a TextDocumentSyncKind or
// TextDocumentSyncOptions. The LSP API allows either to be specified
// in the (ServerCapabilities).TextDocumentSync field.
struct TextDocumentSyncOptionsOrKind {
    std::optional<TextDocumentSyncKind> Kind;
    std::optional<TextDocumentSyncOptions> Options;

    // MarshalJSON implements json.Marshaler.
    json11::Json to_json() const;
};

// UnmarshalJSON implements json.Unmarshaler.
std::tuple<TextDocumentSyncOptionsOrKind, std::string> TextDocumentSyncOptionsOrKindFromJson(const json11::Json& json);

struct CompletionOptions {
    bool ResolveProvider = false;
    std::vector<std::string> TriggerCharacters;

    json11::Json to_json() const;
};

struct DocumentOnTypeFormattingOptions {
    std::string FirstTriggerCharacter;
    std::vector<std::string> MoreTriggerCharacter;

    json11::Json to_json() const;
};

struct CodeActionOptions {
    bool ResolveProvider = false;

    json11::Json to_json() const;
};

struct CodeLensOptions {
    bool ResolveProvider = false;

    json11::Json to_json() const;
};

struct SignatureHelpOptions {
    std::vector<std::string> TriggerCharacters;

    json11::Json to_json() const;
};

struct ExecuteCommandOptions {
    std::optional<std::vector<std::string>> Commands;

    json11::Json to_json() const;
};

struct SemanticHighlightingOptions {
    std::vector<std::optional<std::vector<std::string>>> Scopes;

    json11::Json to_json() const;
};

using SemanticTokensProviderFull = std::string;

static const SemanticTokensProviderFull STPFNone = "";
static const SemanticTokensProviderFull STPFFull = "full";
static const SemanticTokensProviderFull STPFFullDelta = "full-delta";

struct SemanticTokensLegend {
    std::optional<std::vector<std::string>> TokenTypes;
    std::optional<std::vector<std::string>> TokenModifiers;

    json11::Json to_json() const;
};

struct SemanticTokensOptions {
    SemanticTokensLegend Legend;
    bool Range = false;
    SemanticTokensProviderFull Full;
    bool WorkDoneProgress = false;

    // from SemanticTokensRegistrationOptions
    lsp::DocumentSelector DocumentSelector;
    lsp::ID ID;

    json11::Json to_json() const;
};

struct ServerCapabilities {
    std::optional<TextDocumentSyncOptionsOrKind> TextDocumentSync;
    bool HoverProvider = false;
    std::optional<CompletionOptions> CompletionProvider;
    std::optional<SignatureHelpOptions> SignatureHelpProvider;
    bool DefinitionProvider = false;
    bool TypeDefinitionProvider = false;
    bool ReferencesProvider = false;
    bool DocumentHighlightProvider = false;
    bool DocumentSymbolProvider = false;
    bool WorkspaceSymbolProvider = false;
    bool ImplementationProvider = false;
    std::optional<CodeActionOptions> CodeActionProvider;
    std::optional<CodeLensOptions> CodeLensProvider;
    bool DocumentFormattingProvider = false;
    bool DocumentRangeFormattingProvider = false;
    std::optional<DocumentOnTypeFormattingOptions> DocumentOnTypeFormattingProvider;
    bool RenameProvider = false;
    std::optional<ExecuteCommandOptions> ExecuteCommandProvider;
    std::optional<SemanticHighlightingOptions> SemanticHighlighting;
    std::optional<SemanticTokensOptions> SemanticTokensProvider;

    // XWorkspaceReferencesProvider indicates the server provides support for
    // xworkspace/references. This is a Sourcegraph extension.
    bool XWorkspaceReferencesProvider = false;

    // XDefinitionProvider indicates the server provides support for
    // textDocument/xdefinition. This is a Sourcegraph extension.
    bool XDefinitionProvider = false;

    // XWorkspaceSymbolByProperties indicates the server provides support for
    // querying symbols by properties with WorkspaceSymbolParams.symbol. This
    // is a Sourcegraph extension.
    bool XWorkspaceSymbolByProperties = false;

    json11::Json Experimental;

    json11::Json to_json() const;
};

struct InitializeResult {
    ServerCapabilities Capabilities;

    json11::Json to_json() const;
};

struct SemanticTokensParams {
    TextDocumentIdentifier TextDocument;

    json11::Json WorkDoneToken = "";
    json11::Json PartialResultToken = "";
};

std::tuple<SemanticTokensParams, std::string> SemanticTokensParamsFromJson(const json11::Json& json);

struct SemanticTokens {
    std::string ResultID;
    std::optional<std::vector<uint64_t>> Data;

    json11::Json to_json() const;
};

enum InsertTextFormat : int {
    ITFPlainText = 1,
    ITFSnippet = 2,
};

struct CompletionItem {
    std::string Label;
    CompletionItemKind Kind = CompletionItemKind(0);
    std::string Detail;
    std::string Documentation;
    std::string SortText;
    std::string FilterText;
    std::string InsertText;
    lsp::InsertTextFormat InsertTextFormat = lsp::InsertTextFormat(0);
    std::optional<lsp::TextEdit> TextEdit;
    json11::Json Data;

    json11::Json to_json() const;
};

enum CompletionTriggerKind : int {
    CTKInvoked = 1,
    CTKTriggerCharacter = 2,
};

struct CompletionContext {
    CompletionTriggerKind TriggerKind = CompletionTriggerKind(0);
    std::string TriggerCharacter;
};

struct CompletionParams {
    lsp::TextDocumentPositionParams TextDocumentPositionParams;
    CompletionContext Context;
};

std::tuple<CompletionParams, std::string> CompletionParamsFromJson(const json11::Json& json);

struct SignatureHelpParams {
    lsp::TextDocumentPositionParams TextDocumentPositionParams;
    lsp::WorkDoneProgressParams WorkDoneProgressParams;
    CompletionContext Context;
};

std::tuple<SignatureHelpParams, std::string> SignatureHelpParamsFromJson(const json11::Json& json);

struct ParameterInformation {
    std::string Label;
    MarkupContent Documentation;

    json11::Json to_json() const;
};

struct SignatureInformation {
    std::string Label;
    std::string Documentation;
    std::vector<ParameterInformation> Parameters;

    json11::Json to_json() const;
};

struct SignatureHelp {
    std::optional<std::vector<SignatureInformation>> Signatures;
    int ActiveSignature = 0;
    int ActiveParameter = 0;

    json11::Json to_json() const;
};

struct ConfigurationItem {
    std::string ScopeURI;
    std::string Section;

    json11::Json to_json() const;
};

struct ConfigurationParams {
    std::optional<std::vector<ConfigurationItem>> Items;

    json11::Json to_json() const;
};

struct CodeActionContext {
    std::vector<Diagnostic> Diagnostics;
};

struct CodeActionParams {
    TextDocumentIdentifier TextDocument;
    lsp::Range Range;
    CodeActionContext Context;
};

std::tuple<CodeActionParams, std::string> CodeActionParamsFromJson(const json11::Json& json);

struct CodeAction {
    std::string Title;
    CodeActionKind Kind;
    std::vector<Diagnostic> Diagnostics;
    bool IsPreferred = false;
    std::optional<WorkspaceEdit> Edit;
    std::optional<lsp::Command> Command;
    std::optional<json11::Json> Data;

    json11::Json to_json() const;
};

std::tuple<CodeAction, std::string> CodeActionFromJson(const json11::Json& json);

struct DidOpenTextDocumentParams {
    TextDocumentItem TextDocument;
};

std::tuple<DidOpenTextDocumentParams, std::string> DidOpenTextDocumentParamsFromJson(const json11::Json& json);

struct TextDocumentContentChangeEvent {
    std::optional<lsp::Range> Range;
    uint64_t RangeLength = 0;
    std::string Text;
};

struct DidChangeTextDocumentParams {
    VersionedTextDocumentIdentifier TextDocument;
    std::vector<TextDocumentContentChangeEvent> ContentChanges;
};

std::tuple<DidChangeTextDocumentParams, std::string> DidChangeTextDocumentParamsFromJson(const json11::Json& json);

struct DidChangeConfigurationParams {
    json11::Json Settings;
};

std::tuple<DidChangeConfigurationParams, std::string> DidChangeConfigurationParamsFromJson(const json11::Json& json);

struct FileEvent {
    DocumentURI URI;
    int Type = 0;
};

struct DidChangeWatchedFilesParams {
    std::vector<FileEvent> Changes;
};

std::tuple<DidChangeWatchedFilesParams, std::string> DidChangeWatchedFilesParamsFromJson(const json11::Json& json);

struct PublishDiagnosticsParams {
    DocumentURI URI;
    std::optional<std::vector<Diagnostic>> Diagnostics;

    json11::Json to_json() const;
};

}  // namespace poryscript::lsp
