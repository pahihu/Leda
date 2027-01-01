#!/usr/bin/env python3
"""Check the CLP examples with either lc or Test/native-run.sh."""
import argparse
import collections
import subprocess
from pathlib import Path

CASES = {
    "ch1-basics": "assign if_then_else min_max var_scope zip fib_explicit_iteration gen_first_100 edge_two_steps rect_test_rect",
    "ch1-structures": "array_new array_list_concat list_even_comprehension map_lookup matrix_index transpose matrix_multi qsort",
    "ch1-unification": "unification_integer_rollback unification_compound unification_arity unification_list",
    "ch2-coins-grid": "coins_grid_small",
    "ch2-diet": "diet_and_diet2",
    "ch2-minesweeper": "minesweeper",
    "ch2-queens": "nqueens1_pairwise nqueens2_global nqueens3_boolean",
    "ch2-send-more-money": "send_more_money_solution send_more_money_unique",
    "ch2-sudoku": "sudoku",
    "ch3-agatha": "who_killed_agatha",
    "ch3-furniture": "furniture_small",
    "ch3-global": "alldifferent_except_0 global_contiguity magic_sequence_small",
    "ch3-knight-tour": "knight_tour",
    "ch3-langford": "langford langford2_symmetry",
    "ch3-magic-square": "magic_square_small",
    "ch3-nurses": "nurse_rostering_small nurse_rostering2_small",
    "ch4-dynamic": "edit egg knapsack_reconstructed knapsack_and_knapsack2 lis_small route",
    "ch4-graphs": "edge_tabled_closure sp1_and_sp2 table_mode_explicit_max",
    "ch4-hanoi": "hanoi",
    "ch5-river": "missionaries_and_cannibals",
    "ch6-blocks": "blocks_world",
    "ch6-deadfish": "deadfish",
    "ch7-tsp": "tsp_cp",
}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--timeout", type=int, default=300,
                        help="seconds per program, including native compilation")
    parser.add_argument("command", nargs=argparse.REMAINDER,
                        help="compiler/runner and its arguments, following --")
    args = parser.parse_args()
    command = args.command
    if command[:1] == ["--"]:
        command = command[1:]
    if not command:
        parser.error("specify a compiler or runner")
    folder = Path(__file__).resolve().parent
    failed = []
    total = 0
    for name, labels in CASES.items():
        expected = collections.Counter(labels.split())
        total += sum(expected.values())
        print(name, flush=True)
        try:
            result = subprocess.run(
                command + ["-I" + str(folder), "--clp", "-s", "10000", "-m", "100000",
                           str(folder / (name + ".led"))],
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                text=True, errors="replace", timeout=args.timeout,
            )
        except subprocess.TimeoutExpired as exc:
            print("TIMEOUT", name, exc.stdout or "", flush=True)
            failed.append(name)
            continue
        print(result.stdout, end="", flush=True)
        lines = result.stdout.splitlines()
        actual = collections.Counter(line[5:] for line in lines if line.startswith("PASS "))
        if (result.returncode or expected != actual
                or any(line.startswith("FAIL ") for line in lines)
                or "execution ended normally" not in lines):
            print("FAILED:", name, "expected", expected, "actual", actual,
                  "exit", result.returncode, flush=True)
            failed.append(name)
    if failed:
        print("Failed programs:", ", ".join(failed))
        return 1
    print(f"PASS: {len(CASES)} programs, {total} checks")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
