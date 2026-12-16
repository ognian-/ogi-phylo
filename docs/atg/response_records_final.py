"""Independently replay all distinct published outputs of three studies.

With --all, additionally recheck historical receipts and rerun five
smaller open starts. A full production rerun uses response_records.py.
"""

import argparse
import csv
import json
from collections import Counter, defaultdict
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import flow_records as history
import flow_shape_check as oracle
import response_records as paired
from flow_records import read, require, sha


def receipts(root, include_old):
    """Deduplicate by both owner files. Verify manifest pins first."""
    unique = {}
    seen = 0
    for study in ("records", "records-late", "records-pool"):
        folder = root / study
        pins = json.loads((folder / "run.json").read_text())["files"]
        require(pins == paired.inventory(folder), folder)
        with (folder / "receipts.tsv").open() as stream:
            for r in csv.DictReader(stream, delimiter="\t"):
                if study == "records-pool":
                    r["owner"] = str(folder.relative_to(root.parent) / r["owner"])
                if not include_old and Path(r["owner"]).parts[0] != root.name:
                    continue
                seen += 1
                key = r["source_file_sha256"], r["proof_sha256"]
                old = unique.setdefault(key, r)
                require(
                    old == r
                    or all(
                        old[k] == r[k]
                        for k in (
                            "case",
                            "version",
                            "lower",
                            "upper",
                            "UA",
                            *history.PINS,
                        )
                    ),
                    "inconsistent duplicate owner",
                )
    return seen, list(unique.values())


def active(source):
    graph = oracle.native(source)
    obs, *_ = oracle.parse_tree(graph)
    columns = defaultdict(Counter)
    for edits in obs.values():
        for i, mask in edits:
            columns[i][mask] += 1
    count = 0
    for col in columns.values():
        col[0] = 1 + len(obs) - sum(col.values())
        count += sum(n >= 2 for n in col.values()) >= 2
    return count


def study(root, out, binary, jobs, include_old):
    archive = root.parent
    (out / "logs").mkdir(parents=True)
    pin = sha(binary.read_bytes())
    raw = read(Path(__file__).with_name("diverge_intervals.tsv"), paired.HISTORY)
    specs = {
        s["case"]: s for s in csv.DictReader(raw.decode().splitlines(), delimiter="\t")
    }
    total, rows = receipts(root, include_old)

    def verify(r):
        spec = specs[r["case"]]
        owner = r["owner"]
        if owner == paired.prior.COLD.get(r["case"], (None,))[0]:
            result = paired.prior.cold(archive, binary, out, spec)
        else:
            result = history.verify(
                archive,
                binary,
                out,
                spec,
                owner,
                r["source_file_sha256"],
                r["proof_sha256"],
            )
        require(
            all(
                str(result[k]) == r[k]
                for k in (
                    "version",
                    "lower",
                    "upper",
                    "UA",
                    "source_file_sha256",
                    "proof_sha256",
                    *history.PINS,
                )
            ),
            owner,
        )
        return result

    with ThreadPoolExecutor(jobs) as pool:
        replay = list(pool.map(verify, rows))
    paired.table(out / "receipts.tsv", replay)
    baseline = {r["owner"]: r for r in replay}
    counts = []
    calls = []
    key = str(out.relative_to(archive)) if out.is_relative_to(archive) else "."
    for case, spec in specs.items():
        f = archive / spec["lower_owner"] / "source.pb"
        counts.append({"case": case, "informative": active(f)})
        if include_old and case in paired.prior.OPEN and case not in paired.prior.COLD:
            r, emitted = paired.one(
                archive, binary, out, key, spec, "native", "joint", None, baseline
            )
            require(not emitted, case)
            new = out / "native" / case / "joint/stdout"
            original = root / "records" / "native" / case / "joint/stdout"
            require(
                original.read_bytes() == new.read_bytes(), case + " counters changed"
            )
            calls.append(r)
    paired.table(out / "counts.tsv", counts)
    if calls:
        paired.table(out / "repeated.tsv", calls)
    read(binary, pin)
    summary = {
        "binary": pin,
        "saved": total,
        "distinct": len(replay),
        "repeated": len(calls),
        "files": paired.inventory(out),
    }
    (out / "run.json").write_bytes(paired.encode(summary))
    print({k: v for k, v in summary.items() if k != "files"})


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("--binary", type=Path, required=True)
    cli.add_argument("--jobs", type=int, choices=range(1, 9), default=1)
    cli.add_argument("--all", action="store_true")
    args = cli.parse_args()
    args.out.mkdir(parents=True)
    study(
        args.root.resolve(),
        args.out.resolve(),
        args.binary.resolve(),
        args.jobs,
        args.all,
    )
