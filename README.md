<a name="readme-top"></a>

# Every Path

A model checker for Computation Tree Logic (CTL). It checks every path a system can take and tells you whether a rule always holds.

**[Try it in your browser](https://bell-kevin.github.io/every-path/)**

Testing tries some of the ways a system can behave. A model checker covers all of them. You describe the system as a list of states and the steps between them, write a rule such as "it never heats with the door open", and get back true or false. When the rule breaks, you can see a path that breaks it.

![Four states of a microwave: door open, door closed, heating, and heating with the door open. One arrow, opening the door while it heats, breaks the rule, so the answer is false](docs/images/microwave.svg)

Try that microwave with the C version, which needs only a C compiler and `make`:

```bash
make -C c_src
./c_src/ctl_checker --path examples/microwave-bug.txt
./c_src/ctl_checker examples/microwave.txt
```

The first file has the bug. It prints `false` and the path that leads there: close the door, start, open the door.

```
false
path: 0 1 2 3
```

In the second, opening the door stops the heat, and it prints `true`.

## Table of Contents
- [What's Inside](#whats-inside)
- [The Website](#the-website)
- [Writing Rules](#writing-rules)
- [Install](#install)
- [Running Tests](#running-tests)
- [Example Usage](#example-usage)
- [C Implementation](#c-implementation)
- [Benchmarks](#benchmarks)
- [Limits](#limits)
- [Documentation](#documentation)
- [License](#license)

## What's Inside

Three checkers read the same rules and work in different ways:

- **BDD checker** (`src/bddctl.py`): stores whole sets of states as Binary Decision Diagrams (BDDs), a compact form that can describe many states at once.
- **Plain checker** (`src/explicitctl.py`): keeps the states in ordinary Python sets, for comparison.
- **C checker** (`c_src/`): also goes state by state, and needs no libraries. It can show the path behind its answer.

## The Website

[bell-kevin.github.io/every-path](https://bell-kevin.github.io/every-path/) runs the C checker in your browser. Change the microwave and watch the answer change, or write your own states, steps and rule. Nothing you type leaves your device.

The page lives in `site/`. To open it on your own computer, build the checker as WebAssembly first. On Ubuntu:

```bash
sudo apt install clang lld wasi-libc libclang-rt-18-dev-wasm32
make -C c_src wasm
python3 -m http.server --directory site
```

Then open http://localhost:8000. Every change to `main` is tested and published by [a GitHub workflow](.github/workflows/site.yml).

## Writing Rules

Rules are written in Computation Tree Logic (CTL). Here `p` and `q` are labels you give to states:

| Rule | Meaning |
| --- | --- |
| `AG p` | `p` is always true, on every path |
| `EF p` | `p` can become true |
| `AF p` | `p` becomes true sooner or later, on every path |
| `EG p` | some path keeps `p` true forever |
| `AX p` | `p` is true after any next step |
| `EX p` | `p` can be true after the next step |
| `A[p U q]` | on every path, `p` holds until `q` does |
| `E[p U q]` | on some path, `p` holds until `q` does |

Combine them with `AND`, `OR`, `NOT` and parentheses. The microwave's rule is `AG NOT (open AND heating)`.

## Install

The project requires **Python 3.10+**. Source code lives in `src/`, and unit
tests are in `tests/`.

```bash
git clone https://github.com/bell-kevin/every-path.git
cd every-path
python3 -m venv venv
source venv/bin/activate  # On Windows: .\venv\Scripts\activate
pip install -r requirements.txt
```

## Running Tests

Execute the test suite from the repository root:

```bash
pytest
```

The C version has tests of its own: `make -C c_src test`.

With Node.js 22, you can also hold the website's checker against the command line version:

```bash
make -C c_src all wasm
node --test tests/site.test.mjs
```

## Example Usage

A minimal demonstration is provided in `example_usage.py`:

```bash
python example_usage.py
```

The script prints a label and result for each CTL formula, e.g.:

```
BDD EF p: True
BDD AG p: False
...
Explicit A[q U p]: False
```

## C Implementation

A standalone C11 port of the explicit CTL model checker lives in `c_src/`.
Build the CLI binary with `make` and provide a text file describing the
transition system and formula:

```bash
make -C c_src
./c_src/ctl_checker path/to/input.txt
```

The input format is line-oriented:

```
states <num_states>
init <k> <s0> ... <sk-1>
transitions <m>
u0 v0
...
u(m-1) v(m-1)
labels <l>
state count label0 ... label(count-1)
...
<formula>
```

[`examples/microwave.txt`](examples/microwave.txt) is a complete input. The program prints `true` when all initial states satisfy the formula and
exits with a zero status code; otherwise it prints `false` and exits non-zero. Use `-` as the file to read from standard input.

Add `--path` to see why. If the rule is false, you get a path that breaks it. If it's true because of a single path, as with `EF p`, you get that path.

Some paths end in a loop. With the rule `AF heating`, the microwave gives this, because you can open and close the door forever:

```
false
path: 0 1, then back to 0 forever
```

When one path can't show the whole answer, the checker says what's left. In [`examples/two-programs.txt`](examples/two-programs.txt), two programs each hold a file that the other one needs:

```
false
path: 0 1 3
in state 3: EF free is false
```

An answer such as `AG p` being true is about every path at once, so there's none to show.

## Benchmarks

Which checker is faster depends on the system:

| System | BDD checker | Plain checker |
| --- | ---: | ---: |
| Ring of 1,000 states | 48.1 s | 2.9 s |
| 256 states, any can follow any | 0.20 ms | 1.16 ms |

In a ring, each state leads to just one other. The check needs hundreds of rounds, and the diagram ends up with more nodes than the ring has steps, so plain sets win easily.

When any state can follow any other, all 65,536 steps fit in a diagram with a single node, and the check is almost six times as fast. Building that diagram costs far more than the check saves, though: 7.1 seconds, against 8 milliseconds for the plain sets.

Run the comparisons from the repository root:

```bash
python benchmarks/run_benchmarks.py
python benchmarks/dense_graph.py
python benchmarks/variable_order.py
```

The full results are in [docs/benchmarks.md](docs/benchmarks.md).

## Limits

- Only the C checker shows a path. The Python checkers answer true or false.
- You list every state and step yourself, and the BDD checker adds them to its diagram one at a time. That is slow for large systems.
- Give every state at least one next step, even if it only leads back to itself. CTL assumes that paths never end.

## Documentation

- [How it's built](docs/design.md)
- [Slides from August 2025](docs/slides.pdf)

This began as a graduate project in formal system design at Weber State University.

## License

Copyright (C) 2025 Kevin Bell.

This program is free software: you can redistribute it and/or modify it under the terms of the [GNU Affero General Public License](LICENSE) as published by the Free Software Foundation, either version 3 of the License, or (at your option) any later version.

<p align="right"><a href="#readme-top">back to top</a></p>

