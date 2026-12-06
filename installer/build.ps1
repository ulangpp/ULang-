# Build the self-contained ULang++ 2.4.4 Windows installer (written in ULang++).
$ErrorActionPreference = "Stop"

$installerDir = $PSScriptRoot
$repo = Split-Path -Parent $installerDir
Set-Location $repo

# 1. Generate ULang++_FILE-ICO.ico from ULang++_FILE-ICO.png
#    Full-colour multi-resolution icon (16..256 px) so Explorer, the
#    file-association icon and the setup window keep the original colours.
#    256 px is stored as PNG, smaller frames as 32-bpp DIBs for widest support.
Add-Type -AssemblyName System.Drawing
$png = Join-Path $repo "ULang++_FILE-ICO.png"
$ico = Join-Path $repo "ULang++_FILE-ICO.ico"

function ConvertTo-IcoDib([System.Drawing.Bitmap]$bmp) {
    $s = $bmp.Width
    $maskRow = [int][math]::Floor(($s + 31) / 32) * 4
    $ms = New-Object System.IO.MemoryStream
    $bw = New-Object System.IO.BinaryWriter($ms)
    # BITMAPINFOHEADER (height is doubled: XOR image + AND mask)
    $bw.Write([uint32]40); $bw.Write([int32]$s); $bw.Write([int32]($s * 2))
    $bw.Write([uint16]1); $bw.Write([uint16]32); $bw.Write([uint32]0)
    $bw.Write([uint32]($s * $s * 4)); $bw.Write([int32]0); $bw.Write([int32]0)
    $bw.Write([uint32]0); $bw.Write([uint32]0)
    # XOR image, bottom-up, BGRA
    for ($y = $s - 1; $y -ge 0; $y--) {
        for ($x = 0; $x -lt $s; $x++) {
            $c = $bmp.GetPixel($x, $y)
            $bw.Write([byte]$c.B); $bw.Write([byte]$c.G); $bw.Write([byte]$c.R); $bw.Write([byte]$c.A)
        }
    }
    # AND mask: fully opaque, just zeroed rows (kept for legacy consumers)
    $zeros = New-Object byte[] ($maskRow * $s)
    $bw.Write($zeros)
    $bw.Flush()
    $data = $ms.ToArray()
    $bw.Dispose(); $ms.Dispose()
    return ,$data
}

$srcImg = [System.Drawing.Image]::FromFile($png)
$sizes = @(256, 128, 64, 48, 32, 24, 16)
$blobs = New-Object System.Collections.Generic.List[byte[]]
foreach ($size in $sizes) {
    $bmp = New-Object System.Drawing.Bitmap($size, $size, [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
    $g.PixelOffsetMode = [System.Drawing.Drawing2D.PixelOffsetMode]::HighQuality
    $g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::HighQuality
    $g.CompositingQuality = [System.Drawing.Drawing2D.CompositingQuality]::HighQuality
    $g.Clear([System.Drawing.Color]::Transparent)
    $g.DrawImage($srcImg, 0, 0, $size, $size)
    $g.Dispose()
    if ($size -ge 256) {
        $pngStream = New-Object System.IO.MemoryStream
        $bmp.Save($pngStream, [System.Drawing.Imaging.ImageFormat]::Png)
        $blobs.Add($pngStream.ToArray())
        $pngStream.Dispose()
    } else {
        $blobs.Add((ConvertTo-IcoDib $bmp))
    }
    $bmp.Dispose()
}
$srcImg.Dispose()

$ms = New-Object IO.MemoryStream
$w = New-Object IO.BinaryWriter($ms)
$w.Write([uint16]0); $w.Write([uint16]1); $w.Write([uint16]$sizes.Count)
$offset = 6 + 16 * $sizes.Count
for ($i = 0; $i -lt $sizes.Count; $i++) {
    $size = $sizes[$i]
    $data = $blobs[$i]
    $dim = if ($size -ge 256) { [byte]0 } else { [byte]$size }
    $w.Write($dim); $w.Write($dim)
    $w.Write([byte]0); $w.Write([byte]0)   # palette / reserved
    $w.Write([uint16]1); $w.Write([uint16]32)
    $w.Write([uint32]$data.Length); $w.Write([uint32]$offset)
    $offset += $data.Length
}
foreach ($data in $blobs) { $w.Write($data) }
$w.Flush()
[IO.File]::WriteAllBytes($ico, $ms.ToArray())
$w.Dispose(); $ms.Dispose()
Write-Host "[+] $ico" -ForegroundColor Green

# 2. Assemble the payload: compiler, stdlib, VS Code extension, docs and file icon.
$payloadDir = Join-Path $installerDir "payload"
if (Test-Path $payloadDir) { Remove-Item -Recurse -Force $payloadDir }
New-Item -ItemType Directory -Force $payloadDir | Out-Null

$compilerExe = Join-Path $repo "compiler\build\ulang++.exe"
if (-not (Test-Path $compilerExe)) {
    $compilerExe = Join_Path $repo "result\ulang++.exe"
}
if (-not (Test-Path $compilerExe)) {
    throw "ulang++.exe not found. Run compiler/build.ps1 first."
}

Copy-Item $compilerExe (Join-Path $payloadDir "ulang++.exe")
Copy-Item $compilerExe (Join-Path $payloadDir "u++.exe")
Copy-Item $compilerExe (Join-Path $payloadDir "upp.exe")

# Refresh result/ binaries and build stdlib DLLs (result/std/*.dll)
$resultDir = Join-Path $repo "result"
New-Item -ItemType Directory -Force $resultDir | Out-Null
Copy-Item $compilerExe (Join-Path $resultDir "ulang++.exe") -Force
Copy-Item $compilerExe (Join-Path $resultDir "u++.exe") -Force
Copy-Item $compilerExe (Join-Path $resultDir "upp.exe") -Force

& powershell -ExecutionPolicy Bypass -File (Join-Path $repo "scripts\build_std_dlls.ps1")
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

$libInstallerSrc = Join-Path $repo "tools\lib_installer.upp"
if (Test-Path $libInstallerSrc) {
    $libOut = Join-Path $resultDir "ulang-lib.exe"
    & $compilerExe build -o $libOut $libInstallerSrc
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    Copy-Item $libOut (Join-Path $resultDir "ulib.exe") -Force
    Copy-Item $libOut (Join-Path $payloadDir "ulang-lib.exe") -Force
    Copy-Item $libOut (Join-Path $payloadDir "ulib.exe") -Force
    Write-Host "[+] Built Lib Installer: $libOut (alias: ulib.exe)" -ForegroundColor Green
}

$stdDllSrc = Join-Path $repo "result\std"
$stdPayload = Join-Path $payloadDir "std"
New-Item -ItemType Directory -Force $stdPayload | Out-Null
Get-ChildItem $stdDllSrc -Filter "*.dll" -File | ForEach-Object {
    Copy-Item $_.FullName (Join-Path $stdPayload $_.Name)
}

$vscSrc = Join-Path $installerDir "vscode"
if (Test-Path $vscSrc) { Copy-Item -Recurse -Force $vscSrc (Join-Path $payloadDir "vscode") }

foreach ($name in @("LICENSE", "NOTICE", "README.md", "CHANGELOG.md")) {
    $f = Join-Path $repo $name
    if (Test-Path $f) { Copy-Item $f (Join-Path $payloadDir $name) }
}
Copy-Item $ico (Join-Path $payloadDir "ULang++_FILE-ICO.ico")
Write-Host "[+] $payloadDir" -ForegroundColor Green

# 3. Compile ULangSetup.upp directly with the ULang++ compiler (Windows GUI subsystem).
$setupSrc = Join-Path $installerDir "ULangSetup.upp"
$output = Join-Path $repo "ULangSetup.exe"
& $compilerExe build --gui -o $output $setupSrc
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

# 4. Append self-contained ULANGPK1 overlay payload onto ULangSetup.exe
$exeBytes = [IO.File]::ReadAllBytes($output)
$payloadOffset = [uint64]$exeBytes.Length
$packFiles = Get-ChildItem $payloadDir -Recurse -File
$fsOut = [IO.File]::Open($output, [IO.FileMode]::Append, [IO.FileAccess]::Write)
$bw = New-Object IO.BinaryWriter($fsOut)
$fileCount = [uint64]0
foreach ($pf in $packFiles) {
    $rel = $pf.FullName.Substring($payloadDir.Length + 1).Replace('/', '\')
    $relBytes = [System.Text.Encoding]::UTF8.GetBytes($rel)
    $data = [IO.File]::ReadAllBytes($pf.FullName)
    $bw.Write([uint32]$relBytes.Length)
    $bw.Write($relBytes)
    $bw.Write([uint64]$data.Length)
    $bw.Write($data)
    $fileCount++
}
$magic = [System.Text.Encoding]::ASCII.GetBytes("ULANGPK1")
$bw.Write($magic)
$bw.Write($payloadOffset)
$bw.Write($fileCount)
$bw.Flush()
$bw.Dispose()
$fsOut.Dispose()

$finalSize = (Get-Item $output).Length
Write-Host "[+] $output ($([math]::Round($finalSize / 1MB, 2)) MB self-contained native ULang++ GUI)" -ForegroundColor Green
Write-Host "Run ULangSetup.exe (automatically requests admin if needed)." -ForegroundColor Cyan
