$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
Set-Location $PSScriptRoot
New-Item -ItemType Directory -Force build | Out-Null

$cxx = if ($env:CXX) { $env:CXX } else { "g++" }
$flags = @("-std=c++17", "-O2", "-static", "-static-libgcc", "-static-libstdc++", "-Wall", "-Wextra", "-Werror")
$includes = @("-Isrc", "-Ithird_party")
$core = @(
  "src/token/token.cpp",
  "src/lexer/lexer.cpp",
  "src/diag/diagnostic.cpp",
  "src/ast/ast.cpp",
  "src/parser/parser.cpp",
  "src/dunder/dunder.cpp",
  "src/mod/mod.cpp",
  "src/mod/dll_mod.cpp",
  "src/typecheck/builtins_table.cpp",
  "src/typecheck/types.cpp",
  "src/typecheck/typecheck.cpp",
  "src/ir/ir.cpp",
  "src/ir/lower.cpp",
  "src/codegen/x64/codegen.cpp",
  "src/codegen/x86/codegen.cpp",
  "src/codegen/arm64/codegen.cpp",
  "src/link/pe/pe_writer.cpp",
  "src/link/pe/pe_arm64_writer.cpp",
  "src/link/elf/elf32_writer.cpp",
  "src/link/pe/efi_writer.cpp",
  "src/link/pe/efi_arm64_writer.cpp",
  "src/link/elf/elf_writer.cpp",
  "src/link/elf/elf64_arm64_writer.cpp"
)

& $cxx @flags @includes -o build/ulang++.exe @core src/cli/main.cpp
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
Copy-Item build/ulang++.exe build/u++.exe -Force
Copy-Item build/ulang++.exe build/upp.exe -Force

& $cxx @flags @includes -o build/ulang_tests.exe @core tests/test_main.cpp tests/test_token.cpp tests/test_lexer.cpp tests/test_ast.cpp tests/test_parser.cpp tests/test_typecheck.cpp tests/test_ir.cpp tests/test_codegen.cpp tests/test_differential.cpp
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host "[OK] compiler/build/ulang++.exe (aliases: u++, upp)" -ForegroundColor Green
Write-Host "[OK] compiler/build/ulang_tests.exe" -ForegroundColor Green
