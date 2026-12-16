"""Price additional binary resolutions on the ten historical best tree sources."""

import argparse
import json
import subprocess
import sys
from pathlib import Path

from directed_oracle import native, parse_tree
from frontier_actions import digest, read, require, table
from survive_predict import read_rows


def measure(q, row, check):
    case = row["case"]
    source = q.parent / row["tree_owner"] / "source.pb"
    require(digest(source) == row["tree_source_file_sha256"], "wrong input")
    install = q / "final/install"
    binary = install / "bin/larch3"
    replay = install / "share/larch3/larch3_joint_replay.py"
    folder = q / "natural" / case
    out = folder / "run"
    cmd = [
        binary,
        "joint",
        "--source",
        source,
        "--out",
        out,
        "--shared-grammar",
        "--construct",
        "refine",
        "--construct-passes",
        "4",
        "--construct-work",
        "1500000000",
        "--rounds",
        "0",
        "--unguided",
        "--proof-work",
        "12000000",
        "--verify-work",
        "120000000",
        "--proof-candidates",
        "0",
        "--seconds",
        "180",
    ]
    if not check and not (out / "RESULT.json").exists():
        folder.mkdir(parents=True, exist_ok=True)
        p = subprocess.run(
            cmd, check=False, capture_output=True, text=True, timeout=220
        )
        require(p.returncode in (0, 3), (case, p))
        (folder / "call.json").write_text(
            json.dumps(
                {
                    "binary": digest(binary),
                    "arguments": list(map(str, cmd)),
                    "stdout": p.stdout,
                    "stderr": p.stderr,
                }
            )
        )
    call = read(folder / "call.json")
    require(
        call["arguments"] == list(map(str, cmd)) and call["binary"] == digest(binary),
        "call",
    )
    result = read(out / "RESULT.json")
    rec = subprocess.run(
        [sys.executable, "-B", replay, out, "--larch3", binary],
        capture_output=True,
        text=True,
        check=True,
        timeout=240,
    )
    audit = json.loads(rec.stdout)
    if not check and not (folder / "replay.json").exists():
        (folder / "replay.json").write_text(rec.stdout)
    require(audit == read(folder / "replay.json"), "changed audit")
    for k in ("observations_sha256", "reference_sha256"):
        require(row[k] == audit[k] == result[k], "basis")
    snapshot = out / "grammar-000000/witness.pb"
    obs, ch, _, score, _ = parse_tree(native(snapshot), literal=True)
    require(score == int(row["upper"]), "lost historical score")
    final = audit["best_checked"]["TOTAL"]
    require(
        final <= score and final >= int(row["lower"]) and not result["pending"], "score"
    )
    events = [
        json.loads(line) for line in (out / "LEDGER.jsonl").read_text().splitlines()
    ]
    offers = [e for e in events if e["event"] == "construct"]
    require(
        offers and sum(e["work"] for e in offers) <= 1_500_000_000, "proposal budget"
    )
    for i, e in enumerate(offers):
        path = out / f"construct-{i:06}.pb"
        require(path.exists() == (e["status"] == "offered"), "missing donor")
        if path.exists():
            leaves, _, _, actual, _ = parse_tree(native(path), literal=True)
            require(
                actual == e["terminal"] < e["literal"] and leaves == obs,
                "unchecked offer",
            )
    return {
        "case": case,
        "tips": len(obs),
        "fans": sum(len(v) > 2 for v in ch.values()),
        "max_degree": max(map(len, ch.values())),
        "before": score,
        "after": final,
        "passes": len(offers),
        "layouts": offers[0]["refinements"],
        "first_price": offers[0]["terminal"],
        "stop": offers[-1]["reason"],
        "work": sum(e["work"] for e in offers),
        "peak": max(e["peak_bytes"] for e in offers),
        "hits": sum(e["hits"] for e in offers),
        "misses": sum(e["misses"] for e in offers),
        "witness": digest(out / "witness.pb"),
        "replay": digest(folder / "replay.json"),
    }


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    base = args.archive.resolve()
    rows = []
    for record in read_rows(Path(__file__).with_name("phase_records_intervals.tsv")):
        result = measure(base, record, args.check)
        print(result, flush=True)
        rows.append(result)
    target = base / "natural/results.tsv"
    table(target, rows, check=args.check or target.exists())
