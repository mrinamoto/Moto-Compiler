/**
 * Bridge between the React front end and the C compiler that runs as
 * WebAssembly.  The whole compilation pipeline lives in C (compiler/src);
 * this file only ships the source text in and reads the JSON report out.
 */

export type Token = { lexeme: string; kind: string; note: string; line: number; col: number };
export type Symbol = {
  name: string;
  type: string;
  kind: string;
  scope: string;
  line: number;
  size: number;
  offset: number;
};
export type Diagnostic = {
  phase: string;
  level: "error" | "warning";
  en: string;
  bn: string;
  line: number;
  col: number;
};
export type KeywordPair = { word: string; english: string };

export type CompileResult = {
  ok: boolean;
  exitCode: number;
  tokenCount: number;
  irCount: number;
  irOptimizedCount: number;
  registersUsed: number;
  spillCount: number;
  tokens: Token[];
  symbols: Symbol[];
  diagnostics: Diagnostic[];
  keywords: KeywordPair[];
  parseTree: string;
  semantic: string;
  semanticTree: string;
  ir: string;
  optimizeReport: string;
  irOptimized: string;
  assembly: string;
  output: string;
};

type Reply = { id?: number; result?: CompileResult; error?: string; ready?: boolean };
let worker: Worker | null = null;
let sequence = 0;
const pending = new Map<
  number,
  { resolve: (r: CompileResult) => void; reject: (e: Error) => void }
>();

function getWorker() {
  if (typeof window === "undefined")
    throw new Error("The compiler is available in the browser only.");
  if (!worker) {
    worker = new Worker(new URL("./compiler.worker.ts", import.meta.url), { type: "module" });
    worker.onmessage = ({ data }: MessageEvent<Reply>) => {
      if (data.id === undefined) return;
      const request = pending.get(data.id);
      if (!request) return;
      pending.delete(data.id);
      if (data.result) request.resolve(data.result);
      else request.reject(new Error(data.error ?? "Compiler worker failed."));
    };
    worker.onerror = (event) => {
      const error = new Error(event.message || "Compiler worker could not be initialized.");
      pending.forEach(({ reject }) => reject(error));
      pending.clear();
      worker?.terminate();
      worker = null;
    };
  }
  return worker;
}

export async function compile(source: string, stdinText: string): Promise<CompileResult> {
  if (new Blob([source]).size > 256 * 1024)
    throw new Error("Source is too large. Moto Compiler accepts up to 256 KiB.");
  if (new Blob([stdinText]).size > 64 * 1024)
    throw new Error("Program input is too large. The limit is 64 KiB.");
  const id = ++sequence;
  return new Promise((resolve, reject) => {
    pending.set(id, { resolve, reject });
    getWorker().postMessage({ id, source, stdin: stdinText });
  });
}

export function warmUp() {
  if (typeof window !== "undefined") getWorker();
}
