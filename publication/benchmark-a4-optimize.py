"""Audit d10 sampling, paired releases and exact literal scores without larch3."""

import sys
from collections import Counter
from hashlib import sha256
from math import prod
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tests/topology_family"))
from campaign import check, data, masks, replay, rows, table

SEEDS = (71, 181, 293, 409, 523, 619, 727, 811)
MODES = ("natural", "random", "random-locked", "tournament", "tournament-locked")


def digest(path):
    return sha256(path.read_bytes()).hexdigest()


def pins(row):
    return row["reference_sha256"], row["observations_sha256"]


def literal(path, plan):
    g = replay.native(path)
    tree = replay.parse_tree(g, literal=True)
    obs, children, ua, score, ua_cost = tree
    check(replay.bound["reference_and_observations_pin"](obs, g.reference, g.reference_id) == pins(plan),
          f"changed observations in {path}")
    names = sorted(obs)
    check([x.decode() for x in names] == plan["mask_order"], "inconsistent mask order")
    check(score == replay.sparse_score(g, tree, replay.Work(10_000_000))[0],
          f"nonminimal fixed-tree assignment in {path}")
    tips = {name: 1 << i for i, name in enumerate(names)}
    root, = children[ua]
    order = [root]
    for v in order:
        order.extend(children[v])
    descendants = {}
    for v in reversed(order):
        descendants[v] = sum(descendants[c] for c in children[v]) if children[v] else tips[g.names[v]]
    events = Counter(site for *_, mutations in g.edges for site, _ in mutations)
    costs = {descendants[v]: (len(changes), sum(events[s] > 1 for s, _ in changes))
             for _, _, v, changes in g.edges if changes and children[v] and v != root}
    proper = {descendants[v] for v in order if children[v] and v != root}
    return score, ua_cost, proper, costs


def ranking(costs, state, tournament):
    """SplitMix64 with rejection, descending Fisher-Yates and optional pairwise tournament."""
    order = sorted(costs)
    for i in range(len(order), 1, -1):
        while True:
            state = (state + 0x9E3779B97F4A7C15) % (1 << 64)
            x = state
            x = ((x ^ (x >> 30)) * 0xBF58476D1CE4E5B9) % (1 << 64)
            x = ((x ^ (x >> 27)) * 0x94D049BB133111EB) % (1 << 64)
            j = (x ^ (x >> 31)) % (1 << i.bit_length())
            if j < i:
                break
        order[i - 1], order[j] = order[j], order[i - 1]
    if tournament:
        half = (len(order) + 1) // 2

        def key(m):
            changes, recurrent = costs[m]
            return changes, -recurrent

        for i in range(len(order) // 2):
            if key(order[i + half]) < key(order[i]):
                order[i], order[i + half] = order[i + half], order[i]
    return order


def count(required, n):
    full = (1 << n) - 1
    # In a laminar hierarchy the smallest strict superset is the parent.
    parents = sorted(required | {full}, key=int.bit_count)
    blocks = required | {1 << i for i in range(n)}
    sizes = Counter(next(p for p in parents if p != m and m & p == m) for m in blocks)
    return prod(prod(range(3, 2 * b - 2, 2)) for b in sizes.values())


def draw(folder, seed, mode, source, base, plan, locks, start):
    r = data(folder / "RESULT.json")
    check(r["complete"] and not r["global_coverage"] and r["seed"] == seed and not r["conditions"]
          and r["samples"] == r["proposals"] == 1 and r["source_sha256"] == digest(source)
          and pins(r) == pins(plan) and r["mask_order"] == plan["mask_order"], f"draw settings in {folder}")
    costs, released = base[3], []
    if mode == "natural":
        check(r["scope"] == "binary_refinements_of_contracted_witnesses" and start[0] <= base[0],
              "natural refinement")
    else:
        protected = locks if mode.endswith("-locked") else []
        tournament = mode.startswith("tournament")
        check(r["scope"] == "binary_refinements_after_edge_release" and r["released_clades"] == 12
              and r["protected_clades"] == len(protected) and r["protection_scope"] == "sampled_starts_only"
              and r["release_policy"] == ("mutation_tournament" if tournament else "shuffle")
              and not r["witness_bound_guaranteed"] and r["assignment_bound"] == plan["leaves"] * plan["sites"],
              "release settings")
        order = ranking(costs, seed, tournament)
        released = [m for m in order if m not in protected][:12]
        check(rows(folder / "released.tsv") == [[f"{m:x}", *map(str, costs[m])] for m in released]
              and rows(folder / "protected.tsv") == [[f"{m:x}"] for m in protected],
              f"release mismatch in {folder}")
    required = costs.keys() - set(released)
    (index, hierarchy), = rows(folder / "hierarchy.tsv")
    (sample, topology), = rows(folder / "samples.tsv")
    witness, = r["witnesses"]
    check(index == sample == "0" and masks(hierarchy) == required <= start[2] == masks(topology)
          and len(start[2]) == plan["leaves"] - 2 and witness["required_clades"] == len(required)
          and witness["score"] == base[0] and rows(folder / "scores.tsv") == [["0", "0", str(start[0]), "1"]],
          f"draw topology or score in {folder}")
    check(str(count(required, plan["leaves"])) == r["distinct_topologies"] == witness["trees"]
          == r["sum_with_multiplicity"], "incorrect refinement count")
    return released


def audit(root):
    plan = data(root / "plan/RESULT.json")
    published = Path(__file__).with_name("A3-B3")
    for local, filename in (("RESULT.json", "d10-conditional.json"), ("hierarchy.tsv", "d10-conditional.tsv")):
        check(digest(root / "plan" / local) == digest(published / filename), "changed A3 input")
    check(plan["scope"] == "necessary_clades_if_strict_improvement_exists" and plan["upper"] == 629
          and plan["conditional_upper"] == 628 and plan["forced_clades"] == 14, "wrong target")
    clades = [int(mask, 16) for _, mask in rows(root / "plan/hierarchy.tsv")]
    locks = clades[:-1]
    check(clades[-1] == (1 << plan["leaves"]) - 1 and len(set(locks)) == 14, "wrong locks")
    cold_pin = "3d35f25a2ef63e50ccb9531292ef08f10320b853ed7e6ca14e6cb6894886bcf9"
    for tag, score, pin in (("warm", 629, plan["source_sha256"]), ("cold", 644, cold_pin)):
        source = root / tag / "original/search/source.pb"
        base = literal(source, plan)
        check(digest(source) == pin and base[0] == score and set(locks) <= base[3].keys(), "founder mismatch")
        cases = [(seed, mode) for seed in SEEDS for mode in MODES]
        for seed, mode in [(0, "original"), *cases]:
            trial = root / tag / (f"{seed}/{mode}" if seed else mode)
            search = trial / "search"
            result = data(search / "RESULT.json")
            start = literal(search / "source.pb", plan)
            after = literal(search / "witness.pb", plan)
            released = []
            if seed:
                verified = data(trial / "replay.json")
                check(verified["complete"] and verified["operation"] == "verify-symbolic", "unverified draw")
                check(digest(trial / "draw/sample.pb") == digest(search / "source.pb"), "changed literal")
                released = draw(trial / "draw", seed, mode, source, base, plan, locks, start)
            check(pins(result) == pins(plan) and after[:2] == (result["upper_bound"], result["actual_UA"])
                  and after[0] <= start[0], f"wrong optimizer score in {search}")
            settings, t, f = result["settings"], result["trajectory"], result["founders"]
            check(settings["refine"] and settings["threads"] == 1 and settings["seed"] == 799403361
                  and settings["seconds"] == 60 and not settings["donors"] and "probe_guide" not in t
                  and t["literal_start"] and t["arm"] == "single" and t["work_limit"] == 50_000_000
                  and f["round_limit"] == 6, "optimizer controls")
            work = 0
            for event in f["events"]:
                work += event["work"] + event["publication_work"] + event["selection_work"]
                check(work == event["work_at"], "work ledger")
            check(work == t["work"] <= 40_000_000 and t["audit_work"] <= 10_000_000, "work allowance")
            yield [tag, seed or "", mode, score, *start[:2], *after[:2], len(released),
                   sum(base[3][m][0] for m in released), len(set(locks).intersection(released)),
                   len(set(locks) & start[2]), len(set(locks) & after[2]), result["stop"], f["rounds"],
                   work, t["audit_work"], result["wall_ns"], digest(search / "source.pb"),
                   digest(search / "witness.pb")]


if __name__ == "__main__":
    root = Path(sys.argv[1])
    results = list(audit(root))
    table(root / "optimize.tsv", "case seed mode original before before_ua after after_ua released "
          "released_mutations released_target target_before target_after stop rounds work audit_work "
          "wall_ns start_sha256 witness_sha256", results)
    print("Verified", len(results), "optimizer runs including 80 symbolic draws")
