# Windows setup

## Run the website

Install Git, a modern browser, and Bun 1.3.14 or newer. In PowerShell:

```powershell
cd F:\Projects\Moto-Compiler
bun install --frozen-lockfile
bun run dev
```

For a production verification:

```powershell
bun run build
bun run preview
```

After `bun run build`, `bun run start` runs the same preview server on all local interfaces. Normal web development uses the checked-in `public/wasm/bhashac.wasm`; Flex, Bison, GCC, and Emscripten are not required.

## Validate the project

```powershell
bun run typecheck
bun run lint
bun run test:compiler
bun run build
```

Or run the same validations together:

```powershell
bun run check
```

## Rebuild native compiler sources on Windows

The native build was verified with Bison 3.8.2, Flex 2.6.4, and GCC 16.1 available on `PATH`:

```powershell
bun run compiler:build
bun run test:compiler
```

The executable is generated at `compiler\build\bhashac.exe` and is intentionally ignored by Git.

## Rebuild WebAssembly on Windows

Install the official Emscripten SDK, activate it in the current shell, and verify `emcc --version` works. Then:

```powershell
cd F:\Projects\Moto-Compiler
bun run compiler:wasm
bun run build
```

The script regenerates Bison/Flex output, replaces `src\lib\wasm\bhashac.js`, and replaces `public\wasm\bhashac.wasm`. Commit both browser artifacts when compiler C sources change.

An alternative reliable workflow is WSL Ubuntu with `build-essential`, `bison`, and `flex`; Emscripten must still be installed from its supported SDK. Run the repository from the mounted Windows drive and use the same Bun scripts.

## Troubleshooting

- `bun` not found: reopen PowerShell after installation or add `%USERPROFILE%\.bun\bin` to `PATH`.
- `bison`, `flex`, or `gcc` not found: these are needed only for native compiler rebuilds.
- `emcc` not found: activate `emsdk_env` in the same shell before `bun run compiler:wasm`.
- WASM fetch failure: use `bun run dev` or `bun run preview`; do not open generated HTML directly from disk.
