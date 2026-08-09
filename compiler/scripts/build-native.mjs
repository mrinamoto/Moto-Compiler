import { spawnSync } from "node:child_process";
import { mkdirSync } from "node:fs";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath } from "node:url";

const compilerRoot = resolve(dirname(fileURLToPath(import.meta.url)), "..");
const projectRoot = resolve(compilerRoot, "..");
const sourceRoot = join(compilerRoot, "src");
const buildRoot = join(compilerRoot, "build");
mkdirSync(buildRoot, { recursive: true });

function run(command, args) {
  const result = spawnSync(command, args, { cwd: projectRoot, stdio: "inherit", shell: false });
  if (result.error) throw result.error;
  if (result.status !== 0) process.exit(result.status ?? 1);
}

const parserC = join(buildRoot, "parser.tab.c");
const lexerC = join(buildRoot, "lex.yy.c");
const output = join(buildRoot, process.platform === "win32" ? "bhashac.exe" : "bhashac");

console.log("==> bison (syntax analyser)");
run("bison", ["-d", "-Wall", "-Wcounterexamples", "-o", parserC, join(sourceRoot, "parser.y")]);

console.log("==> flex (lexical analyser)");
run("flex", ["-o", lexerC, join(sourceRoot, "lexer.l")]);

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
].map((file) => join(sourceRoot, file));

console.log("==> C compiler (native CLI)");
run(process.env.CC || (process.platform === "win32" ? "gcc" : "cc"), [
  ...sources,
  parserC,
  lexerC,
  `-I${sourceRoot}`,
  `-I${buildRoot}`,
  "-O2",
  "-std=gnu99",
  "-Wall",
  "-Wextra",
  "-Wno-unused-function",
  "-o",
  output,
  "-lm",
]);

console.log(`Native compiler: ${output}`);
