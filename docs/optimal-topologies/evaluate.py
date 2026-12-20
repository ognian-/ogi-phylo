"""Research experiment only. Measure ten plans and solve the closed d9 instance."""

import csv
import hashlib
import importlib.util
import json
import sys
from collections import Counter
from functools import cache
from itertools import product
from math import prod
from pathlib import Path

from oracle import verify

REPO = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO / "tests/topology_certify"))
import replay

SOLVER = "b4a43012974343150684f1b068d48f377dd0741d0d5c7793a9bd3056c85e0476"


def read_table(name):
    with (REPO / "publication" / name).open() as stream:
        return list(csv.DictReader(stream, delimiter="\t"))


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def read_tree(path, pin, case):
    assert digest(path) == pin
    g = replay.native(path)
    obs, children, root, score, ua = replay.parse_tree(g, literal=True)
    identity = replay.bound["reference_and_observations_pin"](obs, g.reference, g.reference_id)
    assert identity == (case["reference_sha256"], case["observations_sha256"])
    return g, obs, children, root, score, ua


def alignment(g, obs):
    # The anchor is separate even when another name has exactly this sequence.
    rows = {"__UA__": g.reference.decode()}
    for name, changes in sorted(obs.items()):
        row = bytearray(g.reference)
        for pos, mask in changes:
            assert mask in (1, 2, 4, 8)
            row[pos - 1] = b"ACGT"[mask.bit_length() - 1]
        rows[name.decode()] = row.decode()
    assert len(rows) == len(obs) + 1
    return rows


def resolution_sizes(tree):
    g, obs, children, ua, _, _ = tree
    changes = {v: len(m) for _, _, v, m in g.edges}
    sizes = Counter()
    (root,) = children[ua]
    todo = [(root, root)]
    while todo:
        node, group = todo.pop()
        assert len(children[node]) >= 2
        for child in children[node]:
            if children[child] and not changes[child]:
                todo.append((child, group))
            else:
                sizes[group] += 1
                if children[child]:
                    todo.append((child, child))
    assert sum(b - 1 for b in sizes.values()) == len(obs) - 1
    return max(sizes.values()), prod(prod(range(1, 2 * b - 2, 2)) for b in sizes.values())


def exchange_widths(rows, mp, expected):
    """Scan beyond strict exchange to the two-change marker bound."""
    leaves, weight, _, supports = mp.encode(rows, None, [])
    groups = []
    for column in zip(*leaves):
        state_masks = {1: 0}
        for i, x in enumerate(column):
            state_masks[x] = state_masks.get(x, 0) | (1 << i)
        groups.append(tuple(state_masks.values()))
    strict, candidate_sizes = 0, []
    for a, blocks, w in zip(supports, groups, weight):
        size = a.bit_count()
        if len(blocks) != 2 or not 2 <= size < len(leaves):
            continue
        loss = 0
        for s, parts, cost in zip(supports, groups, weight):
            if not s & ~a:
                continue
            hits = [(block & a).bit_count() for block in parts if block & a]
            if len(hits) > 1:
                loss += cost * min(size - min(hits), 1 + size - max(hits))
            if loss >= 2 * w:
                break
        if loss < w:
            strict += 1
        elif loss < 2 * w:
            candidate_sizes.append(size)
    assert strict == expected
    return Counter(candidate_sizes)


def inspect(case, launch, results, archive, mp):
    name = case["case"]
    g, obs, _, _, cost, ua = read_tree(results / case["source"], case["source_sha256"], case)
    assert (cost, ua) == (int(case["initial"]), int(case["initial_UA"]))
    rows = alignment(g, obs)
    panel = "public" if name == "d10" else "validation"
    trial = archive / "candidate/panels" / panel / "cold" / name
    witness = read_tree(trial / "solution/witness.pb", launch["witness_sha256"], case)
    receipt = json.loads((trial / "replay.json").read_bytes())
    lower, upper = int(launch["lower"]), int(launch["tree"])
    assert receipt["verified"] and receipt["lower_bound"] == lower
    assert receipt["proof_sha256"] == launch["proof_sha256"]
    assert receipt["witness_total"] == upper == witness[4] and witness[1] == obs
    b, count = resolution_sizes(witness)
    plan = mp.solve(rows, plan_only=True)
    s = plan["stats"]
    near = exchange_widths(rows, mp, s["forced_clades"])
    record = {
        "case": name,
        "leaves": len(obs),
        "lower": lower,
        "tree": upper,
        "forced": s["forced_clades"],
        "max_children": s["max_children"],
        "max_local": max(p["local_columns"] for p in plan["plan"]),
        "max_boundary": s["max_boundary_columns"],
        "two_change_extra": sum(near.values()),
        "two_change_extra_over_two": sum(v for k, v in near.items() if k > 2),
        "two_change_extra_max_size": max(near, default=0),
        "witness_max_children": b,
        "witness_binary_resolutions": count,
    }
    return rows, plan, record


def bits(mask):
    while mask:
        bit = mask & -mask
        yield bit.bit_length() - 1
        mask ^= bit


def hierarchy(required, full):
    frontier = {1 << i for i in bits(full)}
    levels = {}
    for region in sorted(required | {full}, key=lambda s: (s.bit_count(), s)):
        children = [x for x in frontier if x & region]
        assert all(x & region == x for x in children) and sum(children) == region
        levels[region] = children
        frontier.difference_update(children)
        frontier.add(region)
    return levels


def site_floor(levels, column, full):
    """Lower bound by allowing independent binary refinements per character."""
    states = sorted(set(column) | {1})  # Reference always has mask 1.
    k = len(states)
    dp = {1 << i: [int(x != y) for x in states] for i, y in enumerate(column)}
    for region, children in levels.items():
        values = [len(column) + 1] * k
        for palette in range(1, 1 << k):
            allowed = list(bits(palette))
            cost = len(allowed) - 1
            cost += sum(min(dp[child][i] for i in allowed) for child in children)
            for i in allowed:
                values[i] = min(values[i], cost)
        dp[region] = values
    return dp[full][0]


def force(rows, upper, mp, seed):
    examples = []
    leaves, weight, constant, support = mp.encode(rows, None, examples)
    full = (1 << len(leaves)) - 1
    columns = list(zip(*leaves))
    binary = {s: j for j, s in enumerate(support) if max(columns[j]) == 2}
    neighbors = {
        i: sum(1 << j for y, j in binary.items() if x & y and x & ~y and y & ~x)
        for x, i in binary.items()
    }

    @cache
    def cover(mask):
        if not mask:
            return 0
        active = sum(1 << j for j in bits(mask) if mask & neighbors[j])
        if active != mask:
            return cover(active)
        z = max(bits(mask), key=lambda j: (mask & neighbors[j]).bit_count())
        adj = mask & neighbors[z]
        # Include every neighbor or include z. Nonnegative weights make
        # replacing z by cheaper neighbors safe when computing a bound.
        pay = sum(weight[i] for i in bits(adj))
        other = pay + cover(mask & ~(adj | (1 << z)))
        if pay <= weight[z]:
            return other
        return min(weight[z] + cover(mask ^ (1 << z)), other)

    forced, rounds = set(seed), []
    while True:
        levels = hierarchy(forced, full)
        fees = [site_floor(levels, col, full) for col in columns]
        base = constant + sum(k * f for k, f in zip(weight, fees))
        remaining = sum(1 << j for s, j in binary.items() if fees[j] == 1 and s not in forced)
        assert base + cover(remaining) <= upper
        added = []
        for j in bits(remaining):
            omission = base + weight[j] + cover(remaining ^ (1 << j))
            if omission > upper:
                added.append(
                    {
                        "mask": hex(support[j]),
                        "site": examples[j][0],
                        "weight": weight[j],
                        "omission": omission,
                    }
                )
        rounds.append(
            {
                "required": len(forced),
                "arity": max(map(len, levels.values())),
                "floor": base,
                "cover": cover(remaining),
                "added": added,
            }
        )
        if not added:
            break
        forced.update(int(item["mask"], 16) for item in added)
    cover.cache_clear()
    return forced, rounds


def named_dag(result, case):
    # Remove the two nodes specific to the unrooted Newick drawing. The
    # mathematical UA edge stays in the score and is not a binary fork.
    nodes = result["nodes"]
    assert nodes[0] == {"taxon": "__UA__"} and result["root"] == len(nodes) - 1
    assert nodes[-1] == {"choices": [[0, len(nodes) - 2]]}
    out = []
    for node in nodes[1:-1]:
        if "taxon" in node:
            out.append(node)
        else:
            assert all(a > 0 and b > 0 for a, b in node["choices"])
            out.append({"choices": [[a - 1, b - 1] for a, b in node["choices"]]})
    return {
        "case": case["case"],
        "observations_sha256": case["observations_sha256"],
        "reference_sha256": case["reference_sha256"],
        "scope": "named_rooted_binary",
        "scoring": "unit_free_internal_fixed_reference_ua",
        "minimum_changes": result["minimum_changes"],
        "represented_trees": result["represented_trees"],
        "mask_order": result["mask_order"],
        "root": len(out) - 1,
        "nodes": out,
    }


def expand(dag):
    ranks = {k: i for i, k in enumerate(dag["mask_order"])}
    traces, masks, counts, reachable = [], [], [], set()
    for i, node in enumerate(dag["nodes"]):
        if "taxon" in node:
            masks.append(1 << ranks[node["taxon"]])
            counts.append(1)
            traces.append([()])
            continue
        choices = node["choices"]
        covers = set()
        keys = []
        for a, b in choices:
            assert 0 <= a < i and 0 <= b < i and not masks[a] & masks[b]
            covers.add(masks[a] | masks[b])
            reachable.update((a, b))
            for x, y in product(traces[a], traces[b]):
                keys.append(tuple(sorted(x + y + (masks[a] | masks[b],))))
        assert len(covers) == 1 and len(keys) == len(set(keys))
        masks.append(covers.pop())
        counts.append(sum(counts[a] * counts[b] for a, b in choices))
        traces.append(keys)
    assert dag["root"] == len(traces) - 1 and reachable == set(range(dag["root"]))
    assert counts[-1] == dag["represented_trees"] == len(traces[-1])
    assert masks[-1] == (1 << len(ranks)) - 1
    return sorted(traces[-1])


def save(path, data):
    path.write_text(json.dumps(data, indent=2) + "\n")


def solve_d9(rows, plan, upper, case, mp, out):
    exchange = {int(p["mask"], 16) for p in plan["plan"] if "support" in p}
    required, rounds = force(rows, upper, mp, set())
    combined, extra = force(rows, upper, mp, exchange)
    assert required == combined and len(required) == 11
    # Supply the independently proved hierarchy to the archive's original
    # region solver. Its exchange-only metadata does not apply here.
    old = mp.certificates
    try:
        mp.certificates = lambda *args: dict.fromkeys(required, (None, None))
        result = mp.solve(rows, method="direct")
    finally:
        mp.certificates = old
    dag = named_dag(result, case)
    assert result["all_optima_retained"] and dag["mask_order"] == list(rows)[1:]
    hist, optimum = verify(rows, required)
    assert dag["minimum_changes"] == min(hist) == upper
    assert expand(dag) == optimum
    assert sum(hist.values()) == 6075 and hist[upper] == 3
    save(
        out / "d9-audit.json",
        {
            "upper": upper,
            "omission_only": rounds,
            "exchange_then_omission": extra,
            "stats": result["stats"],
            "restricted_histogram": dict(sorted(hist.items())),
            "optimal_clades": [[hex(x) for x in k] for k in optimum],
        },
    )
    save(out / "d9.json", dag)
    (out / "d9.nwk").write_text("".join(t + "\n" for t in mp.newicks(dag)))
    print(
        "d9",
        sum(hist.values()),
        "refinements, optimum",
        min(hist),
        "trees",
        len(optimum),
        "nodes",
        len(dag["nodes"]),
        "child pairs",
        sum(len(n.get("choices", [])) for n in dag["nodes"]),
    )


def main():
    if len(sys.argv) != 4 or not __debug__:
        sys.exit("usage: python3 -B evaluate.py EXTRACTED_PACKAGE R21_ARCHIVE NEW_OUTPUT")
    package, archive, out = (Path(s).resolve() for s in sys.argv[1:])
    script = package / "partitioned_parsimony.py"
    assert digest(script) == SOLVER
    spec = importlib.util.spec_from_file_location("partitioned_parsimony", script)
    mp = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mp)
    out.mkdir()
    panels = {r["trial"]: r["panel"] for r in read_table("R21-public-launches.tsv")}
    cold = {r["case"]: r for r in read_table("R21-public-runs.tsv") if panels[r["trial"]] == "cold"}
    records = []
    for case in read_table("benchmark-r20-release.tsv"):
        name = case["case"]
        rows, plan, record = inspect(case, cold[name], archive.parent, archive, mp)
        records.append(record)
        print(
            name,
            record["forced"],
            record["max_children"],
            record["witness_max_children"],
            flush=True,
        )
        if name == "d9":
            problem = (rows, plan, record["tree"], case)
    with (out / "plans.tsv").open("x") as stream:
        writer = csv.DictWriter(stream, records[0], delimiter="\t", lineterminator="\n")
        writer.writeheader()
        writer.writerows(records)
    solve_d9(*problem, mp, out)


if __name__ == "__main__":
    main()
