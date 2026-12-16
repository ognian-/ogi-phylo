"""Index paid job-four witnesses by rooted name and child-group order."""

import argparse
import hashlib
import json
from collections import Counter
from pathlib import Path

from directed_oracle import native, parse_tree
from frontier_actions import digest, ledger, read, require, table
from next_fresh import CASES
from survive_predict import ALL


def tree(path):
    graph = native(path)
    obs, children, root, total, ua = parse_tree(graph, literal=True)

    def visit(i):
        if not children[i]:
            return graph.names[i].decode()
        # parse_tree uses ascending literal child group. Sorting by name here
        # would change which branch wins a tied production.
        return tuple(visit(j) for j in children[i])

    shape = visit(children[root][0])
    degrees = Counter(len(x) for i, x in children.items() if i != root and x)
    kind = "unsupported"
    if set(degrees) <= {2, 3}:
        kind = {0: "binary", 1: "ternary"}.get(degrees[3], kind)
    return shape, (graph.reference, obs), total, ua, kind


def collect(q, cases):
    rows = []
    for case in cases:
        reps = {}
        source = None
        for action in sorted(ALL):
            run = q / "schedule/producer/actions/held/runs" / case / action / "run"
            snapshot = run / "search-000001"
            (commit,) = (
                c
                for c in ledger(run)
                if c["event"] == "commit" and c["snapshot"] == snapshot.name
            )
            path = snapshot / "witness.pb"
            shape, basis, score, ua, kind = tree(path)
            if source is None:
                source = basis
            require(
                source == basis
                and commit["jobs"] == 4
                and (commit["total"], commit["ua"]) == (score, ua)
                and digest(path) == commit["witness_sha256"]
                and (snapshot / "COMMIT.txt").read_text().splitlines()[-1]
                == commit["commit_sha256"]
                and digest(snapshot / "source.pb") == commit["source_sha256"],
                f"checkpoint mismatch at {snapshot}",
            )
            name = hashlib.sha256(
                json.dumps(shape, separators=(",", ":")).encode()
            ).hexdigest()
            rep, price = reps.setdefault(name, (action, score))
            require(score == price, "inconsistent literal costs for identical tree")
            rows.append(
                {
                    "case": case,
                    "candidate_id": action,
                    "job4": score,
                    "snapshot": str(snapshot),
                    "source": str(run / "source.pb"),
                    "shape": name,
                    "kind": kind,
                    "representative": rep,
                    "sha256": commit["witness_sha256"],
                    "commit_sha256": commit["commit_sha256"],
                    "ua": ua,
                }
            )
    return rows


def representatives(rows):
    return [r for r in rows if r["candidate_id"] == r["representative"]]


def main(q, check):
    for path, code in read(q / "schedule/producer/start.json").items():
        require(digest(Path(path)) == code, "changed study lock")
    rows = collect(q, CASES)
    path = q / "panel/snapshots.tsv"
    table(path, rows, check=check or path.exists())
    counts = Counter(r["kind"] for r in representatives(rows))
    print(len(rows), counts, digest(path))
    if not counts["ternary"]:
        hist = q.parent / "atg-directed.LnrCh2No"
        old = [
            r
            for r in representatives(collect(hist, ["test-016", "test-039"]))
            if r["kind"] == "ternary"
        ]
        require(
            len(old) == 2 and len({r["case"] for r in old}) == 2,
            "historical nonbinary roster",
        )
        path = q / "panel/historical.tsv"
        table(path, old, check=check or path.exists())
        print("historical", len(old), digest(path))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), args.check)
