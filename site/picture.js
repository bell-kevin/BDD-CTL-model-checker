// Shared drawing: arrows between boxes that are ordinary HTML, so the boxes can
// grow with their text and the arrows are measured afterwards.

const SVG = 'http://www.w3.org/2000/svg';

export function svg(name, attributes = {}) {
  const element = document.createElementNS(SVG, name);
  for (const [key, value] of Object.entries(attributes)) element.setAttribute(key, value);
  return element;
}

/** Where an element sits inside another, as edges and centre. */
export function boxOf(element, inside) {
  const outer = inside.getBoundingClientRect();
  const { left, top, width, height } = element.getBoundingClientRect();
  const x = left - outer.left;
  const y = top - outer.top;
  return { left: x, top: y, right: x + width, bottom: y + height, x: x + width / 2, y: y + height / 2, width, height };
}

/** A line through points, with rounded corners. */
export function cornered(points, radius = 12) {
  const towards = (from, to, distance) => {
    const length = Math.hypot(to[0] - from[0], to[1] - from[1]) || 1;
    const part = Math.min(distance, length / 2) / length;
    return [from[0] + (to[0] - from[0]) * part, from[1] + (to[1] - from[1]) * part];
  };
  let d = `M${points[0]}`;
  for (let i = 1; i < points.length - 1; i++) {
    d += `L${towards(points[i], points[i - 1], radius)}Q${points[i]} ${towards(points[i], points[i + 1], radius)}`;
  }
  return `${d}L${points.at(-1)}`;
}

/** An arrowhead with its point at [x, y], for a line that arrives with this slope. */
export function arrowhead([x, y], [dx, dy], size = 9) {
  const length = Math.hypot(dx, dy) || 1;
  const [ux, uy] = [dx / length, dy / length];
  const back = [x - ux * size, y - uy * size];
  const side = size * 0.62;
  return `M${[x, y]}L${[back[0] - uy * side, back[1] + ux * side]}L${[back[0] + uy * side, back[1] - ux * side]}Z`;
}

/** Adds an arrow: a line and its head, in one group. */
export function addArrow(parent, { line, head, kind, order }) {
  const group = svg('g', { class: `arrow ${kind}` });
  if (order !== undefined) group.style.setProperty('--order', order);
  // A path is drawn from start to end, and counting its length as 1 keeps that simple.
  const length = order === undefined ? {} : { pathLength: 1 };
  group.append(svg('path', { class: 'line', d: line, ...length }), svg('path', { class: 'head', d: head }));
  parent.append(group);
}

/** The steps a path takes, in order, including the one that closes its loop. */
export function stepsOf({ path, loop }) {
  const steps = path.slice(1).map((to, i) => [path[i], to]);
  if (loop >= 0) steps.push([path.at(-1), path[loop]]);
  return steps;
}

/** Marks boxes that a path visits, in the order it reaches them. */
export function markPath(boxes, { path = [], holds }) {
  boxes.forEach((box, state) => {
    const order = path.indexOf(state);
    box.classList.toggle('on-path', order >= 0);
    box.classList.toggle('shows-true', order >= 0 && holds === true);
    box.style.setProperty('--order', Math.max(order, 0));
  });
}

/** Draws again whenever the size of an element changes. */
export function redrawOnResize(element, draw) {
  let width = 0;
  let height = 0;
  new ResizeObserver(() => {
    const box = element.getBoundingClientRect();
    if (Math.abs(box.width - width) < 0.5 && Math.abs(box.height - height) < 0.5) return;
    ({ width, height } = box);
    requestAnimationFrame(draw);
  }).observe(element);
}

// ---------- a picture of any small system ----------

const GAP = 30;

// Puts boxes around a ring. Where the ring is too narrow for them, it bulges into
// two columns and grows downwards until nothing touches.
function placeAround(sizes, width) {
  const count = sizes.length;
  const widest = Math.max(...sizes.map((size) => size.width));
  const across = count === 1 ? 0 : Math.min((width - widest) / 2, 230);
  const touching = (a, b) =>
    Math.abs(a.x - b.x) < (a.width + b.width) / 2 + GAP && Math.abs(a.y - b.y) < (a.height + b.height) / 2 + GAP;

  let spots;
  for (const bulge of [1, 0.6, 0.35, 0.15, 0.03]) {
    for (let down = count === 1 ? 0 : 70; down < 90 + count * 45; down += 8) {
      spots = sizes.map((size, i) => {
        const angle = -Math.PI / 2 + (i * 2 * Math.PI) / count;
        const side = Math.abs(Math.cos(angle)) < 1e-9 ? 0 : Math.cos(angle);
        const x = width / 2 + Math.sign(side) * Math.abs(side) ** bulge * across;
        return { x, y: Math.sin(angle) * down, width: size.width, height: size.height };
      });
      if (!spots.some((a, i) => spots.some((b, j) => j > i && touching(a, b)))) return spots;
    }
  }
  return spots;
}

const inside = (box, [x, y], margin = 3) =>
  Math.abs(x - box.x) < box.width / 2 + margin && Math.abs(y - box.y) < box.height / 2 + margin;

function curve(from, to, bend) {
  const [dx, dy] = [to.x - from.x, to.y - from.y];
  const middle = [(from.x + to.x) / 2 - dy * bend, (from.y + to.y) / 2 + dx * bend];
  const point = (t) => [
    (1 - t) ** 2 * from.x + 2 * t * (1 - t) * middle[0] + t * t * to.x,
    (1 - t) ** 2 * from.y + 2 * t * (1 - t) * middle[1] + t * t * to.y,
  ];
  const points = Array.from({ length: 81 }, (_, i) => point(i / 80)).filter((p) => !inside(from, p) && !inside(to, p, 4));
  if (points.length < 2) return null;
  const end = points.at(-1);
  const before = points.at(-Math.min(8, points.length));
  return { points, line: `M${points.join('L')}`, head: arrowhead(end, [end[0] - before[0], end[1] - before[1]]) };
}

// The straightest curve that stays clear of the other boxes. Steps that go both
// ways between two boxes always bend apart.
function clearCurve(from, to, others, bothWays) {
  const bends = bothWays ? [0.16, 0.3, 0.45] : [0.05, -0.05, 0.16, -0.16, 0.3, -0.3, 0.45, -0.45];
  let best = null;
  let fewest = Infinity;
  for (const bend of bends) {
    const shape = curve(from, to, bend);
    const hits = shape ? shape.points.filter((point) => others.some((box) => inside(box, point, 6))).length : Infinity;
    if (hits < fewest) [best, fewest] = [shape, hits];
    if (!hits) break;
  }
  return best;
}

function selfLoop(box, upwards) {
  const y = upwards ? box.y - box.height / 2 - 3 : box.y + box.height / 2 + 3;
  const way = upwards ? -1 : 1;
  const end = [box.x + 11, y];
  return {
    line: `M${box.x - 11} ${y}C${box.x - 26} ${y + way * 30} ${box.x + 26} ${y + way * 30} ${end}`,
    head: arrowhead(end, [-0.45, -way]),
  };
}

/** Draws a system into an element: boxes in a ring, arrows between them. */
export function drawSystem(root, system, answer, { animate }) {
  const width = root.clientWidth;
  if (!width) return;
  const wires = svg('svg', { class: 'wires', 'aria-hidden': 'true' });
  const boxes = system.labels.map((labels, state) => {
    const box = document.createElement('div');
    box.className = 'state-box';
    box.classList.toggle('starts', system.starts.includes(state));
    const number = document.createElement('b');
    number.textContent = state;
    box.append(number, ` ${labels.join(', ').replaceAll('_', ' ')}`);
    return box;
  });
  root.replaceChildren(wires, ...boxes);
  root.classList.toggle('animate', animate);

  const spots = placeAround(boxes.map((box) => ({ width: box.offsetWidth, height: box.offsetHeight })), width);
  const top = Math.min(...spots.map((spot) => spot.y - spot.height / 2)) - 34;
  const height = Math.max(...spots.map((spot) => spot.y + spot.height / 2)) + 34 - top;
  spots.forEach((spot, i) => {
    spot.y -= top;
    boxes[i].style.left = `${spot.x - spot.width / 2}px`;
    boxes[i].style.top = `${spot.y - spot.height / 2}px`;
  });
  root.style.height = `${height}px`;
  wires.setAttribute('viewBox', `0 0 ${width} ${height}`);

  const has = new Set(system.steps.map(String));
  const arrow = ([from, to]) =>
    from === to
      ? selfLoop(spots[from], spots[from].y <= height / 2)
      : clearCurve(spots[from], spots[to], spots.filter((_, i) => i !== from && i !== to), has.has(String([to, from])));

  for (const step of [...has].map((each) => each.split(',').map(Number))) {
    const shape = arrow(step);
    if (shape) addArrow(wires, { ...shape, kind: 'can' });
  }
  if (!answer?.path) return;
  markPath(boxes, answer);
  const drawn = new Set();
  stepsOf(answer).forEach((step, order) => {
    const shape = arrow(step);
    if (!shape || drawn.has(String(step))) return;
    drawn.add(String(step));
    addArrow(wires, { ...shape, kind: answer.holds ? 'shows' : 'breaks', order });
  });
}
