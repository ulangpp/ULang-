# Build the self-contained ULang++ 2.4.4 Windows installer (written in ULang++).
$ErrorActionPreference = "Stop"

$installerDir = $PSScriptRoot
$repo = Split-Path -Parent $installerDir
Set-Location $repo

# 1. Generate ULang++_FILE-ICO.ico from ULang++_FILE-ICO.png
#    (white silhouette on transparent background, PNG-in-ICO for Explorer).
Add-Type -AssemblyName System.Drawing
$png = Join-Path $repo "ULang++_FILE-ICO.png"
$ico = Join-Path $repo "ULang++_FILE-ICO.ico"

$srcImg = [System.Drawing.Image]::FromFile($png)
$bmp = New-Object System.Drawing.Bitmap($srcImg, 256, 256)
for ($y = 0; $y -lt $bmp.Height; $y++) {
    for ($x = 0; $x -lt $bmp.Width; $x++) {
        $c = $bmp.GetPixel($x, $y)
        $lum = [int](($c.R + $c.G + $c.B) / 3)
        if ($c.A -lt 128 -or $lum -gt 128) {
            $bmp.SetPixel($x, $y, [System.Drawing.Color]::FromArgb(0, 255, 255, 255))
        } else {
            $bmp.SetPixel($x, $y, [System.Drawing.Color]::FromArgb(255, 255, 255, 255))
        }
    }
}
$pngStream = New-Object System.IO.MemoryStream
$bmp.Save($pngStream, [System.Drawing.Imaging.ImageFormat]::Png)
$icoData = $pngStream.ToArray()
$pngStream.Dispose()
$bmp.Dispose()
$srcImg.Dispose()

$ms = New-Object IO.MemoryStream
$w = New-Object IO.BinaryWriter($ms)
$w.Write([uint16]0); $w.Write([uint16]1); $w.Write([uint16]1)
$w.Write([byte]0); $w.Write([byte]0); $w.Write([byte]0); $w.Write([byte]0)
$w.Write([uint16]1); $w.Write([uint16]32)
$w.Write([uint32]$icoData.Length); $w.Write([uint32]22)
$w.Write($icoData); $w.Flush()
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
