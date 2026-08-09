#!/usr/bin/env bash
# Builds the Moto Compiler core (legacy artifact/ABI name: bhashac):
#   1. bison  parser.y  -> parser.tab.c / parser.tab.h   (PHASE 2)
#   2. flex   lexer.l   -> lex.yy.c                      (PHASE 1)
#   3. emcc   *.c       -> public/wasm/bhashac.wasm      (runs in the browser)
#   4. cc     *.c       -> compiler/build/bhashac        (native CLI, optional)
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
SRC="$ROOT/compiler/src"
GEN="$ROOT/compiler/build"
mkdir -p "$GEN" "$ROOT/public/wasm" "$ROOT/src/lib/wasm"

if ! command -v bison >/dev/null; then BISON="nix shell nixpkgs#bison -c bison"; else BISON=bison; fi
if ! command -v flex  >/dev/null; then FLEX="nix shell nixpkgs#flex -c flex";   else FLEX=flex;   fi
if ! command -v emcc  >/dev/null; then EMCC="nix shell nixpkgs#emscripten -c emcc"; else EMCC=emcc; fi

echo "==> bison (syntax analyser)"
$BISON -d -Wno-conflicts-sr -o "$GEN/parser.tab.c" "$SRC/parser.y"

echo "==> flex (lexical analyser)"
$FLEX -o "$GEN/lex.yy.c" "$SRC/lexer.l"

CFILES=("$SRC/common.c" "$SRC/ast.c" "$SRC/structs.c" "$SRC/symtab.c" "$SRC/tokens.c"
        "$SRC/semantic.c" "$SRC/icg.c" "$SRC/optimize.c" "$SRC/codegen.c"
        "$SRC/interp.c" "$SRC/main.c" "$GEN/parser.tab.c" "$GEN/lex.yy.c")

echo "==> emcc (WebAssembly build)"
$EMCC "${CFILES[@]}" \
  -I"$SRC" -I"$GEN" -O2 -std=gnu99 -Wno-unused-function \
  -s WASM=1 -s ENVIRONMENT=web -s MODULARIZE=1 -s EXPORT_ES6=1 \
  -s ALLOW_MEMORY_GROWTH=1 -s EXPORTED_RUNTIME_METHODS='["ccall","cwrap","UTF8ToString","stringToNewUTF8"]' \
  -s EXPORTED_FUNCTIONS='["_bhasha_compile","_bhasha_free","_malloc","_free"]' \
  -o "$ROOT/src/lib/wasm/bhashac.js"

mv "$ROOT/src/lib/wasm/bhashac.wasm" "$ROOT/public/wasm/bhashac.wasm"

echo "==> native CLI build"
cc "${CFILES[@]}" -I"$SRC" -I"$GEN" -O2 -std=gnu99 -w -o "$GEN/bhashac" -lm || true

echo "done."
