// Demo page for the mini-gmp-plus-plus WebAssembly module.
//
// Deployed (GitHub Pages): the built artifacts sit next to this file.
// Local dev: serve the repo root (e.g. python3 -m http.server) and open
// /web/ - the artifacts are then fetched from builds/wasm-release/bin/.

const status = document.getElementById("status");
const app = document.getElementById("app");
const out = document.getElementById("out");

let createMiniGmpPlusPlus;
try {
  ({ default: createMiniGmpPlusPlus } = await import("./mini-gmp-plus-plus.js"));
} catch {
  ({ default: createMiniGmpPlusPlus } = await import(
    "../builds/wasm-release/bin/mini-gmp-plus-plus.js"
  ));
}
const MiniGmp = await createMiniGmpPlusPlus();

status.textContent = "module loaded";
app.hidden = false;

const ops = {
  add: (a, b) => a.add(b),
  sub: (a, b) => a.sub(b),
  mul: (a, b) => a.mul(b),
  div: (a, b) => a.div(b),
  pow: (a) => a.pow(64),
};

// The module cannot report bad input: an invalid string or a division by
// zero aborts it (RuntimeError: Aborted()) instead of throwing a useful
// error.  So the page checks the inputs before calling it.
const DECIMAL_INTEGER = /^-?\d+$/;

for (const button of app.querySelectorAll("button")) {
  button.addEventListener("click", () => {
    const op = button.dataset.op;
    const usesB = op !== "pow";
    const aText = document.getElementById("a").value.trim();
    const bText = document.getElementById("b").value.trim();
    if (!DECIMAL_INTEGER.test(aText)) {
      out.textContent = "a is not a decimal integer";
      return;
    }
    if (usesB && !DECIMAL_INTEGER.test(bText)) {
      out.textContent = "b is not a decimal integer";
      return;
    }
    if (op === "div" && /^-?0+$/.test(bText)) {
      out.textContent = "division by zero";
      return;
    }
    // Values live on the WebAssembly heap until delete() is called.
    const values = [];
    const keep = (value) => {
      values.push(value);
      return value;
    };
    try {
      const a = keep(new MiniGmp.MiniMPZ(aText, 10));
      const b = usesB ? keep(new MiniGmp.MiniMPZ(bText, 10)) : null;
      out.textContent = keep(ops[op](a, b)).toString(10);
    } catch (err) {
      out.textContent = String(err);
    } finally {
      for (const value of values) value.delete();
    }
  });
}
