// Systems to start from in the "Check your own" part. `words` says the rule in
// plain English, and `holds` is the answer that the tests expect.
export const examples = [
  {
    name: 'Microwave',
    words: 'It never heats with the door open.',
    holds: false,
    system: {
      labels: [['open'], ['closed'], ['closed', 'heating'], ['open', 'heating']],
      steps: [[0, 1], [1, 0], [1, 2], [2, 1], [2, 3], [3, 0]],
      starts: [0],
      rule: 'AG NOT (open AND heating)',
    },
  },
  {
    name: 'Traffic lights',
    words: 'North and east never have a green light at the same time.',
    holds: true,
    system: {
      labels: [['north_green', 'east_red'], ['north_yellow', 'east_red'], ['north_red', 'east_green'], ['north_red', 'east_yellow']],
      steps: [[0, 1], [1, 2], [2, 3], [3, 0]],
      starts: [0],
      rule: 'AG NOT (north_green AND east_green)',
    },
  },
  {
    name: 'Snack machine',
    words: 'Whoever pays gets a snack, sooner or later.',
    holds: false,
    system: {
      labels: [['ready'], ['paid'], ['snack'], ['paid', 'jammed']],
      steps: [[0, 1], [1, 2], [2, 0], [1, 3], [3, 3]],
      starts: [0],
      rule: 'AG (NOT paid OR AF snack)',
    },
  },
  {
    name: 'Two programs, two files',
    words: 'It can always get back to both files being free.',
    holds: false,
    system: {
      labels: [['free'], ['a_has_one'], ['b_has_one'], ['a_has_one', 'b_has_one'], ['a_has_both'], ['b_has_both']],
      steps: [[0, 1], [0, 2], [1, 3], [1, 4], [2, 3], [2, 5], [3, 3], [4, 0], [5, 0]],
      starts: [0],
      rule: 'AG EF free',
    },
  },
  {
    name: 'A safe',
    words: 'The safe never opens before someone enters the right code.',
    holds: false,
    system: {
      labels: [['shut'], ['shut', 'wrong_code'], ['shut', 'right_code'], ['open'], ['shut', 'battery_out']],
      steps: [[0, 1], [1, 0], [0, 2], [2, 3], [3, 0], [0, 4], [4, 3]],
      starts: [0],
      rule: 'NOT E[NOT right_code U open]',
    },
  },
];
