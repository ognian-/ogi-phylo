"""Reissue earlier NNI scans and check both panels against the independent source oracle."""

import argparse
import subprocess
from pathlib import Path
from tempfile import TemporaryDirectory

from alternatives_rights_price import format_command
from alternatives_signal import assign, digest, ft, read_rows, require, seal, table
from alternatives_signal_oracle import fingerprint, rosters
from phase_tie_repair import snapshot

FIELDS = (
    "start",
    "best",
    "source",
    "scanned",
    "unique",
    "eligible",
    "moves",
    "novel",
    "improving",
    "position",
    "hits",
    "misses",
    "sites",
)


def receipt(text):
    tag, *values = text.split()
    rec = dict(v.split("=", 1) for v in values)
    require(
        tag == "alternative_nni"
        and len(values) == len(rec)
        and rec["status"] == "complete"
        and rec["truncated"] == "0",
        "producer receipt",
    )
    return rec


def issue(exe, row, method, path, check):
    path.parent.mkdir(parents=True, exist_ok=True)
    log = path.with_suffix(".stdout")
    with TemporaryDirectory() as tmp:
        target = Path(tmp) / path.name if check else path
        require(not target.exists(), "refusing replacement")
        cmd = list(map(str, format_command(row, exe, target, method)))
        call = subprocess.run(
            cmd, capture_output=True, check=True, timeout=40, text=True
        )
        record = receipt(call.stdout)
        if check:
            old = receipt(log.read_text())
            require(target.read_bytes() == path.read_bytes(), "different literal")
            require(
                all(old[k] == v for k, v in record.items() if k != "elapsed_ns"),
                "different charge",
            )
        else:
            log.write_text(call.stdout)
    return record


def check_output(meta, x, record, file, expect):
    t, ground, value = snapshot(file)
    _, basis, base = snapshot(Path(meta["witness"]))
    require(
        ground == basis and base == int(record["literal"]) == int(expect["start"]),
        "witness owner",
    )
    require(value == assign(x, t)[1] == int(expect["best"]), "invalid output price")
    require(fingerprint(t) == expect["topology"], "different winning tree")
    for field in FIELDS:
        require(
            record[field] == expect[field],
            (meta["case"], expect["method"], field, record[field], expect[field]),
        )
    return dict(
        case=meta["case"],
        method=expect["method"],
        work=record["work"],
        peak_bytes=record["peak_bytes"],
        trial=str(file),
        sha256=digest(file),
        parent=expect["parent"],
        topology=expect["topology"],
        **{k: record[k] for k in FIELDS},
    )


def run(root, check):
    out = root / "signal"
    exe = root / "release/install/bin/larch3"
    fresh = root / "rights/price.tsv"
    observed = {(u["case"], u["method"]): u for u in read_rows(fresh)}
    inputs = [Path(__file__).resolve(), exe, fresh]
    for label, seed, rows in rosters(root):
        oracle = out / f"oracle-{label}.tsv"
        lookup = {u["case"]: u for u in rows}
        final = []
        for r in read_rows(oracle):
            case, method = r["case"], r["method"]
            row = lookup[case]
            x = ft.data(f"literal-{seed}/{case}")
            if label == "prior":
                file = out / "native" / case / (method + ".pb")
                record = issue(exe, row, method, file, check)
            else:
                live = observed[case, method]
                file = Path(live["donor"])
                record = receipt((file.parent / "price.stdout").read_text())
                require(
                    digest(file) == live["sha256"]
                    and all(live[k] == v for k, v in record.items()),
                    "stale price",
                )
            final.append(check_output(row, x, record, file, r))
        dst = out / f"native-{label}.tsv"
        require(len(final) == 384, "incomplete audit")
        table(dst, final, check=check)
        inputs.extend([oracle, dst])
        print(label, len(final), digest(dst), flush=True)
    seal(out / "native.json", inputs, check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.check)
