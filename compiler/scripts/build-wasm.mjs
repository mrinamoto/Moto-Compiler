import { spawnSync } from "node:child_process";
import { mkdirSync, renameSync } from "node:fs";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath } from "node:url";

const root = resolve(dirname(fileURLToPath(import.meta.url)), "../..");
const src = join(root, "compiler", "src");
const build = join(root, "compiler", "build");
const bridge = join(root, "src", "lib", "wasm", "bhashac.js");
mkdirSync(build, { recursive: true });
mkdirSync(dirname(bridge), { recursive: true });
mkdirSync(join(root, "public", "wasm"), { recursive: true });

function run(command, args) {
  const result = spawnSync(command, args, { cwd: root, stdio: "inherit" });
  if (result.status !== 0) process.exit(result.status ?? 1);
}

run("bison", [
  "-d",
  "-Wall",
  "-Wcounterexamples",
  "-o",
  join(build, "parser.tab.c"),
  join(src, "parser.y"),
]);
run("flex", ["-o", join(build, "lex.yy.c"), join(src, "lexer.l")]);

const sources = [
  "common.c",
  "ast.c",
  "structs.c",
  "symtab.c",
  "tokens.c",
  "semantic.c",
  "icg.c",
  "optimize.c",
  "codegen.c",
  "interp.c",
  "main.c",
].map((file) => join(src, file));
sources.push(join(build, "parser.tab.c"), join(build, "lex.yy.c"));

run(process.env.EMCC || (process.platform === "win32" ? "emcc.exe" : "emcc"), [
  ...sources,
  `-I${src}`,
  `-I${build}`,
  "-O2",
  "-std=gnu99",
  "-Wno-unused-function",
  "-sWASM=1",
  "-sENVIRONMENT=worker,web",
  "-sMODULARIZE=1",
  "-sEXPORT_ES6=1",
  "-sALLOW_MEMORY_GROWTH=1",
  "-sEXPORTED_RUNTIME_METHODS=ccall,cwrap,UTF8ToString,stringToNewUTF8",
  "-sEXPORTED_FUNCTIONS=_bhasha_compile,_bhasha_free,_malloc,_free",
  "-o",
  bridge,
]);

renameSync(join(dirname(bridge), "bhashac.wasm"), join(root, "public", "wasm", "bhashac.wasm"));
console.log("WebAssembly compiler rebuilt successfully.");
