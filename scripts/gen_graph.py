# scripts/gen_graph.py
# usage: python gen_graph.py              -> generate all test cases
#        python gen_graph.py <type> <N> <B> <output_file>  -> single graph

import random
import sys
import os

def generate_graph(graph_type, N, B, filename):
    profit = [random.randint(1, 100) for _ in range(N)]
    cost   = [random.randint(1, 100) for _ in range(N)]
    edges  = set()

    if graph_type == "dense":
        for u in range(N):
            for v in range(u+1, N):
                if random.random() < 0.8:
                    edges.add((u, v))

    elif graph_type == "sparse":
        for u in range(N):
            for v in range(u+1, N):
                if random.random() < 0.05:
                    edges.add((u, v))

    elif graph_type == "random":
        for u in range(N):
            for v in range(u+1, N):
                if random.random() < 0.4:
                    edges.add((u, v))

    elif graph_type == "complete":
        for u in range(N):
            for v in range(u+1, N):
                edges.add((u, v))

    elif graph_type == "tight_budget":
        for u in range(N):
            for v in range(u+1, N):
                if random.random() < 0.4:
                    edges.add((u, v))
        B = min(cost) * 2

    elif graph_type == "disconnected":
        # no edges at all — every single vertex is its own clique
        pass

    E = len(edges)

    with open(filename, 'w') as f:
        f.write(f"{N} {E} {B}\n")
        for i in range(N):
            f.write(f"{profit[i]} {cost[i]}\n")
        for u, v in edges:
            f.write(f"{u} {v}\n")

    print(f"generated {graph_type:12s} N={N:4d} E={E:6d} B={B:4d} -> {filename}")

def generate_all():
    os.makedirs("tests", exist_ok=True)

    configs = [
        # ── sanity / correctness (tiny, verify by hand) ──────────────
        ("complete",     10,   500,  "tests/complete_10.txt"),
        ("complete",     15,   500,  "tests/complete_15.txt"),
        ("disconnected", 10,   500,  "tests/disconnected_10.txt"),
        ("tight_budget", 15,   10,   "tests/tight_15.txt"),
        ("sparse",       15,   50,   "tests/sparse_15.txt"),
        ("dense",        15,   50,   "tests/dense_15.txt"),
        ("random",       15,   50,   "tests/random_15.txt"),

        # ── small (functional testing) ────────────────────────────────
        ("sparse",       50,   200,  "tests/sparse_50.txt"),
        ("dense",        50,   200,  "tests/dense_50.txt"),
        ("random",       50,   200,  "tests/random_50.txt"),
        ("tight_budget", 50,   30,   "tests/tight_50.txt"),

        # ── medium (closer to real) ───────────────────────────────────
        ("sparse",       100,  300,  "tests/sparse_100.txt"),
        ("dense",        100,  300,  "tests/dense_100.txt"),
        ("random",       100,  300,  "tests/random_100.txt"),
        ("sparse",       200,  500,  "tests/sparse_200.txt"),
        ("random",       200,  500,  "tests/random_200.txt"),
        ("dense",        200,  500,  "tests/dense_200.txt"),

        # ── large (performance testing) ───────────────────────────────
        ("sparse",       500,  500,  "tests/sparse_500.txt"),
        ("random",       500,  500,  "tests/random_500.txt"),
        ("dense",        500,  500,  "tests/dense_500.txt"),
        ("sparse",       800,  800,  "tests/sparse_800.txt"),
        ("random",       800,  800,  "tests/random_800.txt"),
        ("dense",        800,  800,  "tests/dense_800.txt"),

        # ── stress (near max constraints) ─────────────────────────────
        ("sparse",       1200, 1000, "tests/sparse_1200.txt"),
        ("random",       1200, 1000, "tests/random_1200.txt"),
        ("dense",        1200, 1000, "tests/dense_1200.txt"),

        # ── edge cases ────────────────────────────────────────────────
        ("random",       10,   10,   "tests/tiny_budget_10.txt"),
        ("random",       100,  10,   "tests/tiny_budget_100.txt"),
        ("sparse",       10,   1000, "tests/huge_budget_10.txt"),
        ("dense",        10,   1000, "tests/huge_budget_dense.txt"),
        ("disconnected", 100,  500,  "tests/disconnected_100.txt"),
        ("tight_budget", 100,  20,   "tests/tight_100.txt"),
    ]

    for config in configs:
        generate_graph(*config)

    print(f"\ntotal: {len(configs)} test cases generated")

if __name__ == "__main__":
    if len(sys.argv) == 5:
        generate_graph(sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), sys.argv[4])
    else:
        generate_all()