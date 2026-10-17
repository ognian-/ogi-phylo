#!/usr/bin/env python3
"""Compare complete compatibility graph dumps, independent of runtime IDs.

Clades become explicit vertices, so this checks grouping rather than relying
on clade numbers. Exact tuple refinement accelerates an eventual bijection
check; a digest or an unfolded-tree comparison never establishes equality.
"""

import argparse
from collections import Counter, defaultdict, deque
from pathlib import Path
import subprocess
import sys


class ComparisonError(Exception):
    pass


class Graph:
    def __init__(self, text):
        self.labels = {}
        self.out = defaultdict(dict)
        self.inc = defaultdict(dict)
        self.reference = None
        records = []
        for number, line in enumerate(text.splitlines(), 1):
            fields = line.split("\t")
            try:
                if fields[0] == "R" and len(fields) == 2:
                    if self.reference is not None:
                        raise ValueError("duplicate reference")
                    self.reference = bytes.fromhex(fields[1])
                elif fields[0] == "N" and len(fields) == 5:
                    key = ("N", int(fields[1]))
                    if key in self.labels or fields[2] not in ("ua", "inner", "leaf"):
                        raise ValueError("invalid/duplicate node")
                    genome = self.sequence(fields[4], 2)
                    self.labels[key] = (fields[2], bytes.fromhex(fields[3]), genome)
                elif fields[0] == "E" and len(fields) == 6:
                    bits = int(fields[4], 16)
                    if not 0 <= bits <= 0xffffffff:
                        raise ValueError("invalid float bits")
                    records.append((int(fields[1]), int(fields[2]), int(fields[3]),
                                    (bits, self.sequence(fields[5], 3))))
                else:
                    raise ValueError("unknown dump record")
            except ValueError as failure:
                raise ComparisonError(f"dump line {number}: {failure}") from failure
        if self.reference is None:
            raise ComparisonError("missing reference record")
        roots = [node for node, label in self.labels.items() if label[0] == "ua"]
        if len(roots) != 1:
            raise ComparisonError("dump must have one UA node")
        self.original_nodes = len(self.labels)
        self.original_edges = len(records)
        for parent, clade, child, payload in records:
            parent, child = ("N", parent), ("N", child)
            if parent not in self.labels or child not in self.labels:
                raise ComparisonError("edge has missing endpoint")
            group = ("C", parent[1], clade)
            if group not in self.labels:
                self.labels[group] = ("clade",)
                self.add(parent, group, ())
            self.add(group, child, payload)
        if self.inc[roots[0]]:
            raise ComparisonError("UA has an incoming edge")
        reachable = {roots[0]}
        pending = [roots[0]]
        for node in pending:
            for child in self.out[node]:
                if child not in reachable:
                    reachable.add(child)
                    pending.append(child)
        if len(reachable) != len(self.labels):
            raise ComparisonError("graph contains unreachable nodes")

    @staticmethod
    def sequence(value, width):
        result = tuple(tuple(int(part) for part in item.split(":"))
                       for item in value.split(",") if item)
        if any(len(item) != width for item in result):
            raise ValueError("invalid mutation/genome record")
        if any(result[i][0] >= result[i + 1][0] for i in range(len(result) - 1)):
            raise ValueError("mutation/genome positions must be unique and sorted")
        return result

    def add(self, source, target, payload):
        self.out[source].setdefault(target, Counter())[payload] += 1
        self.inc[target].setdefault(source, Counter())[payload] += 1

    def bottom_up(self, intern):
        degree = {node: len(self.out[node]) for node in self.labels}
        ready = deque(node for node, count in degree.items() if not count)
        colors = {}
        while ready:
            node = ready.popleft()
            children = tuple(sorted((colors[child], tuple(sorted(payloads.items())))
                                    for child, payloads in self.out[node].items()))
            key = (self.labels[node], children)
            colors[node] = intern.setdefault(key, len(intern))
            for parent in self.inc[node]:
                degree[parent] -= 1
                if not degree[parent]:
                    ready.append(parent)
        if len(colors) != len(self.labels):
            raise ComparisonError("dump contains a cycle")
        return colors


def compare(left, right, max_states=1_000_000):
    if left.reference != right.reference:
        raise ComparisonError("reference sequences differ")
    if (left.original_nodes, left.original_edges) != (right.original_nodes, right.original_edges):
        raise ComparisonError("node/edge counts differ")
    intern = {}
    lc, rc = left.bottom_up(intern), right.bottom_up(intern)
    # Refine incoming as well as outgoing neighborhoods. Colors only split;
    # stabilization is reached once no additional classes are created.
    while True:
        if Counter(lc.values()) != Counter(rc.values()):
            raise ComparisonError("graph labels, topology, clades, or payloads differ")
        shared = {}
        refined = []
        for graph, colors in ((left, lc), (right, rc)):
            current = {}
            for node in graph.labels:
                incoming = tuple(sorted((colors[parent], tuple(sorted(payload.items())))
                                        for parent, payload in graph.inc[node].items()))
                outgoing = tuple(sorted((colors[child], tuple(sorted(payload.items())))
                                        for child, payload in graph.out[node].items()))
                key = (colors[node], incoming, outgoing)
                current[node] = shared.setdefault(key, len(shared))
            refined.append(current)
        old_count = len(set(lc.values()))
        lc, rc = refined
        if len(set(lc.values())) == old_count:
            break
    if Counter(lc.values()) != Counter(rc.values()):
        raise ComparisonError("graph sharing or edge payloads differ")
    groups_l, groups_r = defaultdict(list), defaultdict(list)
    for node, color in lc.items():
        groups_l[color].append(node)
    for node, color in rc.items():
        groups_r[color].append(node)
    mapping, inverse = {}, {}
    for color, nodes in groups_l.items():
        if len(nodes) == 1:
            mapping[nodes[0]] = groups_r[color][0]
            inverse[groups_r[color][0]] = nodes[0]

    def compatible(source, target):
        for lo, ro in ((left.out, right.out), (left.inc, right.inc)):
            for neighbor, payload in lo[source].items():
                if neighbor in mapping and ro[target].get(mapping[neighbor]) != payload:
                    return False
            for neighbor, payload in ro[target].items():
                if neighbor in inverse and lo[source].get(inverse[neighbor]) != payload:
                    return False
        return True

    if any(not compatible(node, target) for node, target in mapping.items()):
        raise ComparisonError("graph sharing differs")
    # Explicit stack avoids a recursion limit for large symmetric graphs.
    stack = []
    states = 0
    candidate_checks = 0
    while len(mapping) < len(left.labels):
        candidates = []
        for color, nodes in groups_l.items():
            if len(nodes) == 1:
                continue
            for node in nodes:
                if node in mapping:
                    continue
                available = []
                for target in groups_r[color]:
                    if target in inverse:
                        continue
                    candidate_checks += 1
                    if candidate_checks > max_states:
                        raise ComparisonError("exact graph comparison search limit exceeded; equality is unproven")
                    if compatible(node, target):
                        available.append(target)
                known = sum(neighbor in mapping for neighbor in left.out[node])
                known += sum(neighbor in mapping for neighbor in left.inc[node])
                candidates.append((len(available), -known, node, available))
                if not available:
                    break
        _, _, node, available = min(candidates)
        if available:
            target = available.pop()
            mapping[node], inverse[target] = target, node
            stack.append((node, available))
            states += 1
        else:
            while stack:
                node, available = stack.pop()
                inverse.pop(mapping.pop(node))
                if available:
                    target = available.pop()
                    mapping[node], inverse[target] = target, node
                    stack.append((node, available))
                    states += 1
                    break
            else:
                raise ComparisonError("no edge-preserving graph bijection exists")
        if states > max_states:
            raise ComparisonError("exact graph comparison search limit exceeded; equality is unproven")
    return {"nodes": left.original_nodes, "edges": left.original_edges,
            "bijection_search_states": states}


def loader_dump(executable, format_name, input_path, reference=None, extra=()):
    command = [str(executable), "--format", format_name, "--dump", *extra]
    if reference:
        command += ["--reference", str(reference)]
    command.append(str(input_path))
    result = subprocess.run(command, text=True, capture_output=True, check=False)
    if result.returncode:
        raise ComparisonError(f"loader failed ({result.returncode}): {' '.join(command)}\n{result.stderr}")
    return result.stdout


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--ogi", type=Path)
    parser.add_argument("--larch2", type=Path)
    parser.add_argument("--format", choices=("native", "usher"))
    parser.add_argument("--reference", type=Path)
    parser.add_argument("--storage", choices=("chain", "cdra"))
    parser.add_argument("--workers", type=int)
    parser.add_argument("--left-dump", type=Path)
    parser.add_argument("--right-dump", type=Path)
    parser.add_argument("--max-search-states", type=int, default=1_000_000)
    parser.add_argument("input", nargs="?", type=Path)
    args = parser.parse_args()
    try:
        if args.left_dump and args.right_dump:
            left, right = args.left_dump.read_text(), args.right_dump.read_text()
        elif args.ogi and args.larch2 and args.format and args.input:
            extra = []
            if args.storage:
                extra += ["--storage", args.storage]
            if args.workers:
                extra += ["--workers", str(args.workers)]
            left = loader_dump(args.ogi, args.format, args.input, args.reference, extra)
            right = loader_dump(args.larch2, args.format, args.input, args.reference)
        else:
            parser.error("provide two dump paths or --ogi, --larch2, --format, and input")
        result = compare(Graph(left), Graph(right), args.max_search_states)
        print("equivalent\tnodes={nodes}\tedges={edges}\tbijection_search_states={bijection_search_states}".format(**result))
    except (ComparisonError, OSError) as failure:
        print(f"comparison failed: {failure}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
