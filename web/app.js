// Demo page for the mini-gmp-plus-plus WebAssembly module.
//
// Deployed (GitHub Pages): the built artifacts sit next to this file.
// Local dev: serve the repo root (e.g. python3 -m http.server) and open
// /web/ - the artifacts are then fetched from builds/wasm-release/bin/.

const status = document.getElementById("status");
const app = document.getElementById("app");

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

// Mode switch: integers (MiniMPZ) or floats (MiniMPF).
for (const radio of app.querySelectorAll('input[name="mode"]')) {
  radio.addEventListener("change", () => {
    document.getElementById("int").hidden = radio.value !== "int";
    document.getElementById("float").hidden = radio.value !== "float";
  });
}

// Values live on the WebAssembly heap until delete() is called: run() hands
// fn a keep() that registers each value, and frees them all afterwards.
function run(out, fn) {
  const values = [];
  const keep = (value) => {
    values.push(value);
    return value;
  };
  try {
    out.textContent = fn(keep);
  } catch (err) {
    out.textContent = String(err);
  } finally {
    for (const value of values) value.delete();
  }
}

// The module cannot report bad input: an invalid string or a division by
// zero aborts it (RuntimeError: Aborted()) instead of throwing a useful
// error, and MiniMPF turns an infinite or NaN double into 0.  So the page
// checks the inputs before calling it.

// --- Integers (MiniMPZ) ------------------------------------------------------

const intOps = {
  add: (a, b) => a.add(b),
  sub: (a, b) => a.sub(b),
  mul: (a, b) => a.mul(b),
  div: (a, b) => a.div(b),
  pow: (a) => a.pow(64),
};

const DECIMAL_INTEGER = /^-?\d+$/;

const intOut = document.getElementById("out");
for (const button of document.querySelectorAll("#int button")) {
  button.addEventListener("click", () => {
    const op = button.dataset.op;
    const usesB = op !== "pow";
    const aText = document.getElementById("a").value.trim();
    const bText = document.getElementById("b").value.trim();
    if (!DECIMAL_INTEGER.test(aText)) {
      intOut.textContent = "a is not a decimal integer";
      return;
    }
    if (usesB && !DECIMAL_INTEGER.test(bText)) {
      intOut.textContent = "b is not a decimal integer";
      return;
    }
    if (op === "div" && /^-?0+$/.test(bText)) {
      intOut.textContent = "division by zero";
      return;
    }
    run(intOut, (keep) => {
      const a = keep(new MiniGmp.MiniMPZ(aText, 10));
      const b = usesB ? keep(new MiniGmp.MiniMPZ(bText, 10)) : null;
      return keep(intOps[op](a, b)).toString(10);
    });
  });
}

// --- Floats (MiniMPF) --------------------------------------------------------

const floatOps = {
  add: { symbol: "+", mpf: (a, b) => a.add(b), js: (a, b) => a + b },
  sub: { symbol: "\u2212", mpf: (a, b) => a.sub(b), js: (a, b) => a - b },
  mul: { symbol: "\u00d7", mpf: (a, b) => a.mul(b), js: (a, b) => a * b },
};

const DECIMAL_NUMBER = /^[+-]?(\d+\.?\d*|\.\d+)(e[+-]?\d+)?$/i;

// The double nearest to the text, or an error message.
function parseDouble(name, text) {
  if (!DECIMAL_NUMBER.test(text)) {
    return { error: `${name} is not a decimal number (like 0.1, -2.5 or 6.02e23)` };
  }
  const value = Number(text);
  if (!Number.isFinite(value)) {
    return { error: `${name} is outside the range of a double` };
  }
  return { value };
}

// A MiniMPF value m * 2^e is a finite decimal: written with the module's own
// integers, as m * 2^e for e >= 0 and as m * 5^-e / 10^-e otherwise.
function exactDecimal(f, keep) {
  const m = keep(f.mantissa());
  const e = f.exponent();
  if (e >= 0) {
    return keep(m.mul(keep(keep(new MiniGmp.MiniMPZ("2", 10)).pow(e)))).toString(10);
  }
  const k = -e;
  const scaled = keep(m.mul(keep(keep(new MiniGmp.MiniMPZ("5", 10)).pow(k)))).toString(10);
  const negative = scaled.startsWith("-");
  const digits = (negative ? scaled.slice(1) : scaled).padStart(k + 1, "0");
  const decimal = `${digits.slice(0, -k)}.${digits.slice(-k)}`.replace(/\.?0+$/, "");
  return (negative ? "-" : "") + decimal;
}

function binaryForm(f, keep) {
  if (f.isZero()) return "0";
  return `${keep(f.mantissa()).toString(10)} \u00d7 2^${f.exponent()}`;
}

const floatOut = document.getElementById("fout");
for (const button of document.querySelectorAll("#float button")) {
  button.addEventListener("click", () => {
    const op = floatOps[button.dataset.op];
    const a = parseDouble("a", document.getElementById("fa").value.trim());
    const b = parseDouble("b", document.getElementById("fb").value.trim());
    if (a.error || b.error) {
      floatOut.textContent = a.error ?? b.error;
      return;
    }
    run(floatOut, (keep) => {
      const fa = keep(new MiniGmp.MiniMPF(a.value));
      const fb = keep(new MiniGmp.MiniMPF(b.value));
      const r = keep(op.mpf(fa, fb));
      return [
        `exact a ${op.symbol} b:`,
        exactDecimal(r, keep),
        `= ${binaryForm(r, keep)}`,
        "",
        "rounded to a double (toward zero):",
        String(r.estimate()),
        "plain JavaScript doubles give:",
        String(op.js(a.value, b.value)),
        "",
        "the inputs as doubles, exactly:",
        `a = ${exactDecimal(fa, keep)}`,
        `b = ${exactDecimal(fb, keep)}`,
      ].join("\n");
    });
  });
}
