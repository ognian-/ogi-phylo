"""Select one pre-continuation matched comparison per eligible founder."""

import argparse
import subprocess
from pathlib import Path

from construct_policy_freeze import PLAN, freeze
from directed_oracle import native, parse_tree
from frontier_actions import digest, read, require, table
from frontier_trials import data
from next_fresh import CASES
from phase_temporal_batch import encode
from survive_predict import ALL

BASE = "atg-native-adapt.VO62Qkr5"
PREV = "atg-directed.LnrCh2No"


def archive(q, seed):
    return {
        7719310: q.parent / BASE,
        7719311: q.parent / BASE / "confirm",
        7719312: q.parent / PREV,
        7719313: q,
    }[seed]


def tree(file):
    graph = native(file)
    _, children, r, total, _ = parse_tree(graph, literal=True)

    def visit(i):
        if not children[i]:
            return graph.names[i].decode()
        if len(children[i]) != 2:
            raise ValueError("nonbinary")
        return tuple(visit(j) for j in children[i])

    try:
        return visit(children[r][0]), total
    except ValueError as err:
        if str(err) != "nonbinary":
            raise
        return None, total


def choose(rows):
    eligible = [r for r in rows if r["binary"]]
    return min(
        eligible,
        key=lambda r: (-r["spread"], r["four"], r["candidate_id"]),
        default=None,
    )


def selected(q, seed, case, check):
    root = archive(q, seed) / "schedule/producer/actions/held/runs" / case
    src = q / "policy" / str(seed)
    src.mkdir(exist_ok=True, parents=True)
    rows = []
    words = {}
    for name in sorted(ALL):
        original = root / name / "run"
        snap = original / "search-000001"
        word, total = tree(snap / "witness.pb")
        rows.append(
            {
                "seed": seed,
                "case": case,
                "candidate_id": name,
                "source": str(original / "source.pb"),
                "snapshot": str(snap),
                "commit": digest(snap / "COMMIT.txt"),
                "literal": digest(snap / "witness.pb"),
                "source_sha": digest(original / "source.pb"),
                "four": total,
                "binary": int(bool(word)),
                "idx": words.setdefault(word, len(words)) if word else None,
            }
        )
    if words:
        literal = encode(data(f"literal-{seed}/{case}"), list(words))
        path = src / (case + ".batch")
        if not path.exists() and not check:
            with path.open("xb") as f:
                f.write(literal)
        require(literal == path.read_bytes(), "changed input")
        exe = q.parent / PREV / "final/install/bin/larch3"
        cmd = [exe, "joint", "--forecast", path]
        output = subprocess.run(
            cmd, capture_output=True, check=True, text=True, timeout=60
        )
        price = [
            dict(w.split("=") for w in line.split()[1:])
            for line in output.stdout.splitlines()
            if line.startswith("forecast_tree ")
        ]
        require(len(price) == len(words), "size mismatch")
        for r in rows:
            if r["binary"]:
                fields = price[r["idx"]]
                require(int(fields["start"]) == r["four"], "start price")
                r.update(
                    spread=int(fields["high"]) - int(fields["low"]),
                    ties=int(fields["ties"]),
                    low=int(fields["low"]),
                    high=int(fields["high"]),
                    ordered_quote=int(fields["terminal"]),
                )
    return rows, choose(rows)


def select(q, seed, check):
    freeze(q)
    if seed == PLAN["held"]:
        pin = q / "policy/freeze.json"
        start = read(q / "schedule/producer/start.json")
        require(start[str(pin)] == digest(pin), "changed design")
    all_rows = []
    picks = []
    for case in CASES:
        rows, chosen = selected(q, seed, case, check)
        all_rows.extend(rows)
        if chosen:
            picks.append(chosen)
    for name, group in (("menu", all_rows), ("roster", picks)):
        path = q / "policy" / str(seed) / (name + ".tsv")
        table(path, group, check=check or path.exists())
    print(
        seed, len(picks), sum(r["spread"] > 0 for r in picks), digest(path), flush=True
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument(
        "--seeds", type=int, nargs="+", default=[*PLAN["train"], PLAN["held"]]
    )
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    for seed in args.seeds:
        select(args.archive.resolve(), seed, args.check)
