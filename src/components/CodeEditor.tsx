import { useEffect, useRef } from "react";

type Props = {
  value: string;
  onChange: (v: string) => void;
  errorLines: number[];
  ariaLabel: string;
  focusLine?: number | null;
};

/** Plain textarea editor with a synced gutter and error line highlighting. */
export function CodeEditor({ value, onChange, errorLines, ariaLabel, focusLine }: Props) {
  const taRef = useRef<HTMLTextAreaElement>(null);
  const gutterRef = useRef<HTMLDivElement>(null);
  const lines = value.split("\n");

  useEffect(() => {
    const ta = taRef.current;
    const g = gutterRef.current;
    if (!ta || !g) return;
    const sync = () => {
      g.scrollTop = ta.scrollTop;
    };
    ta.addEventListener("scroll", sync);
    return () => ta.removeEventListener("scroll", sync);
  }, []);

  useEffect(() => {
    if (!focusLine || !taRef.current) return;
    const ta = taRef.current;
    const start = value
      .split("\n")
      .slice(0, focusLine - 1)
      .reduce((n, line) => n + line.length + 1, 0);
    const end = start + (value.split("\n")[focusLine - 1]?.length ?? 0);
    ta.focus();
    ta.setSelectionRange(start, end);
    ta.scrollTop = Math.max(0, (focusLine - 4) * 24);
  }, [focusLine, value]);

  const handleKey = (e: React.KeyboardEvent<HTMLTextAreaElement>) => {
    if (e.key !== "Tab") return;
    e.preventDefault();
    const ta = e.currentTarget;
    const s = ta.selectionStart;
    const next = value.slice(0, s) + "    " + value.slice(ta.selectionEnd);
    onChange(next);
    requestAnimationFrame(() => {
      ta.selectionStart = ta.selectionEnd = s + 4;
    });
  };

  return (
    <div className="relative flex w-full min-w-0 max-w-full overflow-hidden rounded-xl border border-border bg-code-bg font-mono text-[13px] leading-6 transition focus-within:border-primary focus-within:ring-2 focus-within:ring-primary/25">
      <div
        ref={gutterRef}
        aria-hidden
        className="scroll-slim shrink-0 overflow-hidden border-r border-white/10 bg-black/20 py-3 text-right select-none"
        style={{ width: 52 }}
      >
        {lines.map((_, i) => (
          <div
            key={i}
            className={
              errorLines.includes(i + 1)
                ? "bg-destructive/30 px-3 text-code-fg"
                : "px-3 text-code-fg/40"
            }
          >
            {i + 1}
          </div>
        ))}
      </div>
      <textarea
        ref={taRef}
        aria-label={ariaLabel}
        spellCheck={false}
        value={value}
        onChange={(e) => onChange(e.target.value)}
        onKeyDown={handleKey}
        className="scroll-slim h-[30rem] min-h-[20rem] min-w-0 flex-1 resize-y bg-transparent px-4 py-3 text-code-fg caret-primary outline-none lg:h-[38rem]"
      />
    </div>
  );
}
