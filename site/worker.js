// Keeps the checker off the page's own thread, so a big system can't freeze it.
import { run } from './run.js';

const program = fetch('ctl_checker.wasm')
  .then((response) => {
    if (!response.ok) throw new Error(`ctl_checker.wasm: ${response.status}`);
    return response.arrayBuffer();
  })
  .then((bytes) => WebAssembly.compile(bytes));

onmessage = async ({ data: { id, input } }) => {
  try {
    postMessage({ id, result: run(await program, ['ctl_checker', '--path', '-'], input) });
  } catch {
    postMessage({ broken: true });
  }
};
