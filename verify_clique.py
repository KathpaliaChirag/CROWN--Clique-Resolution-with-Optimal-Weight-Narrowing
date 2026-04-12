#!/usr/bin/env python3
"""Verify clique output against graph input."""

import argparse
import sys
from pathlib import Path


def read_graph(path):
    with open(path, "r", encoding="utf-8") as f:
        header = f.readline().strip().split()
        if len(header) < 3:
            raise ValueError("Graph input must start with N E B")
        n, e, b = map(int, header[:3])
        profit = []
        cost = []
        for i in range(n):
            line = f.readline()
            if not line:
                raise ValueError(f"Expected {n} profit/cost lines, got {i}")
            p_c = line.strip().split()
            if len(p_c) < 2:
                raise ValueError(f"Invalid profit/cost line {i+2}: '{line.rstrip()}'")
            p, c = map(int, p_c[:2])
            profit.append(p)
            cost.append(c)

        adjacency = [set() for _ in range(n)]
        for i in range(e):
            line = f.readline()
            if not line:
                raise ValueError(f"Expected {e} edge lines, got {i}")
            u_v = line.strip().split()
            if len(u_v) < 2:
                raise ValueError(f"Invalid edge line {n + i + 2}: '{line.rstrip()}'")
            u, v = map(int, u_v[:2])
            if u < 0 or u >= n or v < 0 or v >= n:
                raise ValueError(f"Edge ({u}, {v}) references invalid vertex")
            adjacency[u].add(v)
            adjacency[v].add(u)

    return n, e, b, profit, cost, adjacency


def read_output(path):
    with open(path, "r", encoding="utf-8") as f:
        lines = [line.strip() for line in f if line.strip() != ""]
    if not lines:
        raise ValueError("Output file is empty")
    reported_profit = int(lines[0].split()[0])
    clique_vertices = []
    if len(lines) >= 2:
        clique_vertices = [int(x) for x in lines[1].split()]
    return reported_profit, clique_vertices


def validate_clique(n, b, profit, cost, adjacency, reported_profit, clique_vertices):
    valid = True
    messages = []

    for v in clique_vertices:
        if v < 0 or v >= n:
            messages.append(f"Invalid vertex index {v}; expected 0 <= v < {n}")
            valid = False

    if not clique_vertices:
        if reported_profit != 0:
            messages.append(f"Empty clique reported with profit {reported_profit}, expected 0")
            valid = False
        return valid, messages

    missing_edges = []
    for i in range(len(clique_vertices)):
        for j in range(i + 1, len(clique_vertices)):
            u = clique_vertices[i]
            v = clique_vertices[j]
            if v not in adjacency[u]:
                missing_edges.append((u, v))

    if missing_edges:
        valid = False
        messages.append(f"Clique property violated: {len(missing_edges)} missing edge(s)")
        messages.extend([f"  missing edge between {u} and {v}" for u, v in missing_edges[:10]])
        if len(missing_edges) > 10:
            messages.append("  ...")

    total_cost = sum(cost[v] for v in clique_vertices)
    total_profit = sum(profit[v] for v in clique_vertices)

    if total_cost > b:
        valid = False
        messages.append(f"Total cost {total_cost} exceeds budget {b}")
    else:
        messages.append(f"Total cost: {total_cost} (budget {b})")

    if total_profit != reported_profit:
        valid = False
        messages.append(
            f"Reported profit {reported_profit} does not match sum of clique profits {total_profit}")
    else:
        messages.append(f"Reported profit matches sum of clique profits: {total_profit}")

    size = len(clique_vertices)
    messages.append(f"Clique size: {size}")

    return valid, messages


def main():
    parser = argparse.ArgumentParser(description="Verify clique output against graph input")
    parser.add_argument("graph_input", help="Graph input file path")
    parser.add_argument("clique_output", help="Clique output file path")
    parser.add_argument("--v", action="store_true", help="Only print final result")
    args = parser.parse_args()

    graph_input = Path(args.graph_input)
    clique_output = Path(args.clique_output)
    if not graph_input.exists():
        print(f"Graph input file not found: {graph_input}", file=sys.stderr)
        return 2
    if not clique_output.exists():
        print(f"Clique output file not found: {clique_output}", file=sys.stderr)
        return 2

    try:
        n, e, b, profit, cost, adjacency = read_graph(graph_input)
        reported_profit, clique_vertices = read_output(clique_output)
        valid, messages = validate_clique(n, b, profit, cost, adjacency, reported_profit, clique_vertices)
    except Exception as exc:
        print(f"Error: {exc}", file=sys.stderr)
        return 1

    if args.v:
        print(f"Graph: {graph_input}")
        print(f"Output: {clique_output}")
        print("---")
        for line in messages:
            print(line)
        if clique_vertices:
            print(f"Clique vertices: {' '.join(str(v) for v in clique_vertices)}")
        print()

    if valid:
        print("Verification: PASS")
        return 0
    print("Verification: FAIL")
    return 1


if __name__ == "__main__":
    raise SystemExit(main())
