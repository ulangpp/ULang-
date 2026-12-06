$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $PSScriptRoot
$Compiler = Join-Path $Root "compiler\build\ulang++.exe"
$As = "C:\msys64\ucrt64\bin\as.exe"
$Ld = "C:\msys64\ucrt64\bin\ld.exe"
$Objcopy = "C:\msys64\ucrt64\bin\objcopy.exe"
$Qemu = "C:\msys64\ucrt64\bin\qemu-system-x86_64w.exe"

$Src = Join-Path $PSScriptRoot "ulangos.upp"
$Elf = Join-Path $PSScriptRoot "ulangos.elf"
$CdBootS = Join-Path $PSScriptRoot "cdboot.S"
$CdBootO = Join-Path $PSScriptRoot "cdboot.o"
$CdBootPe = Join-Path $PSScriptRoot "cdboot.pe"
$CdBootBin = Join-Path $PSScriptRoot "cdboot.bin"
$HdBootS = Join-Path $PSScriptRoot "hdboot.S"
$HdBootO = Join-Path $PSScriptRoot "hdboot.o"
$HdBootPe = Join-Path $PSScriptRoot "hdboot.pe"
$HdBootBin = Join-Path $PSScriptRoot "hdboot.bin"
$MkIso = Join-Path $PSScriptRoot "mkiso.py"
$Iso = Join-Path $PSScriptRoot "ulangos.iso"
$IsoFallback = Join-Path $PSScriptRoot "ulangos_v2.iso"
$DiskImg = Join-Path $PSScriptRoot "disk.img"

& $Compiler build --target kernel -o $Elf $Src
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

& $As --32 $CdBootS -o $CdBootO
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& $Ld -m i386pe -e _start --image-base 0x0000 --section-alignment 0x100 --file-alignment 0x100 -Ttext 0x7C00 $CdBootO -o $CdBootPe
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& $Objcopy -O binary -j .text $CdBootPe $CdBootBin
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

& $As --32 $HdBootS -o $HdBootO
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& $Ld -m i386pe -e _start --image-base 0x0000 --section-alignment 0x100 --file-alignment 0x100 -Ttext 0x7C00 $HdBootO -o $HdBootPe
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& $Objcopy -O binary -j .text $HdBootPe $HdBootBin
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

$TargetIso = $Iso
try {
    $fs = [System.IO.File]::Open($Iso, [System.IO.FileMode]::OpenOrCreate, [System.IO.FileAccess]::Write, [System.IO.FileShare]::None)
    $fs.Close()
} catch {
    Write-Warning "os\ulangos.iso is locked by another process; writing $IsoFallback instead."
    $TargetIso = $IsoFallback
}

python $MkIso $Elf $CdBootBin $TargetIso $HdBootBin
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

if ($args -contains "--run") {
    $QemuArgs = @("-cdrom", $TargetIso, "-boot", "d", "-nic", "user,model=e1000", "-display", "gtk", "-name", "ULangOS")
    if (Test-Path $DiskImg) {
        $QemuArgs += @("-drive", "file=$DiskImg,format=raw,if=ide,index=0")
    }
    & $Qemu @QemuArgs
}
