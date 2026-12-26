"""Compare both checkers on a system where any state can follow any other.

A decision diagram stores that relation as a single node, however many
transitions there are, so this is a workload that suits the BDD checker.
"""

from __future__ import annotations

import os
import sys
import time

# Allow running the script directly from the repository root
sys.path.append(os.path.join(os.path.dirname(__file__), ".."))

from src.bddctl import TransitionSystem, CTLModelChecker
from src.explicitctl import ExplicitTransitionSystem, ExplicitCTLModelChecker


def build_dense(n: int):
    transitions = [(u, v) for u in range(n) for v in range(n)]
    labeling = {n - 1: {"p"}}
    return transitions, labeling


def fastest(func, repeats: int):
    """Return the result of ``func`` and its fastest time in milliseconds."""
    best = float("inf")
    for _ in range(repeats):
        start = time.perf_counter()
        result = func()
        best = min(best, time.perf_counter() - start)
    return result, best * 1000.0


def main() -> None:
    formula = "AF p"
    for n in [64, 128, 256]:
        transitions, labeling = build_dense(n)

        ts_bdd, build_bdd = fastest(lambda: TransitionSystem(n, transitions, labeling, {0}), 1)
        ts_exp, build_exp = fastest(lambda: ExplicitTransitionSystem(n, transitions, labeling, {0}), 1)
        nodes = ts_bdd.T.dag_size

        res_bdd, check_bdd = fastest(lambda: CTLModelChecker(ts_bdd).satisfies(formula), 20)
        res_exp, check_exp = fastest(lambda: ExplicitCTLModelChecker(ts_exp).satisfies(formula), 20)

        print(f"n={n} transitions: {len(transitions)} diagram nodes: {nodes}")
        print(f"n={n} BDD result: {res_bdd} build: {build_bdd:.1f}ms check: {check_bdd:.2f}ms")
        print(f"n={n} Explicit result: {res_exp} build: {build_exp:.1f}ms check: {check_exp:.2f}ms")
        print()


if __name__ == "__main__":
    main()
