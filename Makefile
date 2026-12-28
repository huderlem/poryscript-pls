# The poryscript sources come from the poryscript/ submodule:
#   git submodule update --init

.PHONY: all go check check-session clean FORCE

EXE :=
MANIFEST_OBJECT :=
ifeq ($(OS),Windows_NT)
    EXE := .exe
    # The server must run outside an MSYS2 shell, without MinGW's DLLs
    LDFLAGS += -static
    # libstdc++'s regex can overflow the default 2 MB stack on a long line, and Linux
    # gives 8 MB
    LDFLAGS += -Wl,--stack,8388608
    # The manifest makes file names UTF-8, as they are everywhere else
    MANIFEST_OBJECT = $(OBJ_DIR)/src/poryscript-pls.o
    WINDRES ?= windres
endif
TARGET := poryscript-pls$(EXE)

# "make check" builds and runs the unit tests, and the session tests, which need
# python3. Add STRICT=1 to turn warnings into errors, and SANITIZE=1 to catch
# memory errors and undefined behavior (not available with MinGW). Both also work
# without "check", to build the server that way. See poryscript's STYLE.md for why
# each flag is here.
CXX      ?= g++
CXXFLAGS := -std=c++17 -O2 -Wall -Wextra -Wno-unused-parameter

# Each configuration has its own build directory, so their objects never mix
override OBJ_DIR := build/release
ifeq ($(STRICT),1)
    override OBJ_DIR := build/strict
    CXXFLAGS += -Werror -Wpedantic -Wold-style-cast -Wnon-virtual-dtor -g -O1 -D_GLIBCXX_ASSERTIONS
endif
ifeq ($(SANITIZE),1)
    override OBJ_DIR := $(OBJ_DIR)-sanitize
    CXXFLAGS += -fsanitize=address,undefined,float-cast-overflow -fno-sanitize-recover=all -fno-omit-frame-pointer
endif
# The sanitizers make g++ 15 warn about uninitialized memory inside <regex>. clang++
# has no such warning, and must be told not to complain about the unknown option.
ifeq ($(STRICT)$(SANITIZE),11)
    CXXFLAGS += -Wno-maybe-uninitialized -Wno-unknown-warning-option
endif

# Everything in poryscript but its command line
PORYSCRIPT_SOURCES := $(filter-out poryscript/src/main.cpp,$(wildcard poryscript/src/*.cpp)) poryscript/vendor/json11.cpp

# With two files of the same name, an #include could find the wrong one. Case is
# ignored, as it is by the file systems of Windows and macOS.
ifneq ($(MAKECMDGOALS),clean)
    lowercase = $(shell echo $(notdir $(1)) | tr A-Z a-z)
    CLASHES := $(filter-out main.cpp,$(filter $(call lowercase,$(wildcard src/* tests/*)),$(call lowercase,$(wildcard poryscript/src/* poryscript/vendor/*))))
    ifneq ($(CLASHES),)
        $(error poryscript/ already has a file named $(CLASHES). Rename the one in src/ or tests/; see the poryscript-pls section of poryscript's STYLE.md)
    endif
endif

SOURCES := $(wildcard src/*.cpp) $(PORYSCRIPT_SOURCES)
OBJECTS := $(SOURCES:%.cpp=$(OBJ_DIR)/%.o)

# src/main.cpp is left out because the test runner has its own main(). poryscript's
# fmtsprintf_test.cpp checks the fmtSprintf calls in the src/ it is run next to.
TEST_SOURCES := $(filter-out src/main.cpp,$(SOURCES)) $(wildcard tests/*.cpp) poryscript/tests/fmtsprintf_test.cpp
TEST_OBJECTS := $(TEST_SOURCES:%.cpp=$(OBJ_DIR)/%.o)
TEST_RUNNER  := $(OBJ_DIR)/run_tests$(EXE)

$(TARGET): $(OBJECTS) $(MANIFEST_OBJECT) build/config
	$(CXX) $(CXXFLAGS) -o $@ $(OBJECTS) $(MANIFEST_OBJECT) $(LDFLAGS)

all: $(TARGET)

# Every configuration builds the same $(TARGET), so this file changes, and
# $(TARGET) is linked again, only when the configuration does.
build/config: FORCE
	@mkdir -p $(@D)
	@[ "`cat $@ 2>/dev/null`" = "$(OBJ_DIR)" ] || echo $(OBJ_DIR) > $@

# The Go version, to compare the C++ one with
go:
	go build -o build/poryscript-pls-go$(EXE)

# The session tests come last, so that the unit tests also run without python3. They are left
# out on Windows, where MSYS2 has no python3 by default.
check: $(TEST_RUNNER) $(TARGET)
	./$(TEST_RUNNER)
ifneq ($(OS),Windows_NT)
	$(CHECK_SESSION)
endif

# Compares the server's messages with the Go server's
check-session: $(TARGET)
	$(CHECK_SESSION)

CHECK_SESSION = python3 tests/session/fakeclient.py --check ./$(TARGET)

$(TEST_RUNNER): $(TEST_OBJECTS)
	$(CXX) $(CXXFLAGS) -o $@ $^ $(LDFLAGS)

clean:
	rm -rf build
	rm -f $(TARGET)

# -MMD skips headers found through -isystem, so the vendored ones are listed here.
# poryscript/Makefile is here for the rule below it.
$(OBJECTS) $(TEST_OBJECTS): Makefile poryscript/Makefile $(wildcard poryscript/vendor/*.h poryscript/vendor/*.hpp)

# This only runs when the submodule is missing
poryscript/Makefile:
	@echo "The poryscript submodule is not checked out. Run: git submodule update --init" >&2
	@exit 1

# Vendored code is built with warnings off (-w). json11.cpp uses uint8_t
# without including <cstdint>, which GCC 15 and later reject.
# This rule must come before the general one, or make 3.81 picks that instead.
$(OBJ_DIR)/poryscript/vendor/%.o: poryscript/vendor/%.cpp
	@mkdir -p $(@D)
	$(CXX) $(CXXFLAGS) -w -include cstdint -MMD -MP -c -o $@ $<

$(OBJ_DIR)/%.o: %.cpp
	@mkdir -p $(@D)
	$(CXX) $(CXXFLAGS) -MMD -MP -Isrc -Iporyscript/src -isystem poryscript/vendor -c -o $@ $<

# Only used on Windows
$(OBJ_DIR)/src/poryscript-pls.o: src/poryscript-pls.rc src/poryscript-pls.manifest Makefile
	@mkdir -p $(@D)
	$(WINDRES) $< $@

-include $(OBJECTS:.o=.d) $(TEST_OBJECTS:.o=.d)
