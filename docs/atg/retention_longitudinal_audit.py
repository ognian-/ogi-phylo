"""Audit RUNS/founder/arm/{RESULT.json,LEDGER.jsonl} without rerunning search.

Usage: python3 -B docs/atg/retention_longitudinal_audit.py RUNS --out audit.json

Read only complete joint runs. The JSON reports per-run retention actions,
transition counts, and comparisons of every pair of arms within each founder.
'contested' means at least two eligible marks. A checked transition requires a
verified retained literal, its matching profile and an accepted, exact writer
commit. 'proved' additionally requires a verified proof bound to that very
snapshot. A later bound or a pending admission never supplies such evidence.
Results and any saved replay reports are cross-checked, not re-proved. For
independent bound verification use tools/larch3_joint_replay.py.

Match on decision index and completed searches. A matched prefix requires
identical pre-action source and witness bytes, controller and action-owner
literal pins, common observation/reference basis and seed, plus the same
earlier actions. Commit envelopes and each member hash are checked from disk.
A matched prefix does not prove equal hidden controller state, elapsed time,
or exposure to future actions. Pair counts share founders.

For unequal bytes compare vertex-labelled directed DAGs, retaining every
child group and shared vertex. Ignore node/edge IDs and slot numbering, and
allow permutation of records. 'same_graph' means an explicit bijection also
preserves edge payloads, names and reference metadata. 'payload_only' means
the unlabelled production graph with named leaves matches but edge payloads
or metadata differ. 'different_graph' has a distinguishing invariant even
after dropping those payloads. Residual symmetries can yield 'unresolved'.
Opaque mutation submessages are compared verbatim. These checks do not prove
equal languages across different graphs or mathematical collision freedom.
"""

import argparse
import gzip
import json
import sys
from collections import Counter, defaultdict, deque
from hashlib import sha256
from itertools import combinations
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [
    str(ROOT / "tools"),
    str(ROOT / "tests/app368"),
    str(ROOT / "tests/topology_certify"),
]
import larch3_joint_replay as replay
from io_cli_oracle import fields
from repl import native_productions, replay_literal_pin

require = replay.require


def digest(obj):
    # Only nested tuples of integers and bytes enter graph hashes.
    return sha256(repr(obj).encode()).digest()


def decode(raw):
    """Keep distinct physical vertices, including identical subderivations."""
    nodes, slots, meta = {}, defaultdict(lambda: defaultdict(list)), []
    for tag, data in fields(
        gzip.decompress(raw) if raw.startswith(b"\x1f\x8b") else raw
    ):
        if tag == 2:
            attrs = list(fields(data))
            node = dict(attrs).get(1, 0)
            require(node not in nodes, "duplicate DAG node")
            nodes[node] = tuple(sorted(x for x in attrs if x[0] != 1))
        elif tag == 1:
            attrs = list(fields(data, edge=True))
            e = dict(attrs)
            payload = tuple(sorted(x for x in attrs if x[0] > 4))
            slots[e.get(2, 0)][e.get(3, 0)].append((e.get(4, 0), payload))
        else:
            meta.append((tag, data))
    incoming = Counter(
        c for groups in slots.values() for g in groups.values() for c, _ in g
    )
    require(
        nodes and slots.keys() <= nodes.keys() and incoming.keys() <= nodes.keys(),
        "bad edges",
    )
    ready = deque(nodes.keys() - incoming.keys())
    require(len(ready) == 1, "missing or ambiguous UA")
    order = []
    while ready:
        v = ready.popleft()
        order.append(v)
        for group in slots[v].values():
            for child, _ in group:
                incoming[child] -= 1
                if not incoming[child]:
                    ready.append(child)
    require(len(order) == len(nodes), "cycle in DAG")
    return nodes, slots, order, tuple(sorted(meta))


def fingerprint(nodes, slots, order, meta, labelled):
    def group(edges, keys):
        return tuple(
            sorted((keys[c], payload if labelled else ()) for c, payload in edges)
        )

    def vertex(v, keys):
        return nodes[v], tuple(sorted(group(g, keys) for g in slots[v].values()))

    down, colors, parents = {}, {}, defaultdict(list)
    for v in reversed(order):
        down[v] = digest(vertex(v, down))
    for v in order:
        colors[v] = digest((down[v], tuple(sorted(parents[v]))))
        for g in slots[v].values():
            context = digest(group(g, down))
            for child, payload in g:
                parents[child].append((colors[v], context, payload if labelled else ()))
    # Ties are broken by arbitrary vertex IDs only to *try* a bijection.
    # A failed attempt is not evidence that the graphs differ.
    ranks = {v: i for i, v in enumerate(sorted(order, key=lambda v: (colors[v], v)))}

    def signature(keys):
        return digest(
            (
                meta if labelled else (),
                tuple(sorted((keys[v], vertex(v, keys)) for v in order)),
            )
        )

    return signature(colors), signature(ranks)


def compare_files(a, b, cache):
    if a[0] == b[0]:
        return "identical_bytes"
    for pin, path in (a, b):
        if pin not in cache:
            raw = path.read_bytes()
            require(sha256(raw).hexdigest() == pin, "snapshot file changed")
            graph = decode(raw)
            cache[pin] = tuple(
                fingerprint(*graph, labelled) for labelled in (False, True)
            )
    (sa, ma), (pa, ia) = cache[a[0]]
    (sb, mb), (pb, ib) = cache[b[0]]
    if ia == ib:
        return "same_graph"
    if sa != sb:
        return "different_graph"
    if ma == mb and pa != pb:
        return "payload_only"
    return "unresolved"


def replay_check(path, summary, bindings):
    for name in ("replay.json", "replay.stdout"):
        file = path / name
        if not file.exists():
            continue
        r = replay.metadata(file.read_bytes())
        keys = (
            *replay.PINS,
            "lower_bound",
            "upper_bound",
            "gap",
            "status",
            "globally_optimal",
        )
        require(
            all(r[k] == summary[k] for k in keys)
            and r["proofs"] == len(summary["proofs"]),
            "replay summary differs",
        )
        evidence = {e["dir"]: e for e in r["evidence"]}
        require(set(evidence) == set(summary["proofs"]), "replay proof list differs")
        for proof, snap in bindings.items():
            e = evidence[proof]
            require(
                e["commit_sha256"] == snap["commit_sha256"]
                and e["source_file_sha256"] == snap["source_sha256"],
                "stale replay snapshot",
            )
        return True
    return False


def check_literal(path, pin):
    # Publication files have a fixed name. Never open profile-supplied paths.
    names, _, ref = native_productions(path)
    replay_literal_pin(
        path,
        {"witness_sha256": pin, "witness_pin_available": True},
        [v for v in names.values() if v],
        ref,
    )


def panel(path, e):
    if not e["complete"]:
        return None
    trace = replay.metadata((path / f"retain-{e['id']:06d}.json").read_bytes())
    for k in (
        "id",
        "epoch",
        "generation",
        "eligible",
        "mark",
        "rank",
        "hi",
        "lo",
        "baseline",
    ):
        require(e.get(k) == trace.get(k), f"retention detail differs at {k}")
    rights = sorted(
        (r["mark"], r["hi"], r["lo"])
        for r in trace["rights"]
        if r["cost"] == trace["baseline"]
    )
    require(len(rights) == e["eligible"], "wrong eligible count")
    if e["verified"]:
        require(
            (e["mark"], e["hi"], e["lo"]) in rights
            and e["total"] == e["baseline"] == e["forced_cost"],
            "retained contact is not neutral",
        )
    return digest(tuple(rights)).hex()


def inspect(path):
    with replay.directory(path) as fd:
        summary, verified, bindings, _, shared = replay.records(fd)
    require(shared, "expected shared grammar")
    pins = replay.identity(summary)
    checked = replay_check(path, summary, bindings)
    proofs = defaultdict(list)
    for proof, snap in bindings.items():
        proofs[snap["snapshot"]].append(proof)
    profiles, actions, admitted = {}, {}, set()
    retained, literals = {}, set()
    best = current = profile = None
    searches = 0
    with (path / "LEDGER.jsonl").open("rb") as stream:
        for line in stream:
            e = replay.metadata(line)
            event = e["event"]
            if event == "profile" and e["tree"]:
                require(replay.identity(e) == pins, "profile basis mismatch")
                profile = profiles[e["index"]] = e
                if e["kind"] == "retention":
                    i = len(actions) - 1
                    require(
                        i in actions and actions[i]["verified"] and i not in retained,
                        "orphan donor profile",
                    )
                    retained[i] = e["literal_sha256"]
                    check_literal(path / f"retain-{i:06d}.pb", retained[i])
                if best is None or profile["total"] < best["total"]:
                    best = profile
            elif event == "search":
                searches += 1
            elif event == "retention":
                i = e["id"]
                require(
                    i == len(actions)
                    and current
                    and all(
                        current[k] == e[k] for k in ("snapshot", "generation", "epoch")
                    ),
                    "stale retention parent",
                )
                owner = profiles[e["candidate"]]
                require(
                    e["incumbent"] == owner["total"] and e["searches"] == searches,
                    "retention owner or position differs",
                )
                actions[i] = {
                    "id": i,
                    "searches_before": searches,
                    "epoch": e["epoch"],
                    "generation": e["generation"],
                    "snapshot": e["snapshot"],
                    "source": current["source_sha256"],
                    "witness": current["witness_sha256"],
                    "committed_literal": current["literal"],
                    "committed_total": current["total"],
                    "best_literal": best["literal_sha256"],
                    "best_total": best["total"],
                    "owner_literal": owner["literal_sha256"],
                    "eligible": e["eligible"],
                    "complete": e["complete"],
                    "menu": panel(path, e),
                    "lineage": [e.get("hi"), e.get("lo")],
                    "contested": e["eligible"] >= 2,
                    "mark": e.get("mark"),
                    "rank": e.get("rank"),
                    "skipped": e.get("skipped", False),
                    "verified": e["verified"],
                    "stop": e.get("stop"),
                    "checked": False,
                    "proved": False,
                }
            elif event in ("commit", "pending"):
                if event == "commit":
                    require(
                        profile
                        and (profile["total"], profile["actual_ua"])
                        == (e["total"], e["ua"]),
                        "chart profile differs",
                    )
                    current = {**e, "literal": profile["literal_sha256"]}
                    pair = (e["witness_sha256"], current["literal"])
                    if pair not in literals:
                        check_literal(
                            path / e["snapshot"] / "witness.pb", current["literal"]
                        )
                        literals.add(pair)
                    if profile["total"] == best["total"]:
                        best = profile
                if e["reason"] != "retention":
                    continue
                i = e["retention"]
                require(
                    i in actions and i not in admitted and i == len(actions) - 1,
                    "unexpected retention commit",
                )
                admitted.add(i)
                a = actions[i]
                require(
                    a["verified"] and a["mark"] is not None, "unverified retained offer"
                )
                donor = profiles[e["donor"]]
                require(
                    donor["total"] == e["offered_total"]
                    and retained.get(i) == donor["literal_sha256"],
                    "offer differs from verified tree",
                )
                a.update(
                    admission=event,
                    accepted=e["accepted"],
                    donor=donor["literal_sha256"],
                )
                if event == "commit":
                    evidence = proofs[e["snapshot"]]
                    a.update(
                        post=e["snapshot"],
                        post_total=e["total"],
                        post_witness=e["witness_sha256"],
                        post_source=e["source_sha256"],
                        checked=e["accepted"],
                        proved=e["accepted"] and bool(evidence),
                        proofs=evidence,
                    )
    final = summary["best_checked"]
    require(
        final is None
        or (best["total"], best["literal_sha256"])
        == (final["TOTAL"], final["literal_sha256"]),
        "final controller best differs",
    )
    inputs = [
        sha256(f.read_bytes()).hexdigest()
        for f in [path / "source.pb", *sorted(path.glob("donor-*.pb"))]
    ]
    return {
        "founder": path.parent.name,
        "inputs": inputs,
        "arm": path.name,
        "pins": pins,
        "seed": summary["settings"]["seed"],
        "searches": searches,
        "proofs": len(verified),
        "replay_report": checked,
        "lower": summary["lower_bound"],
        "upper": summary["upper_bound"],
        "total": None if final is None else final["TOTAL"],
        "actions": list(actions.values()),
    }


def compare(root, x, y, cache):
    result = Counter(paired_runs=1)
    prefix = all(x[k] == y[k] for k in ("pins", "seed", "inputs"))

    def member(run, action, key):
        return action[key], root / run["arm"] / action["snapshot"] / (key + ".pb")

    for a, b in zip(x["actions"], y["actions"], strict=False):
        if a["searches_before"] != b["searches_before"]:
            prefix = False
            result["different_horizon"] += 1
            continue
        result["compared"] += 1
        src, wit = (
            compare_files(member(x, a, k), member(y, b, k), cache)
            for k in ("source", "witness")
        )
        result["source_" + src] += 1
        result["witness_" + wit] += 1
        equal = src == wit == "identical_bytes"
        if equal:
            result["same_snapshot_bytes"] += 1
        if wit == "identical_bytes" and src != "identical_bytes":
            result["same_witness_other_source"] += 1
            result["same_witness_source_" + src] += 1
        if a["best_literal"] != b["best_literal"]:
            result["different_controller_best"] += 1
        prefix = (
            prefix
            and equal
            and all(
                a[k] == b[k]
                for k in ("best_literal", "owner_literal", "epoch", "generation")
            )
        )
        if not prefix:
            continue
        result["matched_prefix"] += 1
        same_menu = a["menu"] is not None and a["menu"] == b["menu"]
        same_action = all(
            a.get(k) == b.get(k)
            for k in (
                "lineage",
                "mark",
                "skipped",
                "verified",
                "admission",
                "accepted",
                "donor",
            )
        )
        if same_menu:
            result["matched_menu"] += 1
            if a["contested"] and b["contested"]:
                result["matched_contested"] += 1
                if not same_action:
                    result["matched_contested_divergent"] += 1
                    if a["checked"] and b["checked"]:
                        result["divergent_both_checked"] += 1
                        if a["proved"] and b["proved"]:
                            result["divergent_both_proved"] += 1
        if not same_action:
            result["first_divergence"] += 1
        prefix = same_action and same_menu
    result["unpaired_actions"] += abs(len(x["actions"]) - len(y["actions"]))
    return result


def audit(root, schedule="all"):
    runs = []
    totals = Counter()
    pairs = defaultdict(Counter)
    indices = defaultdict(Counter)
    all_pairs = Counter()
    for founder in sorted(d for d in root.iterdir() if d.is_dir()):
        group = []
        cache = {}
        for file in sorted(founder.glob("*/RESULT.json")):
            # retention_trials names the between-search arms spread_*.
            spread = file.parent.name.startswith("spread_")
            if schedule != "all" and spread != (schedule == "spread"):
                continue
            try:
                run = inspect(file.parent)
            except Exception as exc:
                raise ValueError(f"{file.parent}: {exc}") from exc
            runs.append(run)
            group.append(run)
            totals["runs"] += 1
            totals["runs_with_proofs"] += bool(run["proofs"])
            totals["runs_with_replay"] += run["replay_report"]
            for a in run["actions"]:
                row = Counter(attempts=1)
                for key in (
                    "complete",
                    "contested",
                    "skipped",
                    "verified",
                    "checked",
                    "proved",
                ):
                    row[key] += int(a[key])
                row["pending"] += a.get("admission") == "pending"
                row["contested_checked"] += a["contested"] and a["checked"]
                row["contested_proved"] += a["contested"] and a["proved"]
                row["controller_differs_from_chart"] += (
                    a["committed_literal"] != a["best_literal"]
                )
                row["owner_differs_from_best"] += (
                    a["owner_literal"] != a["best_literal"]
                )
                row["changed_source_unchanged_witness"] += (
                    a["checked"]
                    and a["source"] != a["post_source"]
                    and a["witness"] == a["post_witness"]
                )
                indices[a["id"]].update(row)
                totals.update(row)
        if group:
            totals["founders"] += 1
        for x, y in combinations(group, 2):
            c = compare(founder, x, y, cache)
            pairs[x["arm"], y["arm"]].update(c)
            all_pairs.update(c)
    require(runs, "no complete runs")
    return {
        "totals": totals,
        "by_action": indices,
        "comparisons": all_pairs,
        "by_arm_pair": [
            {"arms": arms, **counts} for arms, counts in sorted(pairs.items())
        ],
        "runs": runs,
    }


def main():
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.add_argument("runs", type=Path)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument(
        "--schedule",
        choices=("all", "batch", "spread"),
        default="all",
        help="separate the spread_* arms in retention_trials from the batch controls",
    )
    args = parser.parse_args()
    result = audit(args.runs, args.schedule)
    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_text(json.dumps(result, indent=2, sort_keys=True) + "\n")
    print(json.dumps({k: result[k] for k in ("totals", "comparisons")}, sort_keys=True))


if __name__ == "__main__":
    main()
