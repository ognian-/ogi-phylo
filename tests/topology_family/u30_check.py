"""Independent short controls for replay, including intentionally damaged inputs."""
from argparse import ArgumentParser
from collections import Counter, defaultdict
from pathlib import Path
from random import Random
from types import SimpleNamespace

from a13_response_junction import Fitch
from optimal import check
from u29_oracle import catalogue
from u29_region import combine, pair
from u30_account import Account
from u30_axis import exchange
from u30_filter import Screen
from u30_joint import BILL
from u30_oracle import decode
from u30_population import partition
from u30_report import check_turns
from u30_run import rates, rows
from u30_suffix import Chart, Refusal, expand, trace


def reject(f, *args):
    try:
        f(*args)
    except AssertionError:
        return
    raise AssertionError("accepted damaged control")


def small():
    rng = Random(305117)
    trials = evaluations = 0
    for n in range(3, 7):
        named = list(catalogue(n))
        for i in range(24):
            alphabet = [1] if i == 0 else [1, 2, 4, 8, 3, 6, 9, 12, 15]
            f = Fitch([[rng.choice(alphabet) for _ in range(n+1)] for _ in range(8)])
            r = SimpleNamespace(size=n, all=(1 << n)-1, f=f, above=f.leaves[0],
                                tips={b: v for b, v in f.leaves.items() if b}, offset=17)

            def score(t):
                if len(t) == 1:
                    return r.tips[t[0]], 0
                return combine(f, score(t[1]), score(t[2]))

            r.price = lambda t: combine(f, score(t), (r.above, r.offset))[1]
            truth = {t: r.price(t) for t in named}
            best = min(truth.values())
            targets = {t for t, v in truth.items() if v == best}
            # Constrain the root to disjoint alternatives without relying
            # on subset split enumeration in the unrestricted recursion.
            families = [[(r.all,)], [pair((j,), (r.all ^ j,)) for j in range(1, r.all//2+1)]]
            for cls in (Screen, Chart):
                for domains in families:
                    chart = cls(r, best, 100000)
                    roots, price, tree = chart.solve(domains)
                    check(price == best and tree in targets and expand(*trace(roots), r.all) == targets,
                          "lost named result")
                    trials += 1
            evaluations += len(truth)
    try:
        Screen(r, best, 1).solve([(r.all,)])
    except Refusal:
        pass
    else:
        raise AssertionError("unfunded closure")
    print("Exact controls", trials, "charts", evaluations, "named comparisons")


def damaged(w):
    base = Account("a", "m", "1", "x")
    reject(base.accept, Account("a", "m", "2", "x").address(), 1, 1)
    reject(base.accept, Account("a", "k", "1", "x").address(), 1, 1)
    reject(base.accept, base.address(), 2, 1)
    reject(decode, "7,3,6", 7)
    graph = [(1, 1, 1, "-"), (2, 2, 1, "-"), (3, 3, 1, "1/2")]
    reject(expand, graph, "3,3", 3)
    reject(expand, graph, "3", 7)
    reject(expand, graph+graph[-1:], "3", 3)
    reject(expand, graph+[(4, 4, 1, "-")], "3", 3)
    reject(expand, graph[:2]+[(3, 3, 2, "1/2")], "3", 3)
    reject(expand, [(1, -1, 1, "-")], "1", 1)
    reject(expand, graph[:2]+[(3, 3, 1, "1/1")], "3", 3)
    reject(expand, graph[:2]+[(3, 3, 1, "1/3")], "3", 3)
    reject(expand, graph[:2]+[(3, 3, 2, "1/2,2/1")], "3", 3)
    r = rows(w/"inputs.tsv")[0]
    traj = rows(w/"turns.tsv")[:144]
    times = rows(w/"timing.tsv")[:144]
    policy, learnt = traj[0]["policy"], rates()
    check_turns(r, policy, traj, times, learnt)
    for k, v in (("parent", "-"), ("action", "G"), ("work", "0"), ("rate_P", "9"),
                 ("frontier", "0"), ("upper", "0")):
        bad = traj.copy()
        bad[1] = dict(traj[1], **{k: v})
        reject(check_turns, r, policy, bad, times, learnt)
    reject(check_turns, r, policy, traj, times[:1]*len(times), learnt)
    print("Rejected 20 damaged transactions, grammars and accounts")


def proof_controls(src):
    seed = {r["rank"]: r for r in rows(src/"leaders/u30-leaders.tsv") if r["arm"] == "seed"}
    for r in seed.values():
        partition(r)
    reject(partition, dict(seed["1241"], complete="1"))
    reject(partition, dict(seed["163"], pending="0", open="0", complete="1"))
    reject(partition, dict(seed["1475"], point="0"))
    reject(partition, dict(seed["1155"], carried="1"))
    reject(partition, dict(seed["891"], spent="0"))
    print("Rejected five damaged seed partitions")


def symbolic(src):
    # Rebuild the priced boundary directly from compressed messages.
    boundary = {}
    for z in rows(src/"walk/messages.tsv"):
        profiles = [int(x, 16) for x in z["tips"].split(",")]
        boundary[z["region"]] = int(z["above"], 16), {1 << j: p for j, p in enumerate(profiles)}
    meta = {r["region"]: r for r in rows(src/"walk/inputs.tsv")}
    truth = {r["region"]: r for r in rows(src/"walk/u30-oracle.tsv")}
    outputs = defaultdict(list)
    for r in rows(src/"suffix/dag.tsv"):
        outputs[r["region"], r["arm"]].append((int(r["node"]), int(r["mask"]), int(r["count"]), r["edges"]))
    tested = Counter()
    families = {}
    for r in rows(src/"suffix/u30-suffix.tsv"):
        name, arm = r["region"], r["arm"]
        info = meta[name]
        charges = sum(int(r[k]) for k in ("prefix", "outside", "products", "checks", "verify"))
        check(charges == int(r["spent"]) <= 216*int(info["quota"]), "overdrawn closure")
        if r["status"] == "refused":
            check(r["count"] == r["champion"] == "-", "published partial")
            continue
        tree_set = expand(outputs.pop((name, arm)), r["roots"], (1 << int(info["size"]))-1)
        price = int(truth[name]["best"])
        check(price == int(r["price"]) and len(tree_set) == int(r["count"]) == int(truth[name]["optima"]),
              "wrong size")
        above, tips = boundary[name]
        f = Fitch([[1]]*(int(info["columns"])+1))

        def visit(t):
            if len(t) == 1:
                return tips[t[0]], 0
            return combine(f, visit(t[1]), visit(t[2]))

        check(all(combine(f, visit(t), (above, int(info["offset"])))[1] == price for t in tree_set),
              "mispriced member")
        check(families.setdefault(name, tree_set) == tree_set, "wrong optimal names")
        tested[arm] += 1
    check(not outputs, "unused grammar")
    print("Full symbolic families", tested.total())
    return families


def joined(src, families, data=None):
    dags = defaultdict(list)
    for r in rows(src/"joint/dag.tsv"):
        dags[r["region"]].append((int(r["node"]), int(r["mask"]), int(r["count"]), r["edges"]))
    truth = {r["region"]: r for r in rows(src/"walk/u30-oracle.tsv")}
    inputs = {r["region"]: r for r in rows(src/"walk/inputs.tsv")}
    records = rows(src/"joint/u30-joint.tsv")
    check(len(records) == len(truth) == 24, "missing joint window")
    if data:
        from u30_window import regions
        physical = iter(regions(data))
    for r in records:
        name = r["region"]
        row = truth.pop(name)
        if data:
            window = next(physical)
            check(window.name == name, "wrong exterior")
        cost = sum(int(r[k]) for k in ("physical setup "+BILL+" return").split())
        check(cost == int(r["total"]) <= 216*int(inputs[name]["quota"]), "joint bill")
        if r["status"] == "refused":
            check(r["roots"] == "-" and r["nodes"] == "0", "partial install")
            continue
        bit = int(r["direction"])
        check(r["status"] == "complete" and r["strict"] == "0" and
              (bit == 0 or bit > 0 and bit.bit_count() == 1 and bit < 1 << int(inputs[name]["size"])),
              "unknown status or orientation")
        lines = dags.pop(name)
        check(len(lines) == int(r["nodes"]) and sum(t[3].count("/") for t in lines) == int(r["edges"]),
              "damaged joint grammar")
        winners = {exchange(t, bit) for t in expand(lines, r["roots"], (1 << int(inputs[name]["size"]))-1)}
        score = int(row["best"])
        check(r["lower"] == r["score"] == row["best"] and r["known"] == r["upper"] == row["optima"]
              and len(winners) == int(row["optima"]), "joint oracle")
        champion = decode(r["champion"], (1 << int(inputs[name]["size"]))-1)
        check(champion in winners and families.get(name, winners) == winners, "joint family changed")
        if data:
            check(window.full(champion) == score and all(window.price(t) == score for t in winners),
                  "foreign joint winner")
    check(not dags and not truth, "unused joint output")
    print("Joint outputs checked", len(records))


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("unified", type=Path)
    p.add_argument("--graft", type=Path)
    a = p.parse_args()
    small()
    damaged(a.unified/"walk")
    proof_controls(a.unified)
    joined(a.unified, symbolic(a.unified), a.graft)
