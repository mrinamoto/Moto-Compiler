# Moto Compiler

Moto Compiler is a bilingual educational C-subset compiler built with C, Flex, Bison, WebAssembly, React, and TypeScript. It runs entirely in the browser and exposes the internal compiler stages for study in a Compiler Design Lab.

## Overview

Write C-like programs with English or Bangla keywords, compile and execute them locally in WebAssembly, and inspect tokens, AST, semantic annotations, symbol data, three-address code (TAC), optimization results, and x86-style pseudo-assembly.

## Key features

- English and Bangla keywords, identifiers, and numerals
- Flex lexer and Bison LALR(1) parser with source locations
- Typed AST, scoped symbol table, structs, arrays, and a single-level pointer subset
- Function calls, recursion, semantic type checks, and runtime safety limits
- TAC with correct logical short-circuiting and basic optimizations
- Educational pseudo-assembly (displayed, not assembled or executed)
- Browser-side AST interpreter; source is never sent to a compiler server
- Responsive bilingual IDE, light/dark themes, clickable diagnostics, samples, and stdin
- 26-case native regression suite and GitHub Actions verification

## Compiler pipeline

```mermaid
flowchart LR
  S[Source] --> L[Flex Lexer]
  L --> P[Bison Parser]
  P --> A[AST]
  A --> M[Semantic Analysis]
  M --> T[Three-address Code]
  T --> O[Optimization]
  O --> C[Pseudo-assembly]
```

```mermaid
flowchart LR
  A[Semantically valid AST] --> I[Bounded AST Interpreter]
  I --> O[Program Output]
```

## Architecture and technology

- `compiler/src/`: GNU99 compiler core, grammar, lexer, semantic analysis, IR, optimizer, code generator, and interpreter
- `compiler/tests/`: focused valid/invalid source fixtures and regression runner
- `src/lib/compiler.worker.ts`: browser worker that owns the Emscripten module
- `src/routes/index.tsx`: TanStack Start compiler studio
- React 19, TypeScript, TanStack Start/Router/Query, Vite, Nitro, Tailwind CSS, Radix/shadcn
- Emscripten WebAssembly with the stable internal ABI `bhasha_compile` / `bhasha_free`

## Supported language subset

Types include `int`, `float`, `char`, `void`, structs, one-dimensional arrays, and a limited single-level pointer model. The grammar supports declarations, assignment, arithmetic/relational/logical expressions, postfix increment/decrement, `if`/`else`, `while`, `for`, `break`, `continue`, functions, recursion, returns, struct members, `printf`, `scanf`, comments, and ignored preprocessor-directive lines.

Bangla aliases are normalized by the lexer, so English and Bangla syntax may be mixed. Open the in-app keyword reference for the supported mappings.

## Quick start

Install [Bun 1.3.14 or newer](https://bun.sh/) and run:

```powershell
bun install --frozen-lockfile
bun run dev
```

Open the local URL printed by Vite. See [Windows setup](docs/WINDOWS_SETUP.md) for a fresh-machine guide.

## Build and test

```powershell
bun run typecheck
bun run lint
bun run test:compiler
bun run build
```

`bun run check` runs all four validations. Preview a production build with `bun run preview`; `bun run start` is the network-accessible preview alias.

## Rebuilding the compiler and WebAssembly

The checked-in WASM lets normal web development run without a native compiler toolchain. To modify the compiler core, install Flex 2.6+, Bison 3.8+, a GNU99 C compiler, and the Emscripten SDK, then run:

```powershell
bun run compiler:build
bun run test:compiler
bun run compiler:wasm
```

Keep the compatibility artifact names `bhashac.js` and `bhashac.wasm`. The final WASM asset belongs in `public/wasm/` and is intentionally versioned.

## Examples

The IDE includes output, arithmetic, conditions, loops, recursion, input, arrays, structs, pointers, optimizer, Bangla-only, mixed-language, and intentional semantic-error examples. Regression fixtures in `compiler/tests/fixtures/` provide smaller reproducible cases.

## Project structure

```text
Moto-Compiler/
├─ .github/workflows/ci.yml
├─ compiler/
│  ├─ src/                 # Flex/Bison/C compiler sources
│  ├─ scripts/             # native and WASM build runners
│  └─ tests/               # regression runner and .bc fixtures
├─ docs/WINDOWS_SETUP.md
├─ public/wasm/bhashac.wasm
├─ src/
│  ├─ components/          # compiler-specific views and UI primitives
│  ├─ lib/                 # bridge, worker, samples, i18n
│  └─ routes/              # TanStack Start application
├─ bun.lock
└─ package.json
```

## Screenshots

Add verified screenshots to a future `docs/images/` directory after running the application. No synthetic screenshots are included.

## Known limitations

Moto Compiler intentionally implements an educational C subset, not ISO C. It does not provide a full preprocessor, prototypes, multidimensional arrays, `switch`, `do-while`, full pointer arithmetic, binary object generation, or native execution of pseudo-assembly. Return checking is type-aware but not path-sensitive across every control-flow branch.

## Deployment

Vercel is the preferred deployment target. The Nitro preset is already `vercel`; deployment needs only the Bun install/build steps and the checked-in WASM asset. No database, secret, native compiler, or server-side execution service is required.

## Academic purpose and attribution

This application is intended for learning and demonstrating compiler construction. Built and significantly extended as an academic compiler project from an existing project foundation used with permission. Moto Compiler includes additional engineering, compiler-correctness improvements, testing, UI/UX work, documentation, and release preparation.

## License status

No project license was found during release preparation. Permission to study and modify the original foundation does not automatically establish a public open-source license. Preserve any third-party notices, and obtain/document the appropriate publication permission before making the repository public. No license has been invented or added.
