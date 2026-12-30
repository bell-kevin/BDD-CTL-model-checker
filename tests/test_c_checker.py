import random
import re
import subprocess
from pathlib import Path
import pytest

from src.explicitctl import ExplicitTransitionSystem, ExplicitCTLModelChecker, parse_ctl

REPO_ROOT = Path(__file__).resolve().parents[1]
BINARY_PATH = REPO_ROOT / "c_src" / "ctl_checker"


def generate_input(tmp_path, num_states, init_states, transitions, labels, formula):
    lines = [f"states {num_states}"]
    init_line = " ".join(str(s) for s in init_states)
    lines.append(f"init {len(init_states)} {init_line}")
    lines.append(f"transitions {len(transitions)}")
    for u, v in transitions:
        lines.append(f"{u} {v}")
    lines.append(f"labels {len(labels)}")
    for state, props in labels.items():
        props_line = " ".join(sorted(props))
        lines.append(f"{state} {len(props)} {props_line}")
    lines.append(formula)
    content = "\n".join(lines) + "\n"
    path = tmp_path / "input.txt"
    path.write_text(content)
    return path


@pytest.fixture(scope="session", autouse=True)
def build_c_binary():
    result = subprocess.run(["make", "-C", str(REPO_ROOT / "c_src")], capture_output=True, text=True)
    if result.returncode != 0:
        raise RuntimeError(f"Failed to build C binary: {result.stderr}")


def run_checker(input_path):
    completed = subprocess.run([str(BINARY_PATH), str(input_path)], capture_output=True, text=True)
    return completed.returncode, completed.stdout.strip()


def test_ef_p(tmp_path):
    transitions = [(0, 1), (1, 1)]
    labels = {0: {"q"}, 1: {"p"}}
    input_path = generate_input(tmp_path, 2, [0], transitions, labels, "EF p")
    code, output = run_checker(input_path)
    assert code == 0
    assert output == "true"


def test_ag_p_false(tmp_path):
    transitions = [(0, 1), (1, 1)]
    labels = {0: {"q"}, 1: {"p"}}
    input_path = generate_input(tmp_path, 2, [0], transitions, labels, "AG p")
    code, output = run_checker(input_path)
    assert code != 0
    assert output == "false"


def test_af_p_true(tmp_path):
    transitions = [(0, 1), (1, 1)]
    labels = {0: {"q"}, 1: {"p"}}
    input_path = generate_input(tmp_path, 2, [0], transitions, labels, "AF p")
    code, output = run_checker(input_path)
    assert code == 0
    assert output == "true"


def test_eg_q_false(tmp_path):
    transitions = [(0, 1), (1, 1)]
    labels = {0: {"q"}, 1: {"p"}}
    input_path = generate_input(tmp_path, 2, [0], transitions, labels, "EG q")
    code, output = run_checker(input_path)
    assert code != 0
    assert output == "false"


def test_eu_q_until_p_true(tmp_path):
    transitions = [(0, 1), (1, 1), (1, 2), (2, 2)]
    labels = {0: {"q"}, 1: {"q"}, 2: {"p"}}
    input_path = generate_input(tmp_path, 3, [0], transitions, labels, "E[q U p]")
    code, output = run_checker(input_path)
    assert code == 0
    assert output == "true"


def test_au_q_until_p_false(tmp_path):
    transitions = [(0, 1), (1, 1), (1, 2), (2, 2)]
    labels = {0: {"q"}, 1: {"q"}, 2: {"p"}}
    input_path = generate_input(tmp_path, 3, [0], transitions, labels, "A[q U p]")
    code, output = run_checker(input_path)
    assert code != 0
    assert output == "false"


def test_ex_p_true(tmp_path):
    transitions = [(0, 1), (1, 1)]
    labels = {0: {"q"}, 1: {"p"}}
    input_path = generate_input(tmp_path, 2, [0], transitions, labels, "EX p")
    code, output = run_checker(input_path)
    assert code == 0
    assert output == "true"


def test_ax_q_false(tmp_path):
    transitions = [(0, 1), (1, 1)]
    labels = {0: {"q"}, 1: {"p"}}
    input_path = generate_input(tmp_path, 2, [0], transitions, labels, "AX q")
    code, output = run_checker(input_path)
    assert code != 0
    assert output == "false"


# ------ the path that shows why ------


def run_with_path(content):
    completed = subprocess.run([str(BINARY_PATH), "--path", "-"], input=content, capture_output=True, text=True)
    return completed.stdout.splitlines()


def test_path_through_the_microwave_bug():
    content = (REPO_ROOT / "examples" / "microwave-bug.txt").read_text()
    assert run_with_path(content) == ["false", "path: 0 1 2 3"]


def test_no_path_through_the_fixed_microwave():
    content = (REPO_ROOT / "examples" / "microwave.txt").read_text()
    assert run_with_path(content) == ["true", "path: none, this answer is about every path"]


def test_path_into_a_loop():
    content = (REPO_ROOT / "examples" / "microwave.txt").read_text()
    content = content.replace("AG NOT (open AND heating)", "AF heating")
    assert run_with_path(content) == ["false", "path: 0 1, then back to 0 forever"]


def test_path_says_what_it_cannot_show():
    content = "states 2\ninit 1 0\ntransitions 3\n0 0\n0 1\n1 1\nlabels 1\n0 1 home\nAG EF home\n"
    assert run_with_path(content) == ["false", "path: 0 1", "in state 1: EF home is false"]


def random_rule(rng, depth):
    kind = rng.random()
    if depth == 0 or kind < 0.15:
        return rng.choice("pqr")
    if kind < 0.27:
        return f"NOT {random_rule(rng, depth - 1)}"
    if kind < 0.53:
        return f"({random_rule(rng, depth - 1)} {rng.choice(['AND', 'OR'])} {random_rule(rng, depth - 1)})"
    if kind < 0.87:
        return f"{rng.choice(['EX', 'AX', 'EF', 'AF', 'EG', 'AG'])} {random_rule(rng, depth - 1)}"
    return f"{rng.choice('EA')}[{random_rule(rng, depth - 1)} U {random_rule(rng, depth - 1)}]"


@pytest.mark.parametrize("seed", range(300))
def test_random_systems_match_the_python_checker(tmp_path, seed):
    rng = random.Random(seed)
    n = rng.randint(1, 7)
    transitions = [(u, v) for u in range(n) for v in rng.sample(range(n), rng.randint(1, min(n, 3)))]
    labels = {s: {p for p in "pqr" if rng.random() < 0.45} for s in range(n)}
    init = rng.sample(range(n), rng.randint(1, min(n, 2)))
    rule = random_rule(rng, 3)

    checker = ExplicitCTLModelChecker(ExplicitTransitionSystem(n, transitions, labels, set(init)))
    expected = checker.satisfies(rule)
    content = generate_input(tmp_path, n, init, transitions, labels, rule).read_text()
    answer, path_line, *rest = run_with_path(content)
    assert answer == str(expected).lower()

    match = re.fullmatch(r"path:((?: \d+)+)(?:, then back to (\d+) forever)?", path_line)
    if not match:
        assert path_line == "path: none, this answer is about every path"
        return
    path = [int(s) for s in match[1].split()]
    steps = list(zip(path, path[1:]))
    if match[2]:
        steps.append((path[-1], int(match[2])))
    assert path[0] in init
    assert set(steps) <= set(transitions)

    if rest:
        claim = re.fullmatch(r"in (?:each )?state (?:from )?(\d+)(?: on)?: (.*) is (true|false)", rest[0])
        assert (int(claim[1]) in checker.eval(parse_ctl(claim[2]))) == (claim[3] == "true")
        return
    # With nothing left to say, the path alone gives the same answer as the whole system.
    last = len(path) - 1
    back = last - path[::-1].index(int(match[2])) if match[2] else last
    alone = ExplicitTransitionSystem(
        len(path),
        [(i, i + 1) for i in range(last)] + [(last, back)],
        {i: labels[s] for i, s in enumerate(path)},
        {0},
    )
    assert ExplicitCTLModelChecker(alone).satisfies(rule) == expected


# ------ input that can't be read ------

GOOD = {"states": "states 2", "init": "init 1 0", "steps": "transitions 2\n0 1\n1 1", "labels": "labels 1\n1 1 p", "rule": "EF p"}


@pytest.mark.parametrize(
    "change, message",
    [
        ({"states": "states 0"}, "at least 1 state"),
        ({"init": "init 0"}, "at least 1 starting state"),
        ({"init": "init 1 5"}, "There is no state 5 (in init). States go from 0 to 1"),
        ({"steps": "transitions 1\n0 9"}, "There is no state 9 (in transitions)"),
        ({"steps": "transitions 1\n-1 0"}, "There is no state -1 (in transitions)"),
        ({"steps": "transitions 3\n0 1\n1 1"}, "Expected 3 transitions, found 2"),
        ({"labels": "labels 1\n7 1 p"}, "There is no state 7 (in labels)"),
        ({"labels": "labels 2\n1 1 p\n1 1 q"}, "State 1 has more than one label line"),
        ({"labels": "labels 1\n1 1 " + "x" * 80}, "at most 63 characters"),
        ({"labels": "labels 1\n1 1 p q"}, "Unexpected text after the labels"),
        ({"rule": "p" * 80}, "at most 63 characters"),
        ({"rule": "NOT " * 200 + "p"}, "at most 510 characters"),
        ({"rule": ""}, "ends too early"),
        ({"rule": "AG (p"}, "Expected ')'"),
        ({"rule": "p AND OR p"}, "Unexpected 'OR'"),
        ({"rule": "p p"}, "Unexpected 'p' after the end"),
        ({"rule": "p → p"}, "Unexpected character in formula: →"),
    ],
)
def test_bad_input_is_explained(change, message):
    content = "\n".join({**GOOD, **change}.values()) + "\n"
    completed = subprocess.run([str(BINARY_PATH), "-"], input=content, capture_output=True, text=True)
    assert completed.returncode == 1
    assert completed.stdout == ""
    assert message in completed.stderr
