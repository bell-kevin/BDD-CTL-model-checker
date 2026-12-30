// The website runs the C checker as WebAssembly. These tests hold it against
// the command line version. Build both first: make -C c_src all wasm
import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { readFileSync } from 'node:fs';
import test from 'node:test';
import { fileURLToPath } from 'node:url';

import { examples } from '../site/examples.js';
import { run } from '../site/run.js';
import { advice, fromFile, readAnswer, toFile } from '../site/system.js';

const at = (path) => fileURLToPath(new URL(`../${path}`, import.meta.url));
const program = new WebAssembly.Module(readFileSync(at('site/ctl_checker.wasm')));
const inBrowser = (input) => run(program, ['ctl_checker', '--path', '-'], input);
const onCommandLine = (input) => {
  const { status, stdout, stderr } = spawnSync(at('c_src/ctl_checker'), ['--path', '-'], { input, encoding: 'utf8' });
  return { code: status, out: stdout, err: stderr.trim() };
};
const same = (input) => assert.deepEqual(inBrowser(input), onCommandLine(input), input);

// A small random number generator, so that a failure can be repeated.
function randomFrom(seed) {
  return () => {
    seed = (seed + 0x6d2b79f5) | 0;
    let t = Math.imul(seed ^ (seed >>> 15), 1 | seed);
    t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t;
    return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
  };
}

function randomSystem(random) {
  const below = (n) => Math.floor(random() * n);
  const pick = (list) => list[below(list.length)];
  const rule = (depth) => {
    const kind = random();
    if (depth === 0 || kind < 0.15) return pick(['p', 'q', 'r']);
    if (kind < 0.27) return `NOT ${rule(depth - 1)}`;
    if (kind < 0.53) return `(${rule(depth - 1)} ${pick(['AND', 'OR'])} ${rule(depth - 1)})`;
    if (kind < 0.87) return `${pick(['EX', 'AX', 'EF', 'AF', 'EG', 'AG'])} ${rule(depth - 1)}`;
    return `${pick(['E', 'A'])}[${rule(depth - 1)} U ${rule(depth - 1)}]`;
  };
  const count = 1 + below(9);
  const steps = [];
  for (let from = 0; from < count; from++) {
    for (let left = 1 + below(3); left > 0; left--) steps.push([from, below(count)]);
  }
  return {
    labels: Array.from({ length: count }, () => ['p', 'q', 'r'].filter(() => random() < 0.45)),
    steps,
    starts: [below(count)],
    rule: rule(4),
  };
}

test('the microwave files give the same answers', () => {
  for (const [file, holds, path] of [['microwave-bug.txt', false, [0, 1, 2, 3]], ['microwave.txt', true, []]]) {
    const input = readFileSync(at(`examples/${file}`), 'utf8');
    same(input);
    const answer = readAnswer(inBrowser(input));
    assert.equal(answer.holds, holds);
    assert.deepEqual(answer.path, path);
  }
});

test('2,000 random systems give the same answers and paths', () => {
  const random = randomFrom(6840);
  for (let i = 0; i < 2000; i++) same(toFile(randomSystem(random)));
});

test('a system with hundreds of states gives the same answer', () => {
  const count = 600;
  const ring = {
    labels: Array.from({ length: count }, (_, state) => (state === count - 1 ? ['last'] : [])),
    steps: Array.from({ length: count }, (_, state) => [state, (state + 1) % count]),
    starts: [0],
    rule: 'AF last',
  };
  same(toFile(ring));
  same(toFile({ ...ring, rule: 'AG NOT last' }));
});

test('broken input gives the same clear message and never a crash', () => {
  const good = readFileSync(at('examples/microwave-bug.txt'), 'utf8');
  const random = randomFrom(2025);
  const junk = ['', '-1', '9999', '(((', 'NOT ', '\n', 'x'.repeat(70), '→', 'AG '.repeat(90), '\r\n', ']', 'U'];
  let refused = 0;
  for (let i = 0; i < 600; i++) {
    const cut = Math.floor(random() * good.length);
    const input = good.slice(0, cut) + junk[i % junk.length] + good.slice(cut + Math.floor(random() * 12));
    same(input);
    const answer = readAnswer(inBrowser(input));
    if (answer.error) refused++;
    assert.notEqual(inBrowser(input).code, -1);
  }
  assert.ok(refused > 300);
  same('');
  assert.equal(readAnswer(inBrowser('states 2000000000\ninit 1 0\n')).error, 'Out of memory');
  same(good.replace(/AG.*/, `${'('.repeat(255)}open${')'.repeat(250)}`));
});

test('systems survive the trip through a file', () => {
  const random = randomFrom(7);
  for (let i = 0; i < 200; i++) {
    const system = randomSystem(random);
    assert.deepEqual(fromFile(toFile(system)), system);
  }
  assert.equal(fromFile('states 2\ninit 1 5\ntransitions 0\nlabels 0\np'), null);
  assert.equal(fromFile('hello'), null);
});

test('the examples on the site give the answers their words promise', () => {
  for (const { name, system, holds } of examples) {
    assert.equal(readAnswer(inBrowser(toFile(system))).holds, holds, name);
    assert.deepEqual(advice(system), [], name);
  }
});

test('advice points out dead ends and misspelled labels', () => {
  const notes = advice({ labels: [['open'], []], steps: [[0, 1]], starts: [0], rule: 'AG not opne' });
  assert.equal(notes.length, 3);
  assert.match(notes[0], /State 1 has no next step/);
  assert.match(notes[1], /capitals: NOT/);
  assert.match(notes[2], /label opne/);
});
