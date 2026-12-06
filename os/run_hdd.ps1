$ErrorActionPreference = "Stop"
$Qemu = "C:\msys64\ucrt64\bin\qemu-system-x86_64w.exe"
$DiskImg = Join-Path $PSScriptRoot "disk.img"
if (-not (Test-Path $DiskImg)) {
    Write-Error "os\disk.img not found. Boot from ISO first and run 'install hd0'."
    exit 1
}

& $Qemu `
    -m 256M `
    -vga std `
    -drive "file=$DiskImg,format=raw,if=ide,index=0" `
    -boot c `
    -nic "user,model=e1000" `
    -display gtk `
    -name "ULangOS (HDD)"
