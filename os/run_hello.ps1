$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $PSScriptRoot
$Compiler = Join-Path $Root "compiler\build\ulang++.exe"
$KernelSrc = Join-Path $PSScriptRoot "hello_os.upp"
$KernelElf = Join-Path $PSScriptRoot "hello_os.elf"
$Qemu = "C:\msys64\ucrt64\bin\qemu-system-x86_64w.exe"

if (Test-Path $Compiler) {
    & $Compiler build --target kernel -o $KernelElf $KernelSrc
}
& $Qemu -kernel $KernelElf -display gtk -name ULangOS
