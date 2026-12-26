# How It's Built

## The idea

A model checker takes a system, written as states and the steps between them, and a rule in Computation Tree Logic (CTL). It works out which states satisfy the rule, then checks that every starting state is one of them.

Rules about the future, like "sooner or later" and "always", are solved by repetition. The checker starts from a first guess at the set of states and keeps refining it until nothing changes. That settled set is called a fixpoint.

The two Python checkers do the same steps with different kinds of sets:

- **Diagrams:** each state gets a binary number, and a set of states becomes a Binary Decision Diagram over its bits. Regular sets stay small, however many states they hold.
- **Plain sets:** each state is a number in a Python set. Nothing is compressed, and there is very little overhead.

[The benchmarks](benchmarks.md) show when each one does better.

## Files

- `src/bddctl.py`: `TransitionSystem` builds the steps as a diagram with the `dd` library, and `CTLModelChecker` evaluates rules on it. The Lark grammar that reads the rules is here too.
- `src/explicitctl.py`: the same two classes with plain sets. It uses the same rule reader, so both checkers see exactly the same rule.
- `c_src/`: a C11 version of the plain checker with its own rule reader and tests.
- `tests/`: small systems with known answers, run through all three checkers.
- `examples/`: input files for the C version.
- `benchmarks/`: `run_benchmarks.py` times a ring, `dense_graph.py` a system where any state can follow any other, and `variable_order.py` two orders of the state bits.
- `example_usage.py`: runs both Python checkers on two tiny systems and prints every answer.

## A first run

1. Install the packages with `pip install -r requirements.txt`.
2. Run `pytest`. It also builds the C version, so it needs `gcc` and `make`.
3. Run `python example_usage.py` to see both Python checkers agree on eight rules.
