CXX      ?= g++
CXXFLAGS ?= -std=c++17 -O3 -Wall -Wextra -Werror -fPIC -flto=auto
INCLUDES  = -Isrc -Ithird_party
PREFIX   ?= /usr/local
# Only link -ldl on Linux (not Windows/MSYS2)
UNAME_S := $(shell uname -s)
ifeq ($(UNAME_S),Linux)
    LDFLAGS = -ldl
else
    LDFLAGS =
endif

CORE_SRCS = \
	src/token/token.cpp \
	src/lexer/lexer.cpp \
	src/diag/diagnostic.cpp \
	src/ast/ast.cpp \
	src/attr/attr.cpp \
	src/parser/parser.cpp \
	src/dunder/dunder.cpp \
	src/mod/mod.cpp \
	src/mod/dll_mod.cpp \
	src/pkg/pkg.cpp \
	src/typecheck/builtins_table.cpp \
	src/typecheck/types.cpp \
	src/typecheck/typecheck.cpp \
	src/ir/ir.cpp \
	src/ir/lower.cpp \
	src/codegen/x64/codegen.cpp \
	src/codegen/x86/codegen.cpp \
	src/codegen/arm64/codegen.cpp \
	src/link/pe/pe_writer.cpp \
	src/link/pe/pe_arm64_writer.cpp \
	src/link/elf/elf32_writer.cpp \
	src/link/pe/efi_writer.cpp \
	src/link/pe/efi_arm64_writer.cpp \
	src/link/elf/elf_writer.cpp \
	src/link/elf/elf64_arm64_writer.cpp

TEST_SRCS = \
	tests/test_main.cpp \
	tests/test_token.cpp \
	tests/test_lexer.cpp \
	tests/test_ast.cpp \
	tests/test_parser.cpp \
	tests/test_typecheck.cpp \
	tests/test_ir.cpp \
	tests/test_codegen.cpp \
	tests/test_differential.cpp

CORE_OBJS = $(patsubst src/%.cpp,build/obj/src/%.o,$(CORE_SRCS))

.PHONY: all test clean install uninstall lib

all: build/ulang++ build/u++ build/upp build/ulang_tests

lib: build/libulang.so

build/obj/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c $< -o $@

build/ulang++: $(CORE_OBJS) src/cli/main.cpp
	@mkdir -p build
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(CORE_OBJS) src/cli/main.cpp -o $@ $(LDFLAGS)

build/u++: build/ulang++
	cp -f build/ulang++ build/u++

build/upp: build/ulang++
	cp -f build/ulang++ build/upp

build/libulang.so: $(CORE_OBJS) src/cli/main.cpp
	@mkdir -p build
	$(CXX) $(CXXFLAGS) -shared -DULANG_BUILD_DLL $(INCLUDES) $(CORE_OBJS) src/cli/main.cpp -o $@ $(LDFLAGS)

build/ulang_tests: $(CORE_OBJS) $(TEST_SRCS)
	@mkdir -p build
	$(CXX) $(CXXFLAGS) $(INCLUDES) -DULANG_REPO_ROOT=\"$(abspath ..)\" $(CORE_OBJS) $(TEST_SRCS) -o $@ $(LDFLAGS)

test: build/ulang_tests
	./build/ulang_tests

install: build/ulang++ build/libulang.so
	install -d "$(DESTDIR)$(PREFIX)/bin"
	install -d "$(DESTDIR)$(PREFIX)/lib/ulang/std"
	install -d "$(DESTDIR)$(PREFIX)/lib/ulang/sys"
	install -m 644 ../std/*.upp "$(DESTDIR)$(PREFIX)/lib/ulang/std/"
	install -m 644 ../sys/*.upp "$(DESTDIR)$(PREFIX)/lib/ulang/sys/"
	install -m 755 build/ulang++ "$(DESTDIR)$(PREFIX)/bin/ulang++"
	ln -sf ulang++ "$(DESTDIR)$(PREFIX)/bin/u++"
	ln -sf ulang++ "$(DESTDIR)$(PREFIX)/bin/upp"
	ln -sf ulang++ "$(DESTDIR)$(PREFIX)/bin/ulang-lib"
	ln -sf ulang++ "$(DESTDIR)$(PREFIX)/bin/ulib"
	install -m 755 build/libulang.so "$(DESTDIR)$(PREFIX)/lib/ulang/libulang.so"

uninstall:
	rm -f "$(DESTDIR)$(PREFIX)/bin/ulang++" "$(DESTDIR)$(PREFIX)/bin/u++" "$(DESTDIR)$(PREFIX)/bin/upp"
	rm -rf "$(DESTDIR)$(PREFIX)/lib/ulang"

clean:
	rm -rf build
