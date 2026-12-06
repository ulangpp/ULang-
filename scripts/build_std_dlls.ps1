$ErrorActionPreference = "Stop"

$repo = Split-Path -Parent $PSScriptRoot
Set-Location $repo

$compiler = Join-Path $repo "compiler\build\ulang++.exe"
if (-not (Test-Path $compiler)) {
    throw "compiler/build/ulang++.exe not found. Run compiler/build.ps1 first."
}

$outDir = Join-Path $repo "result\std"
New-Item -ItemType Directory -Force $outDir | Out-Null

# Remove old non-DLL stubs in result/ root (keep libulang.dll)
Get-ChildItem (Join-Path $repo "result") -Filter "*.dll" -File -ErrorAction SilentlyContinue | ForEach-Object {
    if ($_.Name -ne "libulang.dll") {
        Remove-Item -Force $_.FullName
    }
}
# Remove old .upp files in result/ root
Get-ChildItem (Join-Path $repo "result") -Filter "*.upp" -File -ErrorAction SilentlyContinue | ForEach-Object {
    Remove-Item -Force $_.FullName
}

# Build std/*.upp in topological dependency order using Python
python -c @"
import pathlib, re, subprocess, sys

std_dir = pathlib.Path('std')
out_dir = pathlib.Path('result/std')
compiler = str(pathlib.Path('compiler/build/ulang++.exe'))

files = {p.stem: p for p in sorted(std_dir.glob('*.upp'))}
deps = {}
for name, p in files.items():
    txt = p.read_text(encoding='utf-8', errors='replace')
    d = []
    for m in re.finditer(r'^\s*use\s+std\.([A-Za-z0-9_]+)', txt, re.M):
        dep = m.group(1)
        if dep in files and dep != name:
            d.append(dep)
    deps[name] = d

order = []
visited = {}
def visit(n):
    st = visited.get(n, 0)
    if st == 2: return
    if st == 1: return
    visited[n] = 1
    for d in deps.get(n, []):
        visit(d)
    visited[n] = 2
    order.append(n)

for n in sorted(files):
    visit(n)

# Clear existing std/*.dll first so topological build is clean
for old in out_dir.glob('*.dll'):
    old.unlink()

ok_cnt = 0
fail = []
for n in order:
    src = str(files[n])
    dst = str(out_dir / f'{n}.dll')
    r = subprocess.run([compiler, 'build', '--dll', '-o', dst, src], capture_output=True, text=True)
    if r.returncode == 0:
        ok_cnt += 1
    else:
        fail.append((n, (r.stderr or r.stdout).strip()))

print(f'[+] Built {ok_cnt}/{len(order)} stdlib DLLs into {out_dir}')
if fail:
    for n, err in fail:
        print(f'FAIL {n}: {err}')
    sys.exit(1)
"@
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
