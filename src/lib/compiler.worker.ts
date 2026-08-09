import type { CompileResult } from "./compiler";

type EmscriptenModule = {
  ccall: (name: string, ret: string | null, argTypes: string[], args: unknown[]) => unknown;
  UTF8ToString: (ptr: number) => string;
};

let modulePromise: Promise<EmscriptenModule> | null = null;

function getModule() {
  modulePromise ??= import("./wasm/bhashac.js").then((module) =>
    module.default({ locateFile: (path: string) => `/wasm/${path}` }),
  );
  return modulePromise;
}

self.onmessage = async (event: MessageEvent<{ id: number; source: string; stdin: string }>) => {
  const { id, source, stdin } = event.data;
  try {
    const mod = await getModule();
    const ptr = mod.ccall(
      "bhasha_compile",
      "number",
      ["string", "string"],
      [source, stdin],
    ) as number;
    const result = JSON.parse(mod.UTF8ToString(ptr)) as CompileResult;
    mod.ccall("bhasha_free", null, ["number"], [ptr]);
    result.assembly = result.assembly.replace(
      "; Alpha target assembly",
      "; Moto Compiler target assembly",
    );
    self.postMessage({ id, result });
  } catch (error) {
    self.postMessage({
      id,
      error: error instanceof Error ? error.message : String(error),
    });
  }
};

void getModule().then(
  () => self.postMessage({ ready: true }),
  (error) => self.postMessage({ ready: false, error: String(error) }),
);
