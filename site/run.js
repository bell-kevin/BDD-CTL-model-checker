// Runs ctl_checker.wasm: the C program from c_src, unchanged, with a small
// stand-in for the operating system. It can read standard input, print, and
// exit. Everything else it might ask for is refused.

const OK = 0;
const BAD_FILE = 8;
const NOT_SUPPORTED = 52;

class Exit {
  constructor(code) {
    this.code = code;
  }
}

export function run(module, args, input) {
  const stdin = new TextEncoder().encode(input);
  const argv = args.map((arg) => new TextEncoder().encode(`${arg}\0`));
  const printed = { 1: [], 2: [] };
  let read = 0;
  let memory;

  const view = () => new DataView(memory.buffer);
  const bytes = () => new Uint8Array(memory.buffer);
  const pieces = (list, count) =>
    Array.from({ length: count }, (_, i) => [
      view().getUint32(list + i * 8, true),
      view().getUint32(list + i * 8 + 4, true),
    ]);

  const system = {
    args_sizes_get(count, size) {
      view().setUint32(count, argv.length, true);
      view().setUint32(size, argv.reduce((sum, arg) => sum + arg.length, 0), true);
      return OK;
    },
    args_get(pointers, buffer) {
      for (const arg of argv) {
        view().setUint32(pointers, buffer, true);
        bytes().set(arg, buffer);
        pointers += 4;
        buffer += arg.length;
      }
      return OK;
    },
    fd_read(fd, list, count, done) {
      if (fd !== 0) return BAD_FILE;
      let total = 0;
      for (const [start, length] of pieces(list, count)) {
        const part = stdin.subarray(read, read + length);
        bytes().set(part, start);
        read += part.length;
        total += part.length;
      }
      view().setUint32(done, total, true);
      return OK;
    },
    fd_write(fd, list, count, done) {
      if (!printed[fd]) return BAD_FILE;
      let total = 0;
      for (const [start, length] of pieces(list, count)) {
        printed[fd].push(bytes().slice(start, start + length));
        total += length;
      }
      view().setUint32(done, total, true);
      return OK;
    },
    fd_fdstat_get(fd, result) {
      if (fd > 2) return BAD_FILE;
      bytes().fill(0, result, result + 24);
      return OK;
    },
    fd_close: () => OK,
    fd_prestat_get: () => BAD_FILE, // no folders to offer
    proc_exit(code) {
      throw new Exit(code);
    },
  };

  const imports = {};
  for (const { module: from, name } of WebAssembly.Module.imports(module)) {
    imports[from] ??= {};
    imports[from][name] = system[name] ?? (() => NOT_SUPPORTED);
  }

  const text = (parts) => new TextDecoder().decode(join(parts));
  let code = 0;
  try {
    const instance = new WebAssembly.Instance(module, imports);
    memory = instance.exports.memory;
    instance.exports._start();
  } catch (error) {
    if (error instanceof Exit) code = error.code;
    else return { code: -1, out: '', err: 'The checker ran out of room' };
  }
  return { code, out: text(printed[1]), err: text(printed[2]).trim() };
}

function join(parts) {
  const whole = new Uint8Array(parts.reduce((sum, part) => sum + part.length, 0));
  let at = 0;
  for (const part of parts) {
    whole.set(part, at);
    at += part.length;
  }
  return whole;
}
