cmake_minimum_required(VERSION 3.16)
project(ulang_native LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
  add_compile_options(/W4 /WX /permissive-)
else()
  add_compile_options(-Wall -Wextra -Werror)
endif()

add_library(ulang_core STATIC
  src/token/token.cpp
  src/lexer/lexer.cpp
  src/diag/diagnostic.cpp
  src/ast/ast.cpp
  src/parser/parser.cpp
  src/dunder/dunder.cpp
  src/mod/mod.cpp
  src/mod/dll_mod.cpp
  src/typecheck/builtins_table.cpp
  src/typecheck/types.cpp
  src/typecheck/typecheck.cpp
  src/ir/ir.cpp
  src/ir/lower.cpp
  src/codegen/x64/codegen.cpp
  src/codegen/x86/codegen.cpp
  src/codegen/arm64/codegen.cpp
  src/link/pe/pe_writer.cpp
  src/link/pe/pe_arm64_writer.cpp
  src/link/elf/elf32_writer.cpp
  src/link/pe/efi_writer.cpp
  src/link/pe/efi_arm64_writer.cpp
  src/link/elf/elf_writer.cpp
  src/link/elf/elf64_arm64_writer.cpp
)
target_include_directories(ulang_core PUBLIC src)
target_compile_options(ulang_core PRIVATE -fPIC)

add_executable(ulang++ src/cli/main.cpp)
target_link_libraries(ulang++ PRIVATE ulang_core)

# Shared library (DLL) target
add_library(ulang SHARED src/cli/main.cpp)
target_link_libraries(ulang PRIVATE ulang_core)
target_compile_definitions(ulang PRIVATE BUILDING_ULANG_DLL)
set_target_properties(ulang PROPERTIES OUTPUT_NAME "ulang" SOVERSION 2.4.4)

add_executable(ulang_tests
  tests/test_main.cpp
  tests/test_token.cpp
  tests/test_lexer.cpp
  tests/test_ast.cpp
  tests/test_parser.cpp
  tests/test_typecheck.cpp
  tests/test_ir.cpp
  tests/test_codegen.cpp
  tests/test_differential.cpp
)
target_include_directories(ulang_tests PRIVATE third_party)
target_compile_definitions(ulang_tests PRIVATE
  ULANG_REPO_ROOT="${CMAKE_CURRENT_SOURCE_DIR}/.."
)
target_link_libraries(ulang_tests PRIVATE ulang_core)

enable_testing()
add_test(NAME unit COMMAND ulang_tests)

# Differential harness: compares the C++ token dump against golden files.
# See compiler/tests/README.md.
add_test(NAME differential COMMAND ulang_tests differential)
