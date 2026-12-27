#include <cstdint>
#include <optional>
#include <string>
#include <tuple>
#include <vector>

#include "doctest.h"
#include "json11.hpp"

#include "lsp_semantic_token_encode.h"
#include "lsp_service.h"
#include "lsp_structures.h"
#include "plsutil.h"

namespace poryscript::lsp {

static json11::Json parseJson(const std::string& data);

static json11::Json parseJson(const std::string& data)
{
    auto [json, err] = jsonParse(data);
    REQUIRE(err == "");
    return json;
}

TEST_CASE("TestTextDocumentSyncOptionsOrKind_MarshalUnmarshalJSON")
{
    struct test {
        std::string data;
        TextDocumentSyncOptionsOrKind want;
    };
    std::vector<test> tests(2);

    tests[0].data = "2";
    tests[0].want.Options.emplace();
    tests[0].want.Options->OpenClose = true;
    tests[0].want.Options->Change = TDSKIncremental;
    tests[0].want.Kind = TextDocumentSyncKind(2);

    tests[1].data = R"({"openClose":true,"change":1,"save":{"includeText":true}})";
    tests[1].want.Options.emplace();
    tests[1].want.Options->OpenClose = true;
    tests[1].want.Options->Change = TDSKFull;
    tests[1].want.Options->Save.emplace();
    tests[1].want.Options->Save->IncludeText = true;

    for (const test& tt : tests) {
        CAPTURE(tt.data);
        auto [got, err] = TextDocumentSyncOptionsOrKindFromJson(parseJson(tt.data));
        CHECK(err == "");
        CHECK((got.Kind == tt.want.Kind));
        REQUIRE(got.Options.has_value());
        CHECK(got.Options->OpenClose == tt.want.Options->OpenClose);
        CHECK(got.Options->Change == tt.want.Options->Change);
        CHECK(got.Options->WillSave == tt.want.Options->WillSave);
        CHECK(got.Options->WillSaveWaitUntil == tt.want.Options->WillSaveWaitUntil);
        REQUIRE(got.Options->Save.has_value() == tt.want.Options->Save.has_value());
        if (got.Options->Save.has_value()) {
            CHECK(got.Options->Save->IncludeText == tt.want.Options->Save->IncludeText);
        }
        std::string data = jsonMarshal(got);
        CHECK_MESSAGE(json11::Json(got) == parseJson(tt.data), data);
    }
}

// The expected values of the tests below come from running the Go package with Go
// 1.19.13.

// This is what onInitialize returns.
TEST_CASE("InitializeResult")
{
    InitializeResult result;
    result.Capabilities.TextDocumentSync.emplace();
    result.Capabilities.TextDocumentSync->Options.emplace();
    result.Capabilities.TextDocumentSync->Options->OpenClose = true;
    result.Capabilities.TextDocumentSync->Options->Change = TDSKFull;
    result.Capabilities.CompletionProvider.emplace();
    result.Capabilities.SignatureHelpProvider.emplace();
    result.Capabilities.SignatureHelpProvider->TriggerCharacters = {"(", ","};
    result.Capabilities.SemanticTokensProvider.emplace();
    result.Capabilities.SemanticTokensProvider->Full = STPFFull;
    result.Capabilities.SemanticTokensProvider->Legend.TokenTypes = {"keyword", "function", "enumMember", "variable"};
    result.Capabilities.DefinitionProvider = true;
    result.Capabilities.CodeActionProvider.emplace();
    result.Capabilities.CodeActionProvider->ResolveProvider = true;
    json11::Json want = parseJson(R"({"capabilities":{"textDocumentSync":{"openClose":true,"change":1},"completionProvider":{},"signatureHelpProvider":{"triggerCharacters":["(",","]},"definitionProvider":true,"codeActionProvider":{"resolveProvider":true},"semanticTokensProvider":{"legend":{"tokenTypes":["keyword","function","enumMember","variable"],"tokenModifiers":null},"full":true,"id":0}}})");
    CHECK(jsonMarshal(result) == jsonMarshal(want));
}

TEST_CASE("NilAndEmptySlices")
{
    SignatureHelp help;
    CHECK(jsonMarshal(help) == R"({"activeParameter": 0, "activeSignature": 0, "signatures": null})");
    help.Signatures.emplace();
    CHECK(jsonMarshal(help) == R"({"activeParameter": 0, "activeSignature": 0, "signatures": []})");

    SemanticTokens tokens;
    CHECK(jsonMarshal(tokens) == R"({"data": null})");
    tokens.Data = SemanticTokenBuilder().Build();
    CHECK(jsonMarshal(tokens) == R"({"data": []})");

    CHECK(jsonMarshal(RegistrationParams()) == R"({"registrations": null})");
    CHECK(jsonMarshal(ConfigurationParams()) == R"({"items": null})");
    CHECK(jsonMarshal(PublishDiagnosticsParams()) == R"({"diagnostics": null, "uri": ""})");
}

TEST_CASE("OmitEmpty")
{
    CompletionItem item;
    CHECK(jsonMarshal(item) == R"({"label": ""})");
    // omitempty doesn't leave out a pointer to an empty struct, or an interface{}
    // that holds an empty value.
    item.TextEdit.emplace();
    item.TextEdit->Range.End.Line = 1;
    item.TextEdit->Range.End.Character = 2;
    item.Data = false;
    CHECK(jsonMarshal(item) == R"({"data": false, "label": "", "textEdit": {"newText": "", "range": {"end": {"character": 2, "line": 1}, "start": {"character": 0, "line": 0}}}})");

    // Nor a struct.
    SignatureInformation information;
    information.Parameters.emplace_back();
    CHECK(jsonMarshal(information) == R"({"label": "", "parameters": [{"documentation": {"kind": "", "value": ""}, "label": ""}]})");
}

TEST_CASE("CodeActionRoundTrip")
{
    struct test {
        std::string data;
        std::string want;
    };
    std::vector<test> tests = {
        {R"({})", R"({"title": ""})"},
        {R"({"data":null})", R"({"data": null, "title": ""})"},
        {R"({"DATA":{"line":1}})", R"({"data": {"line": 1}, "title": ""})"},
        {R"({"data":0,"diagnostics":[]})", R"({"data": 0, "title": ""})"},
        {R"({"command":null})", R"({"title": ""})"},
        {R"({"command":{}})", R"({"command": {"arguments": null, "command": "", "title": ""}, "title": ""})"},
        {R"({"command":{"arguments":[]}})", R"({"command": {"arguments": [], "command": "", "title": ""}, "title": ""})"},
        {R"({"command":{"arguments":[null,1.5]}})", R"({"command": {"arguments": [null, 1.5], "command": "", "title": ""}, "title": ""})"},
        {R"({"edit":{}})", R"({"edit": {"changes": null}, "title": ""})"},
        {R"({"edit":{"changes":{}}})", R"({"edit": {"changes": {}}, "title": ""})"},
        {R"({"edit":{"changes":{"a":null,"b":[]}}})", R"({"edit": {"changes": {"a": null, "b": []}}, "title": ""})"},
    };
    for (const test& tt : tests) {
        CAPTURE(tt.data);
        auto [action, err] = CodeActionFromJson(parseJson(tt.data));
        CHECK(err == "");
        CHECK(jsonMarshal(action) == tt.want);
    }
}

TEST_CASE("SemanticTokensProviderFull")
{
    SemanticTokensOptions opts;
    opts.ID.IsString = true;
    CHECK(jsonMarshal(opts) == R"({"id": "", "legend": {"tokenModifiers": null, "tokenTypes": null}})");
    opts.Full = STPFFull;
    CHECK(json11::Json(opts)["full"].dump() == "true");
    opts.Full = STPFFullDelta;
    CHECK(json11::Json(opts)["full"].dump() == R"({"delta": true})");
    opts.Full = "x";
    CHECK(json11::Json(opts)["full"].dump() == "{}");
}

TEST_CASE("PointerFields")
{
    auto [params, err] = DidChangeTextDocumentParamsFromJson(parseJson(R"({"textDocument":{"uri":"u","version":3},"contentChanges":[{"text":"a"},{"range":null},{"range":{"end":{"line":4}},"rangeLength":5}]})"));
    CHECK(err == "");
    CHECK(params.TextDocument.TextDocumentIdentifier.URI == "u");
    CHECK(params.TextDocument.Version == 3);
    REQUIRE(params.ContentChanges.size() == 3);
    CHECK(params.ContentChanges[0].Text == "a");
    CHECK(!params.ContentChanges[0].Range.has_value());
    CHECK(!params.ContentChanges[1].Range.has_value());
    REQUIRE(params.ContentChanges[2].Range.has_value());
    CHECK(params.ContentChanges[2].Range->End.Line == 4);
    CHECK(params.ContentChanges[2].RangeLength == 5);
}

TEST_CASE("EmbeddedStructs")
{
    auto [params, err] = DefinitionParamsFromJson(parseJson(R"({"textDocument":{"uri":"u"},"position":{"line":1,"character":2},"workDoneToken":"w","id":"i","patch":[1]})"));
    CHECK(err == "");
    CHECK(params.TextDocumentPositionParams.TextDocument.URI == "u");
    CHECK(params.TextDocumentPositionParams.Position.Line == 1);
    CHECK(params.TextDocumentPositionParams.Position.Character == 2);
    CHECK(params.WorkDoneProgressParams.WorkDoneToken == "w");
    CHECK(params.PartialResultParams.ID.Str == "i");
    CHECK(params.PartialResultParams.ID.IsString);
    CHECK(params.PartialResultParams.Patch.dump() == "[1]");

    std::tie(params, err) = DefinitionParamsFromJson(parseJson(R"({"id":7})"));
    CHECK(err == "");
    CHECK(params.PartialResultParams.ID.Num == 7);
    CHECK(!params.PartialResultParams.ID.IsString);
}

TEST_CASE("InitializeParams")
{
    auto [params, err] = InitializeParamsFromJson(parseJson(R"({"processId":null,"capabilities":{"workspace":{"configuration":true,"workspaceFolders":true,"executeCommand":{}},"textDocument":{"completion":{"completionItemKind":{"valueSet":[1,25]}},"hover":null}}})"));
    CHECK(err == "");
    CHECK(params.ProcessID == 0);
    CHECK(params.Capabilities.Workspace.Configuration);
    CHECK(params.Capabilities.Workspace.WorkspaceFolders);
    CHECK(params.Capabilities.Workspace.ExecuteCommand.has_value());
    CHECK(!params.Capabilities.Workspace.DidChangeWatchedFiles.has_value());
    CHECK((params.Capabilities.TextDocument.Completion.CompletionItemKind.ValueSet == std::vector<CompletionItemKind>{CIKText, CIKTypeParameter}));
    CHECK(!params.Capabilities.TextDocument.Hover.has_value());
}

// The client sees these errors.
TEST_CASE("TypeErrors")
{
    std::string err;
    std::tie(std::ignore, err) = CompletionParamsFromJson(parseJson("[]"));
    CHECK(err == "json: cannot unmarshal array into Go value of type lsp.CompletionParams");
    std::tie(std::ignore, err) = CompletionParamsFromJson(parseJson(R"({"position":5})"));
    CHECK(err == "json: cannot unmarshal number into Go struct field CompletionParams.position of type lsp.Position");
    std::tie(std::ignore, err) = CompletionParamsFromJson(parseJson(R"({"position":{"line":1.5}})"));
    CHECK(err == "json: cannot unmarshal number 1.5 into Go struct field Position.position.line of type int");
    std::tie(std::ignore, err) = CompletionParamsFromJson(parseJson(R"({"textDocument":{"uri":true}})"));
    CHECK(err == "json: cannot unmarshal bool into Go struct field TextDocumentIdentifier.textDocument.uri of type lsp.DocumentURI");
    std::tie(std::ignore, err) = DefinitionParamsFromJson(parseJson(R"({"id":-1})"));
    CHECK(err == "json: cannot unmarshal number into Go struct field DefinitionParams.id of type string");
    std::tie(std::ignore, err) = DidChangeTextDocumentParamsFromJson(parseJson(R"({"contentChanges":[{"rangeLength":-1}]})"));
    CHECK(err == "json: cannot unmarshal number -1 into Go struct field TextDocumentContentChangeEvent.contentChanges.rangeLength of type uint");
    std::tie(std::ignore, err) = InitializeParamsFromJson(parseJson(R"({"capabilities":{"workspace":{"configuration":1}}})"));
    CHECK(err == "json: cannot unmarshal number into Go struct field WorkspaceClientCapabilities.capabilities.workspace.configuration of type bool");
    std::tie(std::ignore, err) = InitializeParamsFromJson(parseJson(R"({"capabilities":{"textDocument":{"completion":{"completionItemKind":{"valueSet":[1,"2"]}}}}})"));
    CHECK(err == "json: cannot unmarshal string into Go struct field .capabilities.textDocument.completion.completionItemKind.valueSet of type lsp.CompletionItemKind");
    std::tie(std::ignore, err) = CodeActionParamsFromJson(parseJson(R"({"context":{"diagnostics":[{},{"code":true}]}})"));
    CHECK(err == "json: cannot unmarshal bool into Go struct field Diagnostic.context.diagnostics.code of type string");
    std::tie(std::ignore, err) = CodeActionFromJson(parseJson(R"({"edit":{"changes":{"a":[{"range":[]}]}}})"));
    CHECK(err == "json: cannot unmarshal array into Go struct field TextEdit.edit.changes.range of type lsp.Range");
    std::tie(std::ignore, err) = CodeActionFromJson(parseJson(R"({"edit":{"changes":{"a":5}}})"));
    CHECK(err == "json: cannot unmarshal number into Go struct field WorkspaceEdit.edit.changes of type []lsp.TextEdit");
    std::tie(std::ignore, err) = CodeActionFromJson(parseJson(R"({"edit":{"changes":5}})"));
    CHECK(err == "json: cannot unmarshal number into Go struct field WorkspaceEdit.edit.changes of type map[string][]lsp.TextEdit");
    std::tie(std::ignore, err) = TextDocumentSyncOptionsOrKindFromJson(parseJson(R"("a")"));
    CHECK(err == "json: cannot unmarshal string into Go value of type lsp.TextDocumentSyncOptions");
}

// Go converts a negative difference or length to a 64-bit unsigned integer.
TEST_CASE("SemanticTokenBuilder")
{
    SemanticTokenBuilder b;
    b.AddToken(2, 5, 3, 1, 0);
    b.AddToken(2, 9, 4, 2, 1);
    b.AddToken(4, 3, 0, 0, 0);
    b.AddToken(3, 1, -2, 3, 0);
    CHECK((b.Build() == std::vector<uint64_t>{2, 5, 3, 1, 0, 0, 4, 4, 2, 1, 2, 3, 0, 0, 0, 18446744073709551615u, 1, 18446744073709551614u, 3, 0}));
}

// These cover the keys that the tests above don't.
TEST_CASE("EncodedKeys")
{
    Range range;
    range.Start.Line = 1;
    range.Start.Character = 2;
    range.End.Line = 3;
    range.End.Character = 4;

    Location location;
    location.URI = "u";
    location.Range = range;
    CHECK(json11::Json(location) == parseJson(R"({"uri":"u","range":{"start":{"line":1,"character":2},"end":{"line":3,"character":4}}})"));

    CompletionItem item;
    item.Label = "l";
    item.Kind = CIKFunction;
    item.Detail = "d";
    item.Documentation = "doc";
    item.SortText = "s";
    item.FilterText = "f";
    item.InsertText = "i";
    item.InsertTextFormat = ITFSnippet;
    CHECK(json11::Json(item) == parseJson(R"({"label":"l","kind":3,"detail":"d","documentation":"doc","sortText":"s","filterText":"f","insertText":"i","insertTextFormat":2})"));

    ConfigurationParams configuration;
    configuration.Items.emplace(2);
    configuration.Items->front().ScopeURI = "u";
    configuration.Items->front().Section = "s";
    CHECK(json11::Json(configuration) == parseJson(R"({"items":[{"scopeUri":"u","section":"s"},{}]})"));

    RegistrationParams registration;
    registration.Registrations.emplace(2);
    registration.Registrations->front().ID = "i";
    registration.Registrations->front().Method = "m";
    registration.Registrations->front().RegisterOptions = json11::Json::object{{"a", 1}};
    CHECK(json11::Json(registration) == parseJson(R"({"registrations":[{"id":"i","method":"m","registerOptions":{"a":1}},{"id":"","method":""}]})"));

    PublishDiagnosticsParams diagnostics;
    diagnostics.URI = "u";
    diagnostics.Diagnostics.emplace(2);
    diagnostics.Diagnostics->front().Range = range;
    diagnostics.Diagnostics->front().Severity = Hint;
    diagnostics.Diagnostics->front().Code = "c";
    diagnostics.Diagnostics->front().Source = "s";
    diagnostics.Diagnostics->front().Message = "m";
    CHECK(json11::Json(diagnostics) == parseJson(R"({"uri":"u","diagnostics":[{"range":{"start":{"line":1,"character":2},"end":{"line":3,"character":4}},"severity":4,"code":"c","source":"s","message":"m"},{"range":{"start":{"line":0,"character":0},"end":{"line":0,"character":0}},"message":""}]})"));

    TextDocumentSyncOptions sync;
    sync.Save.emplace();
    CHECK(json11::Json(sync) == parseJson(R"({"change":0,"save":{"includeText":false}})"));

    SemanticTokensOptions tokens;
    tokens.DocumentSelector.resize(2);
    tokens.DocumentSelector[0].Language = "l";
    tokens.DocumentSelector[0].Scheme = "s";
    tokens.DocumentSelector[0].Pattern = "p";
    CHECK(json11::Json(tokens) == parseJson(R"({"legend":{"tokenTypes":null,"tokenModifiers":null},"document_selector":[{"language":"l","scheme":"s","pattern":"p"},{}],"id":0})"));
}

TEST_CASE("DecodedKeys")
{
    auto [action, actionErr] = CodeActionParamsFromJson(parseJson(R"({"textDocument":{"uri":"u"},"range":{"start":{"line":1,"character":2},"end":{"line":3,"character":4}},"context":{"diagnostics":[{"range":{"end":{"character":5}},"severity":2,"code":"c","source":"s","message":"m"}]}})"));
    CHECK(actionErr == "");
    CHECK(action.TextDocument.URI == "u");
    CHECK(action.Range.Start.Line == 1);
    CHECK(action.Range.Start.Character == 2);
    CHECK(action.Range.End.Line == 3);
    CHECK(action.Range.End.Character == 4);
    REQUIRE(action.Context.Diagnostics.size() == 1);
    CHECK(action.Context.Diagnostics[0].Range.End.Character == 5);
    CHECK(action.Context.Diagnostics[0].Severity == Warning);
    CHECK(action.Context.Diagnostics[0].Code == "c");
    CHECK(action.Context.Diagnostics[0].Source == "s");
    CHECK(action.Context.Diagnostics[0].Message == "m");

    auto [initialize, initializeErr] = InitializeParamsFromJson(parseJson(R"({"processId":12,"rootPath":"p","rootUri":"u","clientInfo":{"name":"n","version":"v"},"trace":"off","workDoneToken":"w","capabilities":{}})"));
    CHECK(initializeErr == "");
    CHECK(initialize.ProcessID == 12);
    CHECK(initialize.RootPath == "p");
    CHECK(initialize.RootURI == "u");
    CHECK(initialize.ClientInfo.Name == "n");
    CHECK(initialize.ClientInfo.Version == "v");
    CHECK(initialize.Trace == "off");
    CHECK(initialize.WorkDoneToken == "w");

    auto [open, openErr] = DidOpenTextDocumentParamsFromJson(parseJson(R"({"textDocument":{"uri":"u","languageId":"l","version":3,"text":"t"}})"));
    CHECK(openErr == "");
    CHECK(open.TextDocument.URI == "u");
    CHECK(open.TextDocument.LanguageID == "l");
    CHECK(open.TextDocument.Version == 3);
    CHECK(open.TextDocument.Text == "t");

    auto [files, filesErr] = DidChangeWatchedFilesParamsFromJson(parseJson(R"({"changes":[{"uri":"u","type":2},{}]})"));
    CHECK(filesErr == "");
    REQUIRE(files.Changes.size() == 2);
    CHECK(files.Changes[0].URI == "u");
    CHECK(files.Changes[0].Type == 2);
    CHECK(files.Changes[1].URI == "");
    CHECK(files.Changes[1].Type == 0);
}

// Go gives an error for these numbers, but the LSP specification allows them.
TEST_CASE("NumericDiagnosticCode")
{
    struct test {
        std::string code;
        std::string want;
    };
    std::vector<test> tests = {
        {R"("code":80001,)", R"("code":80001,)"},
        {R"("code":0,)", R"("code":0,)"},
        {R"("code":-32603,)", R"("code":-32603,)"},
        {R"("code":4294967296,)", R"("code":4294967296,)"},
        {R"("code":"80001",)", R"("code":"80001",)"},
        {R"("code":"",)", ""},
        {R"("code":null,)", ""},
        {"", ""},
    };
    for (const test& tt : tests) {
        CAPTURE(tt.code);
        // The server sends back the action that it gets in codeAction/resolve.
        auto [action, err] = CodeActionFromJson(parseJson(R"({"title":"","diagnostics":[{)" + tt.code + R"("range":{},"message":"m"}]})"));
        CHECK(err == "");
        CHECK(json11::Json(action) == parseJson(R"({"title":"","diagnostics":[{)" + tt.want + R"("range":{"start":{"line":0,"character":0},"end":{"line":0,"character":0}},"message":"m"}]})"));
    }

    auto [diagnostic, err] = DiagnosticFromJson(parseJson("{}"));
    CHECK(err == "");
    CHECK(diagnostic.Code == "");
    std::tie(diagnostic, err) = DiagnosticFromJson(parseJson(R"({"code":5})"));
    CHECK(err == "");
    CHECK(diagnostic.Code == 5);
    CHECK(diagnostic.Code != "5");
}

TEST_CASE("NumericProgressTokens")
{
    json11::Json json = parseJson(R"({"workDoneToken":0,"partialResultToken":7})");
    auto [initialize, initializeErr] = InitializeParamsFromJson(json);
    CHECK(initializeErr == "");
    CHECK(initialize.WorkDoneToken == 0);
    auto [definition, definitionErr] = DefinitionParamsFromJson(json);
    CHECK(definitionErr == "");
    CHECK(definition.WorkDoneProgressParams.WorkDoneToken == 0);
    auto [help, helpErr] = SignatureHelpParamsFromJson(json);
    CHECK(helpErr == "");
    CHECK(help.WorkDoneProgressParams.WorkDoneToken == 0);
    auto [tokens, tokensErr] = SemanticTokensParamsFromJson(json);
    CHECK(tokensErr == "");
    CHECK(tokens.WorkDoneToken == 0);
    CHECK(tokens.PartialResultToken == 7);

    std::tie(tokens, tokensErr) = SemanticTokensParamsFromJson(parseJson(R"({"workDoneToken":"w","partialResultToken":"p"})"));
    CHECK(tokensErr == "");
    CHECK(tokens.WorkDoneToken == "w");
    CHECK(tokens.PartialResultToken == "p");
    std::tie(tokens, tokensErr) = SemanticTokensParamsFromJson(parseJson("{}"));
    CHECK(tokensErr == "");
    CHECK(tokens.WorkDoneToken == "");
    CHECK(tokens.PartialResultToken == "");
}

// The error texts are Go's.
TEST_CASE("IntegerOrStringErrors")
{
    struct test {
        std::string value;
        std::string want;
    };
    std::vector<test> tests = {
        {"true", "bool"},
        {"[1]", "array"},
        {"{}", "object"},
        {"1.5", "number"},
        {"1e30", "number"},
    };
    for (const test& tt : tests) {
        CAPTURE(tt.value);
        std::string err;
        std::tie(std::ignore, err) = DiagnosticFromJson(parseJson(R"({"code":)" + tt.value + "}"));
        CHECK(err == "json: cannot unmarshal " + tt.want + " into Go struct field Diagnostic.code of type string");
        std::tie(std::ignore, err) = InitializeParamsFromJson(parseJson(R"({"workDoneToken":)" + tt.value + "}"));
        CHECK(err == "json: cannot unmarshal " + tt.want + " into Go struct field InitializeParams.workDoneToken of type string");
        std::tie(std::ignore, err) = DefinitionParamsFromJson(parseJson(R"({"workDoneToken":)" + tt.value + "}"));
        CHECK(err == "json: cannot unmarshal " + tt.want + " into Go struct field DefinitionParams.workDoneToken of type string");
        std::tie(std::ignore, err) = SignatureHelpParamsFromJson(parseJson(R"({"workDoneToken":)" + tt.value + "}"));
        CHECK(err == "json: cannot unmarshal " + tt.want + " into Go struct field SignatureHelpParams.workDoneToken of type string");
        std::tie(std::ignore, err) = SemanticTokensParamsFromJson(parseJson(R"({"workDoneToken":)" + tt.value + "}"));
        CHECK(err == "json: cannot unmarshal " + tt.want + " into Go struct field SemanticTokensParams.workDoneToken of type string");
        std::tie(std::ignore, err) = SemanticTokensParamsFromJson(parseJson(R"({"partialResultToken":)" + tt.value + "}"));
        CHECK(err == "json: cannot unmarshal " + tt.want + " into Go struct field SemanticTokensParams.partialResultToken of type string");
    }
}

}  // namespace poryscript::lsp
