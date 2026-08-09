import { spawnSync } from "node:child_process";
import { existsSync, readFileSync } from "node:fs";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath } from "node:url";

import { cases } from "./cases.mjs";

const testsRoot = dirname(fileURLToPath(import.meta.url));
const projectRoot = resolve(testsRoot, "..", "..");
const candidates = [
  process.env.BHASHAC_BIN,
  join(projectRoot, "compiler", "build", "bhashac.exe"),
  join(projectRoot, "compiler", "build", "bhashac"),
].filter(Boolean);
const binary = candidates.find((candidate) => existsSync(candidate));

if (!binary) {
  console.error("Native compiler not found. Run `bun run compiler:build` first.");
  process.exit(1);
}

let passed = 0;
const failures = [];

function assert(condition, message) {
  if (!condition) throw new Error(message);
}

function matchingDiagnostic(result, expected) {
  return result.diagnostics.find(
    (item) =>
      (!expected.phase || item.phase === expected.phase) &&
      (!expected.level || item.level === expected.level) &&
      (!expected.contains || item.en.toLowerCase().includes(expected.contains.toLowerCase())) &&
      (!expected.colAtLeast || item.col >= expected.colAtLeast),
  );
}

for (const test of cases) {
  try {
    const fixture = join(testsRoot, "fixtures", `${test.name}.bc`);
    const run = spawnSync(binary, [fixture], {
      cwd: projectRoot,
      input: test.stdin ?? "",
      encoding: "utf8",
      maxBuffer: 10 * 1024 * 1024,
      windowsHide: true,
    });
    assert(!run.error, `could not execute compiler: ${run.error?.message}`);
    assert(run.status === 0, `compiler process exited ${run.status}: ${run.stderr}`);
    const result = JSON.parse(run.stdout.trim());

    assert(result.ok === test.ok, `expected ok=${test.ok}, received ${result.ok}`);
    if (test.output !== undefined)
      assert(result.output === test.output, `output ${JSON.stringify(result.output)}`);
    if (test.exitCode !== undefined)
      assert(result.exitCode === test.exitCode, `exitCode ${result.exitCode}`);
    for (const lexeme of test.tokenLexemes ?? []) {
      assert(
        result.tokens.some((token) => token.lexeme === lexeme),
        `missing token ${JSON.stringify(lexeme)}`,
      );
    }
    for (const kind of test.tokenKinds ?? []) {
      assert(
        result.tokens.some((token) => token.kind === kind),
        `missing token kind ${kind}`,
      );
    }
    for (const value of test.parseContains ?? [])
      assert(result.parseTree.includes(value), `parse tree missing ${value}`);
    for (const value of test.irContains ?? [])
      assert(result.ir.includes(value), `IR missing ${value}`);
    for (const value of test.optimizeContains ?? [])
      assert(result.optimizeReport.includes(value), `optimizer report missing ${value}`);
    for (const name of test.symbols ?? [])
      assert(
        result.symbols.some((symbol) => symbol.name === name),
        `missing symbol ${name}`,
      );
    if (test.irOrder) {
      let cursor = -1;
      for (const value of test.irOrder) {
        const next = result.ir.indexOf(value, cursor + 1);
        assert(next > cursor, `IR does not preserve expected order at ${JSON.stringify(value)}`);
        cursor = next;
      }
    }
    if (test.diagnostic)
      assert(
        matchingDiagnostic(result, test.diagnostic),
        `missing diagnostic ${JSON.stringify(test.diagnostic)}`,
      );
    for (const expected of test.diagnostics ?? []) {
      assert(
        matchingDiagnostic(result, expected),
        `missing diagnostic ${JSON.stringify(expected)}`,
      );
    }

    console.log(`PASS ${test.name}`);
    passed++;
  } catch (error) {
    failures.push(`${test.name}: ${error instanceof Error ? error.message : String(error)}`);
    console.error(`FAIL ${failures.at(-1)}`);
  }
}

console.log(`\n${passed}/${cases.length} compiler regression cases passed.`);
if (failures.length) process.exit(1);
