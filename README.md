# poryscript-pls

[![Actions Status](https://github.com/huderlem/poryscript-pls/workflows/C%2B%2B/badge.svg)](https://github.com/huderlem/poryscript-pls/actions)

The language server for [Poryscript](https://github.com/huderlem/poryscript).

## Local Development Setup

The language server is written in C++17. Building it takes `make` and g++ or clang++. On Windows, use an [MSYS2](https://www.msys2.org/) UCRT64 shell with the `make` and `mingw-w64-ucrt-x86_64-gcc` packages.

Clone the repository with its submodule, which holds the Poryscript sources.
```
git clone --recurse-submodules https://github.com/huderlem/poryscript-pls
```

If you already have a clone, run `git submodule update --init` in it instead.

Then, build it!
```
make
```

Run the tests. Except on Windows, they need `python3`, for the session tests in `tests/session/`.
```
make check
```

## Testing with the Poryscript VS Code Extension

Clone the Poryscript Language Extension repository.
```
git clone https://github.com/SBird1337/poryscript-language
```

In `client/src/extension.ts`, replace the executable path with hardcoded paths to your Poryscript language server binary (`poryscript-pls`).
```ts
const debugPlsPath = "your\\path\\to\\poryscript-pls.exe";
const releasePlsPath = "your\\path\\to\\poryscript-pls.exe";
```

Launch the extension as usual (e.g. pressing `F5`) to test the `poryscript-pls` server.  **Windows Note**: It doesn't seem to load properly if the project you load in the `Extension Development Host` is located in the WSL filesystem, so make sure you're testing in a normal Windows environment.

## Notes

The language server was originally written in Go, and was rewritten in C++ along with Poryscript itself. The files `src/lsp_*` and `src/lspext_partial.h` are a port of a modified copy of Sourcegraph's [go-lsp](https://github.com/sourcegraph/go-lsp) bindings for the [LSP specification](https://microsoft.github.io/language-server-protocol/specifications/specification-current/); `src/lsp_LICENSE.txt` is its license. `src/jsonrpc2.*` is modeled on Sourcegraph's [jsonrpc2](https://github.com/sourcegraph/jsonrpc2) library.

The transcripts in `tests/session/transcripts/` were recorded from the Go server, and the tests compare the C++ server's messages with them.
