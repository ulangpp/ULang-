$ErrorActionPreference = "Stop"

$src = $PSScriptRoot
$extName = "ulangpp.ulangpp-2.4.4"

$targets = @(
    (Join-Path $env:USERPROFILE ".vscode\extensions")
)

$cursorExt = Join-Path $env:USERPROFILE ".cursor\extensions"
if (Test-Path (Join-Path $env:USERPROFILE ".cursor")) {
    $targets += $cursorExt
}

foreach ($base in $targets) {
    New-Item -ItemType Directory -Force $base | Out-Null
    $dest = Join-Path $base $extName
    if (Test-Path $dest) {
        Remove-Item -Recurse -Force $dest
    }
    New-Item -ItemType Directory -Force $dest | Out-Null

    foreach ($item in @("package.json", "extension.js", "language-configuration.json", "stdlib_data.json", "README.md", "icons", "syntaxes", "snippets")) {
        $srcItem = Join-Path $src $item
        if (Test-Path $srcItem) {
            Copy-Item -Recurse -Force $srcItem (Join-Path $dest $item)
        }
    }
    Write-Host "[OK] Installed ULang++ extension to $dest" -ForegroundColor Green
}

Write-Host "Reload VS Code (Ctrl+Shift+P -> Developer: Reload Window)." -ForegroundColor Cyan
