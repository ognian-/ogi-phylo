"""Exploratory observations for the second allocation after one common first.

Vary what the allocator learns after the same purchased first intervention.
Each admissible observation can select one more response representative. This
is a descriptive two-call comparison without a budget or deployment claim.
"""

import argparse
from pathlib import Path

import numpy as np

from adapt_fresh import SEED
from adapt_grade import PANELS, cross_check
from diverge_donor import scenarios
from diverge_labels_prefix import named_topology
from flow_lineage import topology
from frontier_actions import digest, ledger, read, require, table
from frontier_trials import data
from geo_hull import Messages
from realize_geometry import literal, pool, rights
from survive_predict import ALL, read_rows


def signals(code, path, context, donor):
    part, bits, genome = donor
    old = context.get((part, genome), 0)
    added = rights(bits) & ~old
    slots = tuple(i for i in range(8) if added & (3 << (2 * i)))
    trace = tuple(map(int, path))
    labels = {
        "none": (),
        "arrival": (int(path[0]),),
        "trajectory": trace,
        "winner": (int(code),),
        "partition": (part,),
        "alias": (part, bool(old)),
        "count": (part, len(slots)),
        "partition_and_trace": (part, trace),
        "alias_and_trace": (part, bool(old), trace),
        "count_and_trace": (part, len(slots), trace),
        "slots_and_trace": (part, slots, trace),
        "slots": (part, slots),
        "rights": (part, added),
        "parent_product": (part, old, added),
        "donor": donor,
    }
    return labels


def observe(plan, folder, frozen, codes, slate, jobs):
    case = frozen["case"]
    name = frozen["queue"]["single"][0]
    first = ALL.index(name)
    job = plan["jobs"][case + "/" + name]
    x = data(f"literal-{SEED}/{case}")

    def decode(path):
        return literal(Path(path).read_bytes(), x)

    prefix = list(map(decode, job["prefix"]))
    context = pool(prefix + list(map(decode, job["actions"])))
    donor = decode(job["next"])
    actual = (donor.r, donor.bits, donor.genome)
    rows = [(r, b, g) for r, b, g, *_ in scenarios(prefix, Messages(x))]
    candidates = [i for i, a in enumerate(rows) if a == actual]
    require(candidates, "actual donor outside support")
    values = np.asarray(frozen["scores"], dtype=np.int64)
    index = candidates[0]
    require(
        all(np.array_equal(values[i], values[index]) for i in candidates),
        "inconsistent donor identities",
    )
    run = folder / "actions/held/runs" / case / name / "run"
    entry = [e for e in ledger(run) if e["event"] == "commit"][-5]
    witness = run / entry["snapshot"] / "witness.pb"
    branch = slate[name]
    require(
        digest(witness) == branch["arrival_sha"]
        and topology(witness.read_bytes())[1]
        == named_topology(x, int(codes[index, first])),
        "changed arrival winner",
    )
    # Only the first branch contributes an observation. Later branches
    # supply outcomes, including any divergence from the frozen model.
    observed = [
        int(branch["arrival"]),
        *[int(branch[f"search{p}"]) for p in range(1, 4 // jobs + 1)],
    ]
    require(
        list(values[index, first, ::jobs]) == observed, ("first trajectory", case, name)
    )
    probes = [
        signals(codes[i, first], values[i, first, ::jobs], context, d)
        for i, d in enumerate(rows)
    ]
    return probes, first, index, values[:, :, -1]


def allocate(weights, scores, first, order, partition):
    """Integer upper envelope of *savings* for each observation class."""
    groups = {}
    for i, signal in enumerate(partition):
        groups.setdefault(signal, []).append(i)
    delta = np.maximum(0, scores[:, first, None] - scores)
    picks = np.full(len(weights), first, dtype=int)
    for indices in groups.values():
        gains = weights[indices] @ delta[indices]
        candidate = max(order, key=gains.__getitem__)
        if gains[candidate] > 0:
            picks[indices] = candidate
    value = np.minimum(scores[:, first], scores[np.arange(len(weights)), picks])
    require(np.all(value >= scores.min(1)), "invalid selected prices")
    return (
        picks,
        int(weights @ (value - scores.min(1))),
        int(weights @ (picks != first)),
        len(groups),
    )


def evaluate(f, slate, probes, first, index, v):
    weights = np.asarray(f["weights"], dtype=np.int64)
    order = [ALL.index(a) for a in f["queue"]["response"]]
    result = {}
    score = np.array([int(slate[a]["literal"]) for a in ALL])
    for key in probes[0]:
        labels = [r[key] for r in probes]
        picks, regret, extras, size = allocate(weights, v, first, order, labels)
        second = picks[index]
        realized = int(min(score[first], score[second]))
        result[key] = {
            "case": f["case"],
            "signal": key,
            "groups": size,
            "retained": labels.count(labels[index]),
            "projected_loss_120": regret,
            "projected_extra_120": extras,
            "first": ALL[first],
            "second": ALL[second] if second != first else "",
            "called": 1 + int(second != first),
            "score": realized,
            "loss": realized - int(score.min()),
        }
    for fine, coarse in (
        ("donor", "parent_product"),
        ("parent_product", "rights"),
        ("rights", "slots"),
        ("slots", "count"),
        ("count", "partition"),
        ("alias", "partition"),
        ("trajectory", "arrival"),
        ("winner", "trajectory"),
        ("count_and_trace", "count"),
        ("partition_and_trace", "trajectory"),
        ("partition_and_trace", "partition"),
        ("alias_and_trace", "partition_and_trace"),
        ("alias_and_trace", "alias"),
        ("count_and_trace", "partition_and_trace"),
        ("slots_and_trace", "count_and_trace"),
        ("slots_and_trace", "slots"),
    ):
        require(
            result[fine]["projected_loss_120"] <= result[coarse]["projected_loss_120"],
            "information nesting",
        )
    require(result["donor"]["projected_loss_120"] == 0, "missed simulated minimum")
    return list(result.values())


def analyze(q, panel, check):
    path = q / "schedule" / panel
    plan = read(q / "fresh/actions/held/PLAN.json")
    forecasts = read(q / "schedule/forecast.json")
    codes = cross_check(q, forecasts)
    names = PANELS[panel]
    results = []
    by = {
        (r["case"], r["candidate_id"]): r for r in read_rows(path / "actions/held.tsv")
    }
    for i, case in enumerate(names):
        f = forecasts[i]
        slate = {a: by[case, a] for a in ALL}
        result = evaluate(
            f,
            slate,
            *observe(plan, path, f, codes[i], slate, 1 if panel == "oracle" else 2),
        )
        results.extend(result)
    summary = []
    for signal in dict.fromkeys(r["signal"] for r in results):
        rows = [r for r in results if r["signal"] == signal]
        summary.append(
            {
                "signal": signal,
                **{
                    k: sum(r[k] for r in rows)
                    for k in (
                        "groups",
                        "retained",
                        "projected_loss_120",
                        "projected_extra_120",
                        "called",
                        "score",
                        "loss",
                    )
                },
                "missed": sum(r["loss"] > 0 for r in rows),
            }
        )
    table(path / "adapt_signals.tsv", results, check)
    table(path / "adapt_signal_summary.tsv", summary, check)
    print(panel, "signals", len(results))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--panels", nargs="+", choices=PANELS, default=PANELS)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    for p in args.panels:
        analyze(args.archive.resolve(), p, args.check)
