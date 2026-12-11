#!/usr/bin/env bash
set -euo pipefail

# ULang++ 2.4.4 Linux Installer
# Installs compiler binaries (ulang++, u++, upp), libulang.so, all std/*.so modules,
# optional VS Code language extension, and .upp MIME metadata.

VERSION="2.4.4"
PREFIX="/usr/local"
UNINSTALL=0
INSTALL_VSCODE=1

while [[ $# -gt 0 ]]; do
  case "$1" in
    --prefix)
      PREFIX="$2"
      shift 2
      ;;
    --uninstall)
      UNINSTALL=1
      shift
      ;;
    --no-vscode)
      INSTALL_VSCODE=0
      shift
      ;;
    -h|--help)
      echo "Usage: $0 [--prefix DIR] [--uninstall] [--no-vscode]"
      exit 0
      ;;
    *)
      echo "Unknown argument: $1" >&2
      exit 1
      ;;
  esac
done

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "$SCRIPT_DIR/.." && pwd)"

if [[ "$UNINSTALL" -eq 1 ]]; then
  echo "[*] Uninstalling ULang++ $VERSION from $PREFIX..."
  rm -f "$PREFIX/bin/ulang++" "$PREFIX/bin/u++" "$PREFIX/bin/upp" "$PREFIX/bin/ulang-lib" "$PREFIX/bin/ulib"
  rm -rf "$PREFIX/lib/ulang"
  rm -rf "$HOME/.vscode/extensions/ulang.ulang-$VERSION"
  rm -f "$HOME/.local/share/mime/packages/ulang.xml"
  command -v update-mime-database >/dev/null 2>&1 && update-mime-database "$HOME/.local/share/mime" || true
  echo "[OK] Uninstalled ULang++."
  exit 0
fi

BIN_SRC=""
if [[ -x "$ROOT_DIR/compiler/build/ulang++" ]]; then
  BIN_SRC="$ROOT_DIR/compiler/build/ulang++"
elif [[ -x "$ROOT_DIR/ulang++" ]]; then
  BIN_SRC="$ROOT_DIR/ulang++"
else
  echo "[*] Building ULang++ compiler..."
  make -C "$ROOT_DIR/compiler" all lib
  BIN_SRC="$ROOT_DIR/compiler/build/ulang++"
fi

STD_DIR=""
if compgen -G "$ROOT_DIR/result/std/*.so" >/dev/null; then
  STD_DIR="$ROOT_DIR/result/std"
elif compgen -G "$ROOT_DIR/std/*.so" >/dev/null; then
  STD_DIR="$ROOT_DIR/std"
else
  echo "[*] Building Linux stdlib .so modules..."
  ULANG_COMPILER="$BIN_SRC" bash "$ROOT_DIR/scripts/build_std_so.sh"
  STD_DIR="$ROOT_DIR/result/std"
fi

echo "[*] Installing ULang++ $VERSION to $PREFIX..."
install -d "$PREFIX/bin" "$PREFIX/lib/ulang/std"
install -m 755 "$BIN_SRC" "$PREFIX/bin/ulang++"
ln -sf ulang++ "$PREFIX/bin/u++"
ln -sf ulang++ "$PREFIX/bin/upp"

if [[ -f "$ROOT_DIR/compiler/build/ulang-lib" ]]; then
  install -m 755 "$ROOT_DIR/compiler/build/ulang-lib" "$PREFIX/bin/ulang-lib"
  ln -sf ulang-lib "$PREFIX/bin/ulib"
elif [[ -f "$ROOT_DIR/ulang-lib" ]]; then
  install -m 755 "$ROOT_DIR/ulang-lib" "$PREFIX/bin/ulang-lib"
  ln -sf ulang-lib "$PREFIX/bin/ulib"
elif [[ -f "$ROOT_DIR/tools/lib_installer.upp" ]]; then
  echo "[*] Building ULang++ Lib Installer (ulang-lib)..."
  LD_LIBRARY_PATH="$STD_DIR:${LD_LIBRARY_PATH:-}" "$BIN_SRC" build --target linux -o "$PREFIX/bin/ulang-lib" "$ROOT_DIR/tools/lib_installer.upp"
  chmod 755 "$PREFIX/bin/ulang-lib"
  ln -sf ulang-lib "$PREFIX/bin/ulib"
fi

if [[ -f "$ROOT_DIR/compiler/build/libulang.so" ]]; then
  install -m 755 "$ROOT_DIR/compiler/build/libulang.so" "$PREFIX/lib/ulang/libulang.so"
elif [[ -f "$ROOT_DIR/libulang.so" ]]; then
  install -m 755 "$ROOT_DIR/libulang.so" "$PREFIX/lib/ulang/libulang.so"
fi

cp -f "$STD_DIR"/*.so "$PREFIX/lib/ulang/std/"
chmod 755 "$PREFIX/lib/ulang/std"/*.so

if [[ "$PREFIX" == "/usr/local" && -w /etc/ld.so.conf.d ]]; then
  echo "$PREFIX/lib/ulang" > /etc/ld.so.conf.d/ulang.conf || true
  command -v ldconfig >/dev/null 2>&1 && ldconfig || true
fi

if [[ "$INSTALL_VSCODE" -eq 1 && -d "$ROOT_DIR/installer/vscode" ]]; then
  EXT_DIR="$HOME/.vscode/extensions/ulang.ulang-$VERSION"
  mkdir -p "$EXT_DIR"
  cp -rf "$ROOT_DIR/installer/vscode/"* "$EXT_DIR/"
  echo "[OK] Installed VS Code extension into $EXT_DIR"
fi

if [[ -d "$HOME/.local/share" ]]; then
  mkdir -p "$HOME/.local/share/mime/packages"
  cat > "$HOME/.local/share/mime/packages/ulang.xml" <<'XML'
<?xml version="1.0" encoding="UTF-8"?>
<mime-info xmlns="http://www.freedesktop.org/standards/shared-mime-info">
  <mime-type type="text/x-ulang">
    <comment>ULang++ Source File</comment>
    <glob pattern="*.upp"/>
  </mime-type>
</mime-info>
XML
  command -v update-mime-database >/dev/null 2>&1 && update-mime-database "$HOME/.local/share/mime" || true
fi

echo "[OK] ULang++ $VERSION installed cleanly!"
echo "     Compiler: $PREFIX/bin/ulang++ (aliases: u++, upp)"
echo "     Stdlib:   $PREFIX/lib/ulang/std/ ($(ls -1 "$PREFIX/lib/ulang/std/"*.so | wc -l) modules)"
