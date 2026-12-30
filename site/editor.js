// "Check your own": states as cards, a rule, and the same thing as a file.
import { createChecker } from './checker.js';
import { examples } from './examples.js';
import { drawSystem, redrawOnResize } from './picture.js';
import { RULE_WORDS, advice, fromFile, toFile } from './system.js';

const MOST_CARDS = 12;
const LONGEST_PASTE = 40000; // a text box that holds more slows the whole page down

const check = createChecker();
const root = document.querySelector('#own');
const find = (selector) => root.querySelector(selector);
const choices = find('.choices');
const ruleBox = find('#rule');
const inWords = find('.in-words');
const words = find('.words');
const cards = find('.cards');
const addState = find('#add-state');
const tooMany = find('.too-many');
const picture = find('.picture');
const answerWord = find('.answer');
const why = find('.why');
const chain = find('.chain');
const notes = find('.notes');
const file = find('#file');
const copy = find('#copy');

let system;
let answer = null;
let raw = null; // what is in the file box while it can't be read as cards
let latest = 0;
let timer;

const copyOf = (value) => JSON.parse(JSON.stringify(value));
const make = (tag, properties = {}, ...children) => {
  const element = Object.assign(document.createElement(tag), properties);
  element.append(...children);
  return element;
};
const nameOf = (state) => `${state} ${system.labels[state].join(', ').replaceAll('_', ' ')}`.trim();

// ---------- checking ----------

function whatIsMissing() {
  if (raw !== null) return null;
  if (!system.starts.length) return 'Pick at least one state to start in.';
  if (!system.rule.trim()) return 'Write a rule to check.';
  return null;
}

function showAnswer(result) {
  answer = result.error ? null : result;
  answerWord.textContent = result.error ? 'Can’t check this yet' : result.holds ? 'True' : 'False';
  answerWord.classList.toggle('is-true', result.holds === true);
  answerWord.classList.toggle('is-error', Boolean(result.error));
  chain.replaceChildren();
  chain.hidden = !result.path?.length;

  if (result.error) {
    why.textContent = result.error.replace('Parse error: ', '').replace(/([^.!?])$/, '$1.');
  } else if (!result.path.length) {
    why.textContent = 'No single path shows this, because the answer is about every path. The checker covered them all.';
  } else if (result.path.length === 1 && result.loop < 0) {
    why.textContent = `State ${result.path[0]} settles it: that’s where it starts.`;
    chain.hidden = true;
  } else {
    why.textContent = result.holds ? 'This path shows it:' : 'This path breaks it:';
    const long = result.path.length > 30;
    const shown = long ? result.path.slice(0, 20) : result.path;
    chain.append(...shown.map((state) => make('li', { textContent: nameOf(state) })));
    if (long) chain.append(make('li', { textContent: `${result.path.length - 25} more` }), ...result.path.slice(-5).map((state) => make('li', { textContent: nameOf(state) })));
    if (result.loop >= 0) chain.append(make('li', { className: 'again', textContent: `back to ${result.path[result.loop]}, forever` }));
  }

  const remarks = raw === null ? advice(system) : [];
  if (result.rest && result.path.length) {
    const { state, onwards, rule, holds } = result.rest;
    remarks.unshift(`${onwards ? `In each state from ${state} on` : `In state ${state}`}, ${rule} is ${holds}.`);
  }
  notes.replaceChildren(...remarks.map((text) => make('li', { textContent: text })));
  notes.hidden = !remarks.length;
}

async function checkNow() {
  const turn = ++latest;
  const missing = whatIsMissing();
  const result = missing ? { error: missing } : await check(raw ?? toFile(system));
  if (turn !== latest) return;
  showAnswer(result);
  drawPicture(true);
}

function changed({ fromFileBox = false } = {}) {
  if (!fromFileBox) {
    raw = null;
    file.value = toFile(system);
  }
  answer = null;
  clearTimeout(timer);
  timer = setTimeout(checkNow, 200);
}

function drawPicture(animate) {
  const small = raw === null && system.labels.length <= MOST_CARDS;
  picture.hidden = !small;
  if (small) drawSystem(picture, system, answer, { animate });
}

// ---------- the cards ----------

const cleaned = (text) =>
  text
    .split(/[\s,]+/)
    .map((label) => label.replace(/\W+/g, '_').slice(0, 63))
    .filter((label) => label && !RULE_WORDS.includes(label));

function showNames() {
  for (const chip of cards.querySelectorAll('.next span')) chip.textContent = nameOf(Number(chip.dataset.state));
  const labels = [...new Set(system.labels.flat())].slice(0, 24);
  words.replaceChildren(
    ...[...labels, 'AG', 'AF', 'EG', 'EF', 'AX', 'EX', 'A[ U ]', 'E[ U ]', 'NOT', 'AND', 'OR', '(', ')'].map((word) =>
      make('button', { type: 'button', textContent: word, value: word, className: labels.includes(word) ? 'label' : '' })),
  );
}

function card(state) {
  const labels = make('input', {
    type: 'text', value: system.labels[state].join(' '), autocomplete: 'off', spellcheck: false, id: `labels-${state}`,
  });
  labels.setAttribute('autocapitalize', 'none');
  labels.addEventListener('input', () => {
    system.labels[state] = [...new Set(cleaned(labels.value))];
    showNames();
    edited();
  });
  labels.addEventListener('change', () => { labels.value = system.labels[state].join(' '); });

  const starts = make('input', { type: 'checkbox', checked: system.starts.includes(state) });
  starts.addEventListener('change', () => {
    system.starts = system.starts.filter((each) => each !== state);
    if (starts.checked) system.starts = [...system.starts, state].sort((a, b) => a - b);
    edited();
  });

  const next = system.labels.map((_, to) => {
    const goes = make('input', { type: 'checkbox', checked: system.steps.some(([a, b]) => a === state && b === to) });
    goes.addEventListener('change', () => {
      system.steps = system.steps.filter(([a, b]) => a !== state || b !== to);
      if (goes.checked) system.steps = [...system.steps, [state, to]].sort((x, y) => x[0] - y[0] || x[1] - y[1]);
      edited();
    });
    const name = make('span', { textContent: nameOf(to) });
    name.dataset.state = to;
    return make('label', {}, goes, name);
  });

  const remove = make('button', { type: 'button', className: 'quiet', textContent: 'Remove' });
  remove.setAttribute('aria-label', `Remove state ${state}`);
  remove.disabled = system.labels.length === 1;
  remove.addEventListener('click', () => {
    const renumber = (each) => (each > state ? each - 1 : each);
    system.labels.splice(state, 1);
    system.steps = system.steps.filter((step) => !step.includes(state)).map((step) => step.map(renumber));
    system.starts = system.starts.filter((each) => each !== state).map(renumber);
    showCards();
    edited();
    addState.focus();
  });

  return make('fieldset', {},
    make('legend', { textContent: `State ${state}` }),
    make('label', { className: 'field' }, 'Labels: what’s true here', labels),
    make('label', { className: 'tick' }, starts, make('span', { textContent: 'Can start here' })),
    make('div', { className: 'next', role: 'group', ariaLabel: `What can follow state ${state}` }, make('p', { textContent: 'What can come next' }), ...next),
    remove,
  );
}

function showCards() {
  const fits = system.labels.length <= MOST_CARDS;
  cards.replaceChildren(...(fits ? system.labels.map((_, state) => card(state)) : []));
  addState.hidden = !fits;
  addState.disabled = system.labels.length >= MOST_CARDS;
  tooMany.hidden = fits;
  showNames();
}

function edited() {
  inWords.hidden = true;
  for (const choice of choices.querySelectorAll('input')) choice.checked = false;
  changed();
}

addState.addEventListener('click', () => {
  system.labels.push([]);
  showCards();
  edited();
  find(`#labels-${system.labels.length - 1}`).focus();
});

// ---------- the rule ----------

ruleBox.addEventListener('input', () => {
  system.rule = ruleBox.value;
  edited();
});
words.addEventListener('click', ({ target }) => {
  if (!target.value) return;
  const { selectionStart: from, selectionEnd: to, value } = ruleBox;
  const before = value.slice(0, from).trimEnd();
  const after = value.slice(to).trimStart();
  const tight = !before || before.endsWith('(') || before.endsWith('[') || target.value === ')';
  const start = before + (tight ? '' : ' ') + target.value.replace(' U ]', '');
  const rest = target.value.endsWith(' U ]') ? ' U ]' : '';
  const spaced = after && !/^[)\]]/.test(after) && target.value !== '(' && !rest ? ' ' : '';
  ruleBox.value = start + (rest || spaced) + after;
  const cursor = start.length + (rest ? 0 : spaced.length);
  ruleBox.setSelectionRange(cursor, cursor);
  system.rule = ruleBox.value;
  edited();
});

// ---------- the file ----------

file.addEventListener('input', () => {
  const read = fromFile(file.value);
  if (read) {
    raw = null;
    system = read;
    ruleBox.value = system.rule;
    showCards();
    inWords.hidden = true;
  } else {
    raw = file.value;
  }
  changed({ fromFileBox: true });
});
file.addEventListener('paste', (event) => {
  if ((event.clipboardData?.getData('text/plain').length ?? 0) <= LONGEST_PASTE) return;
  event.preventDefault();
  showAnswer({ error: 'That file is too big for this page. The command line version can check it.' });
});
copy.addEventListener('click', async () => {
  try {
    await navigator.clipboard.writeText(file.value);
    copy.textContent = 'Copied';
  } catch {
    file.select();
    copy.textContent = 'Selected, now copy it';
  }
  setTimeout(() => { copy.textContent = 'Copy the file'; }, 2500);
});

// ---------- examples ----------

function load({ system: example, words: meaning }) {
  system = copyOf(example);
  ruleBox.value = system.rule;
  inWords.hidden = false;
  inWords.textContent = `In words: ${meaning}`;
  showCards();
  changed();
}

choices.append(...examples.map((example, i) => {
  const input = make('input', { type: 'radio', name: 'example', value: i, autocomplete: 'off' });
  return make('label', {}, input, make('span', { textContent: example.name }));
}));
choices.addEventListener('change', ({ target }) => load(examples[target.value]));

const first = examples.findIndex(({ name }) => name === 'Snack machine');
choices.querySelectorAll('input')[first].checked = true;
load(examples[first]);
redrawOnResize(picture.parentElement, () => drawPicture(false));
