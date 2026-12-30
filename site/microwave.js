// The microwave at the top of the page. Its steps are buttons: every press asks
// the checker again.
import { createChecker } from './checker.js';
import { addArrow, arrowhead, boxOf, cornered, markPath, redrawOnResize, stepsOf } from './picture.js';
import { toFile } from './system.js';

const LABELS = [['open'], [], ['heating'], ['open', 'heating']];
const STEPS = {
  close: { from: 0, to: 1, words: 'close the door' },
  open: { from: 1, to: 0, words: 'open the door' },
  start: { from: 1, to: 2, words: 'press start' },
  stop: { from: 2, to: 1, words: 'let it finish' },
  bug: { from: 2, to: 3, words: 'open the door' },
  fix: { from: 2, to: 0, words: 'open the door' },
  cool: { from: 3, to: 0, words: 'wait for the heat to go off' },
};
const STAYING = ['leave the door open', 'leave the door closed', 'let it heat', 'leave it as it is'];
const AT_FIRST = ['close', 'open', 'start', 'stop', 'bug', 'cool'];

const list = (words) => (words.length < 2 ? words.join('') : `${words.slice(0, -1).join(', ')}, then ${words.at(-1)}`);
const steps = (count) => (count === 1 ? '1 step' : `${count} steps`);
const sentence = (text) => text[0].toUpperCase() + text.slice(1);

const RULES = {
  never: {
    code: 'AG NOT (open AND heating)',
    words: 'It never heats with the door open.',
    async explain({ holds }, moves, on) {
      if (holds) {
        const heats = await ask(on, 'EF heating');
        return `No path leads to heating with the door open.${heats.holds ? '' : ' But now it never heats at all.'}`;
      }
      const sometimes = on.has('fix') ? ' Sometimes opening the door does stop the heat, so a quick test could miss this.' : '';
      return `It breaks in ${steps(moves.length)}: ${list(moves)}. The heat stays on.${sometimes}`;
    },
  },
  can: {
    code: 'EF heating',
    words: 'It can heat.',
    explain: ({ holds }, moves) =>
      holds ? `It takes ${steps(moves.length)}: ${list(moves)}.` : 'No path ever gets to heating.',
  },
  soon: {
    code: 'AF heating',
    words: 'It heats sooner or later.',
    explain: ({ holds }, moves) =>
      holds ? 'Every path gets to heating in the end.' : `One path never heats: ${list(moves)}, and so on forever.`,
  },
  back: {
    code: 'AG EF open',
    words: 'The door can always be opened again.',
    explain: ({ holds }, moves) =>
      holds
        ? 'From every state, some path leads back to an open door.'
        : `${sentence(list(moves))}. From there, the door can never open again.`,
  },
};

const check = createChecker();
const root = document.querySelector('#microwave');
const machine = root.querySelector('.machine');
const wires = machine.querySelector('.wires');
const nodes = [...machine.querySelectorAll('.node')];
const buttons = Object.fromEntries([...machine.querySelectorAll('.step')].map((button) => [button.dataset.step, button]));
const answerWord = root.querySelector('.answer');
const why = root.querySelector('.why');
const note = root.querySelector('.staying');
const fix = root.querySelector('#fix');
const reset = root.querySelector('#reset');

let on = new Set(AT_FIRST);
let rule = 'never';
let answer = { holds: false, path: [0, 1, 2, 3], loop: -1 };
let latest = 0;

const deadEnds = (chosen) => LABELS.map((_, state) => state).filter((state) => ![...chosen].some((name) => STEPS[name].from === state));

function ask(chosen, code) {
  // A state with no way on stays as it is, because CTL paths never end.
  const possible = [...chosen].map((name) => [STEPS[name].from, STEPS[name].to]);
  for (const state of deadEnds(chosen)) possible.push([state, state]);
  return check(toFile({ labels: LABELS, steps: possible, starts: [0], rule: code }));
}

function stepBetween([from, to]) {
  return [...on].find((name) => STEPS[name].from === from && STEPS[name].to === to);
}

function reachable() {
  const seen = new Set([0]);
  for (const state of seen) {
    for (const name of on) if (STEPS[name].from === state) seen.add(STEPS[name].to);
  }
  return seen;
}

function shapeOf(name) {
  const { from, to } = STEPS[name];
  const [a, b] = [boxOf(nodes[from], machine), boxOf(nodes[to], machine)];
  if (name === 'fix' || name === 'cool') {
    const lane = boxOf(buttons[name], machine).x;
    const end = [b.right + 3, b.top + b.height * (name === 'fix' ? 0.66 : 0.34)];
    return { line: cornered([[a.right, a.y], [lane, a.y], [lane, end[1]], [end[0] + 5, end[1]]]), head: arrowhead(end, [-1, 0]) };
  }
  // The three steps down share one straight line, and so do the two steps up.
  const goesDown = to > from;
  const lane = boxOf(buttons[goesDown ? 'close' : 'open'], machine).x;
  const start = [lane, goesDown ? a.bottom : a.top];
  const end = [lane, goesDown ? b.top - 3 : b.bottom + 3];
  return { line: cornered([start, [lane, end[1] + (goesDown ? -5 : 5)]]), head: arrowhead(end, [0, goesDown ? 1 : -1]) };
}

function draw(animate) {
  const { width, height } = machine.getBoundingClientRect();
  wires.setAttribute('viewBox', `0 0 ${width} ${height}`);
  wires.replaceChildren();
  machine.classList.toggle('animate', animate);
  for (const name of Object.keys(STEPS)) addArrow(wires, { ...shapeOf(name), kind: on.has(name) ? 'can' : 'cannot' });
  const drawn = new Map();
  stepsOf(answer).forEach((step, order) => {
    const name = stepBetween(step);
    if (!name || drawn.has(name)) return;
    drawn.set(name, order);
    addArrow(wires, { ...shapeOf(name), kind: answer.holds ? 'shows' : 'breaks', order });
  });
  for (const [name, button] of Object.entries(buttons)) {
    button.classList.toggle('on-path', drawn.has(name));
    button.style.setProperty('--order', drawn.get(name) ?? 0);
  }
  markPath(nodes, answer);
}

async function update() {
  const turn = ++latest;
  for (const [name, button] of Object.entries(buttons)) button.setAttribute('aria-pressed', on.has(name));
  const chosen = new Set(on);
  const { code, words, explain } = RULES[rule];
  root.querySelector('#rule-words').textContent = words;
  root.querySelector('#rule-code').textContent = code;
  const untouched = on.size === AT_FIRST.length && AT_FIRST.every((name) => on.has(name));
  reset.hidden = untouched && rule === 'never';
  if (!on.has('bug') && document.activeElement === fix) reset.focus();
  fix.hidden = !on.has('bug');

  const result = await ask(chosen, code);
  if (turn !== latest) return;
  if (result.error) {
    answerWord.textContent = '';
    why.textContent = result.error;
    return;
  }
  const moves = stepsOf(result).map((step) => STEPS[stepBetween(step)]?.words ?? STAYING[step[0]]);
  const text = await explain(result, moves, chosen);
  if (turn !== latest) return;

  answer = result;
  answerWord.textContent = result.holds ? 'True' : 'False';
  answerWord.classList.toggle('is-true', result.holds);
  why.textContent = text;
  const reached = reachable();
  nodes.forEach((node, state) => node.classList.toggle('unreached', !reached.has(state)));
  const stuck = deadEnds(chosen).filter((state) => reached.has(state));
  note.hidden = !stuck.length;
  note.textContent = stuck
    .map((state) => `Nothing leads on from “${nodes[state].querySelector('.name').textContent}” now, so it stays that way.`)
    .join(' ');
  draw(true);
}

for (const [name, button] of Object.entries(buttons)) {
  button.addEventListener('click', () => {
    if (!on.delete(name)) on.add(name);
    update();
  });
}
fix.addEventListener('click', () => {
  on.delete('bug');
  on.add('fix');
  update();
});
reset.addEventListener('click', () => {
  on = new Set(AT_FIRST);
  rule = 'never';
  root.querySelector('input[value="never"]').checked = true;
  update();
  fix.focus();
});
root.querySelector('.rules').addEventListener('change', (event) => {
  rule = event.target.value;
  update();
});

rule = root.querySelector('.rules input:checked')?.value ?? 'never';
redrawOnResize(machine, () => draw(false));
update();
