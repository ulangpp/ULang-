#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT_DIR"

COMPILER="${ULANG_COMPILER:-}"
if [[ -z "$COMPILER" ]]; then
  if [[ -x "$ROOT_DIR/compiler/build/ulang++" ]]; then
    COMPILER="$ROOT_DIR/compiler/build/ulang++"
  elif [[ -x "$ROOT_DIR/compiler/build/ulang++.exe" ]]; then
    COMPILER="$ROOT_DIR/compiler/build/ulang++.exe"
  elif command -v ulang++ >/dev/null 2>&1; then
    COMPILER="$(command -v ulang++)"
  else
    echo "Error: ulang++ compiler not found. Build compiler/ first." >&2
    exit 1
  fi
fi

OUT_DIR="$ROOT_DIR/result/std"
mkdir -p "$OUT_DIR"
rm -f "$OUT_DIR"/*.so

PYTHON_BIN="python3"
command -v "$PYTHON_BIN" >/dev/null 2>&1 || PYTHON_BIN="python"

"$PYTHON_BIN" - "$COMPILER" "$OUT_DIR" <<'PY'
import pathlib, re, subprocess, sys

compiler = sys.argv[1]
out_dir = pathlib.Path(sys.argv[2])
std_dir = pathlib.Path("std")

files = {p.stem: p for p in sorted(std_dir.glob("*.upp"))}
deps = {}
for name, p in files.items():
    txt = p.read_text(encoding="utf-8", errors="replace")
    d = []
    for m in re.finditer(r"^\s*use\s+std\.([A-Za-z0-9_]+)", txt, re.M):
        dep = m.group(1)
        if dep in files and dep != name:
            d.append(dep)
    deps[name] = d

order = []
visited = {}
def visit(n):
    st = visited.get(n, 0)
    if st == 2 or st == 1:
        return
    visited[n] = 1
    for d in deps.get(n, []):
        visit(d)
    visited[n] = 2
    order.append(n)

for n in sorted(files):
    visit(n)

ok_cnt = 0
fail = []
for n in order:
    src = str(files[n])
    dst = str(out_dir / f"{n}.so")
    r = subprocess.run(
        [compiler, "build", "--target", "linux", "--shared", "-o", dst, src],
        capture_output=True,
        text=True,
    )
    if r.returncode == 0:
        ok_cnt += 1
    else:
        fail.append((n, (r.stderr or r.stdout).strip()))

print(f"[+] Built {ok_cnt}/{len(order)} Linux stdlib .so modules into {out_dir}")
if fail:
    for n, err in fail:
        print(f"FAIL {n}: {err}", file=sys.stderr)
    sys.exit(1)
PY
