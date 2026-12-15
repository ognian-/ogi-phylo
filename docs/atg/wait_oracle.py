"""Measure native neutral-contact choices on the archived first-route grammars."""

import argparse
import csv
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from itertools import combinations, product, zip_longest
from pathlib import Path

from expand_generated import digest, native, observe, partition, require
from rank_oracle import KEYS, basis, fields, read, save
from retention_oracle import SEED, execute
from temporal_probes import ARCHIVE, lineage, mix, table

ROOT = ARCHIVE.parents[1] / "atg-rank.Q7xS7tXe/oracle"
PINS = {
    "sources.tsv": "81719258c14664e1ced17721d86b62c0c1d51df23f084dd63a5de6fd834c5818",
    "plan.json": "f543984ebc4486734a6554d445d87616658d1a3791f767cd3fc25eb1b840406f",
}
LIMIT = 12_000_000
PANEL = 8


def archive():
    for name, pin in PINS.items():
        require(digest(ROOT / name) == pin, name)
    with (ROOT / "sources.tsv").open() as f:
        sources = list(csv.DictReader(f, delimiter="\t"))
    require([r["case"] for r in sources] == KEYS, "unexpected menu")
    original = read(ROOT / "plan.json")["files"]
    return [(r["case"], r, original[r["case"]]) for r in sources]


def restore(entry):
    key, menu, pins = entry
    folder = ROOT / key / "votes"
    inputs = [
        folder / "source.pb",
        *(folder / f"donor-{i:06}.pb" for i in range(len(pins) - 1)),
    ]
    require([digest(f) for f in inputs] == pins, key)
    paths, route, _, case, o, metadata = basis(folder, inputs, key)
    fields(menu, {k: str(v) for k, v in metadata.items()}, key)
    require(route["incumbent"] == o.base, key)
    labels = {
        "reference": native(paths[0]).reference.decode(),
        "leaves": {n: s.decode() for n, s in case["leaves"].items()},
    }
    return paths, labels, o, lineage(case)[1]


def select_hub(o):
    """Enumerate all ordered pairs directly, including zero singletons."""

    def score(h):
        gains = [o.cost(h) - o.cost(h, a) for a in o.marks if a != h]
        lift = sum(
            max(0, o.cost(h) + o.cost(a) - o.base - o.cost(h, a))
            for a in o.marks
            if a != h
        )
        return lift, sum(g > 0 for g in gains), sum(gains), -h

    _, votes, _, negative = max(map(score, o.marks), default=(0, 0, 0, 0))
    return -negative if votes else None


def census(key, o):
    h = select_hub(o)
    flat = [a for a in o.marks if o.cost(a) == o.base]
    triples = [
        s
        for s in combinations(flat, 3)
        if all(o.cost(*t) == o.base for t in combinations(s, 2))
    ]
    record = {
        "case": key,
        "trees": len(o.lookup),
        "marks": len(o.marks),
        "baseline": o.base,
        "exchange": o.best,
        "hub": h,
        "flat": len(flat),
        "flat_triples": len(triples),
        "strict_triples": sum(o.cost(*t) < o.base for t in triples),
        "possible": sum(t in o.exact for t in triples),
        "triple_best": min((o.cost(*t) for t in triples), default=o.base),
    }
    for k in (1, 2, 3, 4):
        record[f"through{k}"] = min(v for s, v in o.exact.items() if len(s) <= k)
    return record


def layout(o, ids):
    """Use named partitions, slot indices and ordinary local contact IDs."""
    roots = {}
    for t, (_, s, v, _) in o.lookup.items():
        if not s:
            p = partition(t)
            roots[p] = min(roots.get(p, v), v)
    order = sorted(
        {p for p, _, _ in ids}, key=lambda p: (p not in roots, roots.get(p, 0), p)
    )
    flat = {}
    for a, (p, j, _) in enumerate(ids):
        if o.cost(a) == o.base:
            flat.setdefault((p, j), []).append(a)
    candidates = sorted(group[0] for group in flat.values())
    same = []
    rotated = []
    for parent in order:
        local = [i for i in candidates if ids[i][0] == parent]
        triples = list(combinations(local, 3))
        same.extend(triples)
        # Offline only. Visit every slot triple once before trying the
        # next child combination, exhaust this parent before moving on.
        assignments = [product(*(flat[ids[a][:2]] for a in t)) for t in triples]
        for sweep in zip_longest(*assignments):
            rotated.extend(t for t in sweep if t is not None)
    common = set(same)
    blind = list(combinations(candidates, 3))
    # Mixed pass scans the common-parent entries again but skips their price.
    mixed = [s if s not in common else None for s in blind]
    return same + mixed, blind, rotated + mixed


def probes(o, packets, limit):
    if not limit:
        return []
    trials = []
    for t in packets[: 64 + 128 * limit]:
        if t is not None and all(
            o.cost(*pair) == o.base for pair in combinations(t, 2)
        ):
            trials.append([*t, o.cost(*t)])
            if len(trials) >= limit:
                break
    return trials


def panels(o, ids, h, cap, mode, seed):
    if h is None:
        return [], [], []
    valid = [i for i in o.marks if i != h]
    voters = sorted(
        (i for i in valid if o.cost(h, i) < o.cost(h)), key=lambda i: (o.cost(h, i), i)
    )
    zero = [i for i in valid if o.cost(h, i) == o.cost(h)]
    slots = {i: ids[i][:2] for i in o.marks}
    eligible = {slots[i] for i in zero} - {slots[h]}
    reserve = 0 if mode == "positive" else min(2, len(eligible))
    if mode == "vacant":
        reserve = min(reserve, max(0, cap - len(voters)))
    kept = voters[: cap - reserve]
    if mode == "random":
        return kept, sorted(zero, key=lambda i: (mix(seed ^ i), i))[:reserve], zero
    taken = []
    unused = eligible - {slots[i] for i in kept}

    def priority(i):
        unrelated = mode in ("slots", "vacant") and ids[i][0] != ids[h][0]
        return unrelated, slots[i] not in unused, i

    for i in sorted(zero, key=priority):
        if len(taken) == reserve:
            break
        if slots[i] in eligible:
            taken.append(i)
            eligible.remove(slots[i])
    return kept, taken, zero


def panel_price(o, h, selected):
    if h is None:
        return None
    ids = set(selected)
    return min(
        v
        for m, v in o.exact.items()
        if len(m) - (h in m) <= 3 and all(i == h or i in ids for i in m)
    )


def blind_prices(o, ids, h, base):
    """Exhaust every choice with the same positive prefix and reserve count."""
    if h is None:
        return {
            "pool": 0,
            "uniform_sum": base,
            "uniform_n": 1,
            "best_fill": base,
            "best_ways": 1,
            "better": 0,
        }
    positives, reserved, zero = panels(o, ids, h, PANEL, "slots", SEED)
    values = Counter()
    admitted = set(positives) | {h}
    # A priced support needs at most two of the reserved contacts.
    needed = {}
    for m, cost in o.exact.items():
        if len(m) - (h in m) > 3 or cost >= base:
            continue
        missing = tuple(i for i in m if i not in admitted)
        if all(i in zero for i in missing) and len(missing) <= len(reserved):
            needed[missing] = min(cost, needed.get(missing, base))
    for pair in combinations(zero, len(reserved)):
        best = min(
            needed.get(k, base)
            for r in range(len(pair) + 1)
            for k in combinations(pair, r)
        )
        values[best] += 1
    return {
        "pool": len(zero),
        "uniform_sum": sum(k * n for k, n in values.items()),
        "uniform_n": sum(values.values()),
        "best_fill": min(values),
        "best_ways": values[min(values)],
        "better": sum(v for k, v in values.items() if k < base),
    }


def estimate(o, ids, h, base, mode, seed, trials):
    kept, taken, _ = panels(o, ids, h, PANEL, mode, seed)
    slots = kept + taken
    price = panel_price(o, h, slots)
    best, winner, triple = base, "base", None
    if price is not None and price < best:
        best, winner = price, "panel"
    for j, (*_, value) in enumerate(trials):
        if value < best:
            best, winner, triple = value, "triple", j
    hub_cost = o.cost(h) if h is not None else None
    others = [i for i in o.marks if h is not None and i != h]
    return {
        "mode": mode,
        "hub": h,
        "hub_cost": hub_cost,
        "votes": sum(o.cost(h, i) < hub_cost for i in others),
        "lift": sum(
            max(0, hub_cost + o.cost(i) - o.cost(h, i) - o.base) for i in others
        ),
        "panel": slots,
        "positive": len(kept),
        "zero": len(taken),
        "panel_total": price,
        "base_total": base,
        "total": best,
        "trials": trials,
        "winner": winner,
        "triple": triple,
    }


def packet_cost(o, tests):
    return min((c for _, _, _, c in tests), default=o.base)


def admissible_witness(record, marks):
    if record["winner"] == "base":
        return len(marks) <= 2
    if record["winner"] == "triple":
        return tuple(record["trials"][record["triple"]][:3]) == marks
    others = set(marks) - {record["hub"]}
    return len(others) <= 3 and others <= set(record["panel"])


def check_neutral(o, ids, facts, packets, folder, result, mode, seed, n, actual):
    trials = probes(o, packets, n)
    estimate_row = estimate(o, ids, facts["hub"], facts["through2"], mode, seed, trials)
    if not n:
        scanned = 0
    elif len(trials) == n:
        scanned = packets.index(tuple(trials[-1][:3])) + 1
    else:
        scanned = min(len(packets), 64 + 128 * n)
    q = result["neutral"]
    fields(
        q,
        {**estimate_row, "scanned": scanned, "truncated": False, "stop": "complete"},
        folder,
    )
    require(
        q["work"] == q["selection_work"] + q["triple_work"] + q["panel_work"], folder
    )
    require(q["complete"] and q["total"] == result["total"], folder)
    require(
        tuple(q["marks"]) == actual and admissible_witness(estimate_row, actual), folder
    )
    require(o.exact[actual] == q["total"], folder)
    trace = read(folder / "trace.json")
    require(trace["neutral"] == q, folder)
    return {
        "winner": q["winner"],
        "panel": ",".join(map(str, q["panel"])),
        "trial": q["triple"],
        "trial_count": len(trials),
        "trials_improving": sum(t[3] < o.base for t in trials),
        "trials_feasible": sum(tuple(t[:3]) in o.exact for t in trials),
        "panel_total": q["panel_total"],
        "reserved": q["zero"],
        **{k: q[k] for k in ("panel_work", "selection_work", "triple_work", "scanned")},
        "reserved_used": len(set(q["panel"][q["positive"] :]) & set(actual)),
        "hub_used": int(q["hub"] in actual),
    }


def designs(key):
    for control in ("base", "wide", "exchange"):
        yield control, None, SEED, 0, LIMIT
    for mode in ("positive", "slots", "random"):
        for n in (0, 4):
            yield f"{mode}-{n}", mode, SEED, n, LIMIT
    for j in range(1, 8):
        yield f"random-0-{j}", "random", SEED + j, 0, LIMIT
    if key.startswith("control-"):
        for n in (8, 64):
            yield f"slots-{n}", "slots", SEED, n, 100_000_000


def evaluate(entry, out, binary):
    key = entry[0]
    paths, labels, o, ids = restore(entry)
    facts = census(key, o)
    same, blind, rotated = layout(o, ids)
    h = facts["hub"]
    base = facts["through2"]
    facts.update(blind_prices(o, ids, h, base))
    old = estimate(o, ids, h, base, "old", SEED, [])
    # Can either extra contact actually occur on a tree with the hub?
    for name in ("old", "slots", "random"):
        _, reserved, _ = panels(o, ids, h, PANEL, name, SEED)
        facts[name + "_feasible"] = sum(
            tuple(sorted((h, z))) in o.exact for z in reserved
        )
        facts[name + "_local"] = sum(ids[h][0] == ids[z][0] for z in reserved)
    facts["vacant"] = estimate(o, ids, h, base, "vacant", SEED, [])["total"]
    facts["global_slots"] = old["total"]
    facts["global_menu"] = ",".join(map(str, old["panel"]))
    for label, choices in (("ordered", same), ("global", blind), ("rotate", rotated)):
        test = probes(o, choices, len(choices))
        facts[label + "_first"] = next(
            (i + 1 for i, t in enumerate(test) if t[-1] < o.base), None
        )
        for k in (4, 8, 16, 32, 64):
            facts[label + "_price" + str(k)] = packet_cost(o, probes(o, choices, k))
    folder = out / key
    if binary:
        folder.mkdir()
    rows = []
    for tag, mode, seed, n, budget in designs(key):
        dest = folder / tag
        args = ["--root-work", str(budget)]
        if mode:
            args.extend(
                [
                    "--neutral-mode",
                    mode,
                    "--neutral-panel",
                    str(PANEL),
                    "--neutral-triples",
                    str(n),
                    "--seed",
                    str(seed),
                ]
            )
        elif tag == "wide":
            args.extend(["--root-expand", "65536"])
        r = execute(binary, paths, dest, args, exchange=tag == "exchange")
        require(r["work"] <= budget and r["scope"] == "witness_only", dest)
        require(r["verified"], (dest, r["stop"], r.get("neutral")))
        _, m, total, ua = observe(dest / "witness.pb", o.lookup, labels)
        fields(r, {"total": total, "ua": ua}, dest)
        require(o.best <= total <= o.base, dest)
        if tag == "exchange":
            require(total == o.best, dest)
        details = (
            check_neutral(o, ids, facts, same, dest, r, mode, seed, n, m)
            if mode
            else {}
        )
        rows.append(
            {
                "case": key,
                "tag": tag,
                "limit": budget,
                "work": r["work"],
                "total": total,
                "ua": ua,
                "cost_vs_degree2": total - base,
                "saved": o.base - total,
                "gap": total - o.best,
                "marks": ",".join(map(str, m)),
                **details,
            }
        )
    return facts, rows


def summary(cases, records):
    exact = {c["case"]: c for c in cases}
    costs = {(r["case"], r["tag"]): r["total"] for r in records}
    for group in ("all", "prior", "stress", "asym", "control"):
        for tag in dict.fromkeys(r["tag"] for r in records):
            rows = [
                r
                for r in records
                if r["tag"] == tag
                and (group == "all" or r["case"].startswith(group + "-"))
            ]
            if not rows:
                continue
            release = {}
            for comparator in ("positive-0", "base", "wide"):
                diff = [r["total"] - costs[r["case"], comparator] for r in rows]
                release[comparator + "_wins"] = sum(x < 0 for x in diff)
                release[comparator + "_losses"] = sum(x > 0 for x in diff)
            totals = {
                k: sum(r.get(k, 0) for r in rows)
                for k in (
                    "saved",
                    "work",
                    "selection_work",
                    "panel_work",
                    "triple_work",
                    "trial_count",
                    "trials_feasible",
                    "trials_improving",
                    "reserved",
                    "reserved_used",
                    "hub_used",
                )
            }
            yield {
                "group": group,
                "tag": tag,
                "n": len(rows),
                "gain2": -sum(r["cost_vs_degree2"] for r in rows),
                "attain4": sum(
                    r["total"] == exact[r["case"]]["through4"] for r in rows
                ),
                "optimal": sum(r["gap"] == 0 for r in rows),
                "triple_wins": sum(r.get("winner") == "triple" for r in rows),
                **totals,
                **release,
            }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    opt = parser.add_mutually_exclusive_group(required=True)
    opt.add_argument("--binary", type=Path)
    opt.add_argument("--check", action="store_true")
    parser.add_argument("--workers", type=int, choices=(1, 2), default=2)
    args = parser.parse_args()
    out = args.out.resolve()
    binary = args.binary.resolve() if args.binary else None
    if binary:
        out.mkdir(exist_ok=True)
    entries = archive()
    manifest = out / "plan.json"
    pin = digest(binary) if binary else read(manifest)["binary"]
    save(
        manifest,
        {
            "binary": pin,
            "driver": digest(Path(__file__)),
            "sources": PINS,
            "panel": PANEL,
            "cases": KEYS,
            "arms": [list(x) for x in designs("prior-000")],
            "extra_controls": [
                list(x) for x in designs("control-000") if x[-1] > LIMIT
            ],
        },
        args.check,
    )
    cases = []
    rows = []
    with ThreadPoolExecutor(max_workers=args.workers) as executor:
        for i, (facts, results) in enumerate(
            executor.map(lambda e: evaluate(e, out, binary), entries), 1
        ):
            cases.append(facts)
            rows.extend(results)
            if i % 10 == 0:
                print(i, "pools checked", flush=True)
    if binary:
        require(digest(binary) == pin, "changed binary")
    table(out / "exact.tsv", cases, args.check)
    table(out / "calls.tsv", rows, args.check)
    table(out / "summary.tsv", list(summary(cases, rows)), args.check)
    print(len(cases), "pools", len(rows), "processes checked")


if __name__ == "__main__":
    main()
