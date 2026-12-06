$ErrorActionPreference = "Stop"
$Qemu = "C:\msys64\ucrt64\bin\qemu-system-x86_64w.exe"
$Iso = Join-Path $PSScriptRoot "ulangos_v2.iso"
if (-not (Test-Path $Iso)) {
    $Iso = Join-Path $PSScriptRoot "ulangos.iso"
}
$DiskImg = Join-Path $PSScriptRoot "disk.img"
if (-not (Test-Path $DiskImg)) {
    & fsutil file createnew $DiskImg 16777216 | Out-Null
}

& $Qemu `
    -m 256M `
    -vga std `
    -cdrom $Iso `
    -drive "file=$DiskImg,format=raw,if=ide,index=0" `
    -boot d `
    -nic "user,model=e1000" `
    -display gtk `
    -name "ULangOS"
