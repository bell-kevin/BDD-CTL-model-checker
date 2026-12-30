// Asks a worker for answers, and gives up on one that takes too long.
import { readAnswer } from './system.js';

const PATIENCE = 5000;
const TOO_LONG = `Stopped after ${PATIENCE / 1000} seconds. This system is too big to check here.`;

/**
 * Makes a function that checks an input file. Its promise never rejects: the
 * answer has either `holds` or `error`. When a new question comes in while an
 * old one is still being worked on, the old one is dropped.
 */
export function createChecker() {
  let worker = null;
  let current = null; // { input, since, timer, settle }

  function stop() {
    worker?.terminate();
    worker = null;
  }

  function finish(answer) {
    if (!current) return;
    clearTimeout(current.timer);
    const { settle } = current;
    current = null;
    settle(answer);
  }

  function start() {
    const started = new Worker('worker.js', { type: 'module' });
    const broken = () => {
      if (worker !== started) return;
      stop();
      finish({ error: 'The checker could not start in this browser.' });
    };
    started.onerror = broken;
    started.onmessage = ({ data }) => {
      if (worker !== started) return;
      if (data.broken) broken();
      else if (data.id === current?.id) finish(readAnswer(data.result));
    };
    worker = started;
  }

  let ids = 0;
  return (input) => {
    if (current) {
      // An answer usually takes a few milliseconds. One that takes longer would
      // hold up the new question, so its worker goes too.
      if (performance.now() - current.since > 300) stop();
      finish({ error: 'Dropped for a newer question.' });
    }
    return new Promise((settle) => {
      const id = ids++;
      const timer = setTimeout(() => {
        stop();
        finish({ error: TOO_LONG });
      }, PATIENCE);
      current = { id, settle, timer, since: performance.now() };
      if (!worker) start();
      worker.postMessage({ id, input });
    });
  };
}
