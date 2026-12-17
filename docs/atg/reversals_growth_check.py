"""Replay d10 cost disjunctions from the actual reference and observed tips.

No optimization bank, spanning oracle, genotype manifest or fitted weights
enter this checker. Rules concern absolute integer mutation counts on one
tree with a fixed, included reference. The CLI accepts optional POINTS2
site-excess rows to test after proof replay.
"""

import json
import sys
from argparse import ArgumentParser
from dataclasses import dataclass
from hashlib import sha256
from numbers import Integral
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tests/topology_certify"))
from replay import native, parse_tree


def need(ok, message):
    if not ok:
        raise ValueError(message)


def fields(record, *expected):
    need(type(record) is dict and set(record) == set(expected), "unexpected fields")


def unique(pairs):
    out = dict(pairs)
    need(len(out) == len(pairs), "duplicate key")
    return out


def ints(row):
    need(type(row) is list and all(type(i) is int for i in row), "integer list")
    return tuple(row)


def observe(path):
    graph = native(path)
    reference = graph.reference.upper().decode("ascii")
    leaves = parse_tree(graph)[0]
    seq = [reference]
    for name in sorted(leaves):
        row = list(reference)
        for k, b in leaves[name]:
            need(1 <= k <= len(row) and b in (1, 2, 4, 8), "observed state")
            row[k - 1] = "ACGT"[(1, 2, 4, 8).index(b)]
        seq.append("".join(row))
    return tuple(seq)


def weighted_tree(words, weights):
    # Dense Prim search over Hamming-one edges, independent of generator.
    inf = 1000000
    d = [inf] * len(words)
    d[0] = 0
    result = 0
    for _ in words:
        u = min(range(len(words)), key=d.__getitem__)
        if d[u] >= inf:
            return None
        result += d[u]
        d[u] = inf + 1
        for v in range(len(words)):
            if d[v] >= inf + 1:
                continue
            k = None
            for j, (a, b) in enumerate(zip(words[u], words[v], strict=True)):
                if a != b:
                    if k is not None:
                        break
                    k = j
            else:
                need(k is not None, "duplicate word")
                d[v] = min(d[v], weights[k])
    return result


def project(observations, sites):
    return ["".join(o[j] for j in sites) for o in observations]


def domain(observed):
    # A single added vertex has to touch every old component. Construct
    # the complete one-letter neighborhoods independently in each block.
    todo = set(observed)
    candidates = None
    while todo:
        stack = [todo.pop()]
        current = set()
        while stack:
            w = stack.pop()
            for j, s in enumerate(w):
                for a in "ACGT":
                    if a == s:
                        continue
                    other = w[:j] + a + w[j + 1 :]
                    if other in todo:
                        todo.remove(other)
                        stack.append(other)
                    elif other not in observed:
                        current.add(other)
        candidates = current if candidates is None else candidates & current
    return sorted(candidates)


@dataclass(frozen=True)
class Clause:
    sites: tuple
    bound: int
    rays: tuple

    def rejects(self, cost):
        total = sum(cost[j] for j in self.sites)
        return total < self.bound or (
            total == self.bound
            and all(sum(cost[j] for j in terms) < value for terms, value in self.rays)
        )


def verify_rule(row, obs):
    fields(row, "sites", "bound", "branches")
    sites = ints(row["sites"])
    need(
        2 <= len(sites) <= 32
        and sorted(set(sites)) == list(sites)
        and 0 <= sites[0] <= sites[-1] < len(obs[0]),
        "invalid support",
    )
    observed = set(project(obs, sites))
    words = sorted(observed)
    need(len(words) <= 512, "word limit")
    bound = row["bound"]
    need(type(bound) is int and bound == len(words), "wrong tight cost")
    need(weighted_tree(words, [1] * len(sites)) is None, "observations connected")
    complete = domain(observed)
    need(1 <= len(complete) <= 128, "hidden domain")
    branches = row["branches"]
    need(type(branches) is list and 1 <= len(branches) <= len(complete), "case count")
    rays = []
    used = set()
    for b in branches:
        fields(b, "words", "terms", "minimum")
        ws = b["words"]
        need(
            type(ws) is list
            and ws
            and all(type(w) is str and w in complete for w in ws)
            and sorted(set(ws)) == ws
            and used.isdisjoint(ws),
            "bad hidden case",
        )
        used.update(ws)
        terms = ints(b["terms"])
        need(
            terms
            and tuple(sorted(terms)) == terms
            and set(terms) <= set(sites)
            and len(terms) <= 2 * len(sites),
            "invalid charge",
        )
        weights = [terms.count(i) for i in sites]
        need(max(weights) <= 2, "unsupported levels")
        values = [weighted_tree([*words, w], weights) for w in ws]
        need(all(p is not None for p in values), "disconnected hidden case")
        minimum = b["minimum"]
        need(
            type(minimum) is int and minimum == min(values) and minimum > 0,
            "wrong minimum",
        )
        rays.append((terms, minimum))
    need(used == set(complete), "incomplete hidden domain")
    return Clause(sites, bound, tuple(rays))


@dataclass(frozen=True)
class Proof:
    floors: tuple
    clauses: tuple

    def __call__(self, x):
        x = tuple(x)
        need(
            len(x) >= len(self.floors)
            and all(
                isinstance(z, Integral) and not isinstance(z, bool) and z >= 0
                for z in x
            ),
            "invalid vector",
        )
        c = [f + int(z) for f, z in zip(self.floors, x)]
        return [i for i, row in enumerate(self.clauses) if row.rejects(c)]


def validate(data, obs, digest):
    fields(data, "schema", "source", "rules")
    need(
        data["schema"] == "fixed-ua-cost-v1" and data["source"] == digest,
        "source dependency",
    )
    rules = data["rules"]
    need(type(rules) is list and 1 <= len(rules) <= 256, "rule count")
    rows = tuple(verify_rule(r, obs) for r in rules)
    need(len(set(rows)) == len(rows), "duplicate rule")
    return Proof(tuple(len(set(q)) - 1 for q in zip(*obs, strict=True)), rows)


def check(source, proof):
    need(proof.stat().st_size <= 4_000_000, "proof size")
    data = json.loads(proof.read_bytes(), object_pairs_hook=unique)
    observations = observe(source)
    need(len(observations) == 298 and len(observations[0]) == 667, "d10 dimensions")
    return validate(data, observations, sha256(source.read_bytes()).hexdigest())


def run(a):
    proof = check(a.source, a.proof)
    rejected = []
    offset = 0
    for file in a.points:
        tokens = file.read_text().split()
        need(
            tokens[0] == "POINTS2"
            and tokens[2] == "1441"
            and 1 <= int(tokens[1]) <= 64,
            "dimensions",
        )
        values = list(map(int, tokens[3:]))
        need(len(values) == 1441 * int(tokens[1]), "wrong number of values")
        for k in range(0, len(values), 1441):
            x = values[k : k + 1441]
            need(sum(x[:667]) + sum(proof.floors) == 628, "score")
            if proof(x):
                rejected.append(offset)
            offset += 1
    print(
        json.dumps(
            {"checked": len(proof.clauses), "vectors": offset, "excluded": rejected}
        )
    )


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    cli.add_argument("source", type=Path)
    cli.add_argument("proof", type=Path)
    cli.add_argument("points", type=Path, nargs="*")
    run(cli.parse_args())
