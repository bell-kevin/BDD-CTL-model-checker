// A system is { labels: [['open'], []], steps: [[0, 1], [1, 0]], starts: [0], rule: 'AG open' }.
// These functions turn it into the file that the checker reads, and back.

export const RULE_WORDS = ['AG', 'AF', 'AX', 'EG', 'EF', 'EX', 'A', 'E', 'U', 'AND', 'OR', 'NOT'];

export function toFile({ labels, steps, starts, rule }) {
  const labelled = labels.flatMap((list, state) => (list.length ? [`${state} ${list.length} ${list.join(' ')}`] : []));
  return [
    `states ${labels.length}`,
    `init ${starts.length} ${starts.join(' ')}`.trim(),
    `transitions ${steps.length}`,
    ...steps.map(([from, to]) => `${from} ${to}`),
    `labels ${labelled.length}`,
    ...labelled,
    rule.trim().replace(/\s+/g, ' '),
    '',
  ].join('\n');
}

/** Reads a file that the checker accepts. Returns null when it doesn't look like one. */
export function fromFile(text) {
  const words = text.split(/\s+/).filter(Boolean);
  let at = 0;
  const word = (expected) => words[at++] === expected;
  const number = (smallest, limit) => {
    const value = Number(words[at++]);
    if (!Number.isInteger(value) || value < smallest || value >= limit) throw new RangeError();
    return value;
  };
  try {
    if (!word('states')) return null;
    const count = number(1, 1e6);
    if (!word('init')) return null;
    const starts = Array.from({ length: number(1, 1e6) }, () => number(0, count));
    if (!word('transitions')) return null;
    const steps = Array.from({ length: number(0, 1e6) }, () => [number(0, count), number(0, count)]);
    if (!word('labels')) return null;
    const labels = Array.from({ length: count }, () => []);
    for (let left = number(0, 1e6); left > 0; left--) {
      const state = number(0, count);
      labels[state] = Array.from({ length: number(0, 1e6) }, () => words[at++]);
    }
    return { labels, steps, starts, rule: words.slice(at).join(' ') };
  } catch (error) {
    if (error instanceof RangeError) return null;
    throw error;
  }
}

/** Turns what the checker printed into { holds, path, loop, rest } or { error }. */
export function readAnswer({ out, err }) {
  const [answer, pathLine = '', restLine = ''] = out.split('\n');
  if (answer !== 'true' && answer !== 'false') return { error: err || 'The checker gave no answer' };

  const result = { holds: answer === 'true', path: [], loop: -1, rest: null };
  const path = pathLine.match(/^path:((?: \d+)+)(?:, then back to (\d+) forever)?$/);
  if (path) {
    result.path = path[1].trim().split(' ').map(Number);
    if (path[2]) result.loop = result.path.lastIndexOf(Number(path[2]));
  }
  const rest = restLine.match(/^in (state|each state from) (\d+)(?: on)?: (.*) is (true|false)$/);
  if (rest) {
    result.rest = { state: Number(rest[2]), onwards: rest[1] !== 'state', rule: rest[3], holds: rest[4] === 'true' };
  }
  return result;
}

/** Things worth pointing out in a system that the checker reads without complaint. */
export function advice({ labels, steps, rule }) {
  const notes = [];
  const moving = new Set(steps.map(([from]) => from));
  const stuck = labels.map((_, state) => state).filter((state) => !moving.has(state));
  if (stuck.length) {
    const which = stuck.length === 1 ? `State ${stuck[0]} has` : `States ${stuck.slice(0, 6).join(', ')}${stuck.length > 6 ? ' and more' : ''} have`;
    notes.push(`${which} no next step. CTL assumes that paths never end, so add one, even if it only leads back to itself.`);
  }
  const known = new Set(labels.flat());
  const names = [...new Set(rule.match(/\w+/g) ?? [])].filter((name) => !RULE_WORDS.includes(name) && !known.has(name));
  const small = names.filter((name) => RULE_WORDS.includes(name.toUpperCase()));
  if (small.length) notes.push(`Rule words are in capitals: ${small.map((name) => name.toUpperCase()).join(', ')}.`);
  for (const name of names.filter((each) => !small.includes(each))) {
    notes.push(`No state has the label ${name}, so it counts as false everywhere.`);
  }
  return notes;
}
