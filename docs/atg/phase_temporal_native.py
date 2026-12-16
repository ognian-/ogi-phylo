"""Compare the CLI forecast against independent packed Python predictions."""

import argparse
import json
import resource
import subprocess
import tempfile
from pathlib import Path
from time import perf_counter

import geo_panel as ep
import survive_predict as sp
from directed_geometry import check

KEYS = ["start", "sixth", "terminal", "low", "high", "sum", "ties", "deep_gain"]


def quote(engine, file, expected, deep):
    cmd = [engine, "joint", "--forecast", file]
    if deep:
        cmd.append("--deeper")
    raw = subprocess.check_output(cmd)
    items = []
    summary = None
    for line in raw.decode("ascii").splitlines():
        label, *fields = line.split()
        record = {k: int(v) for k, v in (e.split("=", 1) for e in fields)}
        check(summary is None and len(record) == len(fields), "bad output")
        if label == "forecast_stop":
            summary = record
        else:
            check(
                label == "forecast_tree" and record["index"] == len(items), "bad order"
            )
            items.append(record)
    check(
        summary is not None and len(expected) == summary["trees"] == len(items),
        "missing prices",
    )
    check(
        summary["work"] == summary["setup_work"] + sum(r["work"] for r in items),
        "work drift",
    )
    check(
        summary["unique"] == len(items) - sum(r["cached"] for r in items), "cache drift"
    )
    for x, y in zip(expected, items, strict=True):
        target = {k: int(x[k]) for k in KEYS}
        if deep:
            for k in ("terminal", "low", "high", "sum"):
                target[k] -= target["deep_gain"]
        check(all(y[k] == v for k, v in target.items()), ("mismatch", x, y, deep))
    return raw, items, summary


def grouped(folder):
    cases = {}
    manifest = json.loads((folder / "manifest.json").read_bytes())
    ep.require_pins(folder, manifest["files"])
    ep.require_pins(ep.SOURCE, manifest["source"])
    for f, pins in manifest["inputs"].items():
        name = Path(f)
        anchor = next(p for p in name.parents if name.relative_to(p).as_posix() in pins)
        ep.require_pins(anchor, pins)
    for r in sp.read_rows(folder / "words.tsv"):
        case = cases.setdefault(r["uid"], [])
        if int(r["index"]) >= 0:
            check(int(r["index"]) == len(case), "order")
            case.append(r)
    return cases


def cpu():
    usage = resource.getrusage(resource.RUSAGE_CHILDREN)
    return usage.ru_utime + usage.ru_stime


def projected(original, indices):
    """Repeat aliases or isolate one word in its own chart."""
    header, *body = original.read_text().splitlines()
    magic, n, sites, count = header.split()
    data = body[: int(n) + 1]
    trees = body[int(n) + 1 :]
    check(len(trees) == int(count), "wrong number of trees")
    return "\n".join(
        [f"{magic} {n} {sites} {len(indices)}", *data, *[trees[i] for i in indices], ""]
    )


def benchmark(base, engine, labels):
    folder = base / "batches"
    summaries, quotes, times = [], [], []
    with tempfile.TemporaryDirectory() as tmp:
        name = Path(tmp) / "models.txt"
        for mode in ("original", "batch", "isolated", "aliases"):
            start = perf_counter()
            prior = cpu()
            for uid, cases in labels.items():
                if not cases:
                    continue
                source = folder / (uid + ".txt")
                indices = list(range(len(cases)))
                groups = [indices]
                if mode == "isolated":
                    groups = [[j] for j in indices]
                elif mode == "aliases":
                    groups = [
                        [j for j in indices for _ in range(int(cases[j]["uses"]))]
                    ]
                for num, group in enumerate(groups):
                    if mode in ("batch", "original"):
                        file = source
                    else:
                        file = name
                        file.write_text(projected(source, group))
                    expected = [cases[j] for j in group]
                    raw, items, stop = quote(engine, file, expected, mode != "original")
                    dot = {
                        "mode": mode,
                        "uid": uid,
                        "run": num,
                        "sha256": ep.sha(raw),
                        **stop,
                        "hits": sum(t["hits"] for t in items),
                        "misses": sum(t["misses"] for t in items),
                    }
                    summaries.append(dot)
                    if mode == "batch":
                        for x, y in zip(expected, items, strict=True):
                            quotes.append({"uid": uid, "code": x["code"], **y})
            now = cpu()
            times.append(
                {"mode": mode, "child_cpu": now - prior, "wall": perf_counter() - start}
            )
            part = [r for r in summaries if r["mode"] == mode]
            print(
                mode,
                len(part),
                *(
                    sum(r[k] for r in part)
                    for k in ("trees", "work", "setup_work", "hits", "misses")
                ),
                times[-1],
                flush=True,
            )
    return summaries, quotes, times


def run(q, engine, verify, dest):
    base = q / "temporal"
    folder = base / dest
    cases = grouped(base / "batches")
    calls, words, times = benchmark(base, engine, cases)
    files = {"calls.tsv": ep.tsv(calls), "words.tsv": ep.tsv(words)}
    files["manifest.json"] = ep.encode(
        {
            "engine": ep.sha(engine.read_bytes()),
            "inputs": ep.pins(base, ["batches/manifest.json", "freeze.json"]),
            "source": ep.pins(ep.SOURCE, ["phase_temporal_native.py"]),
            "files": {k: ep.sha(v) for k, v in files.items()},
        }
    )
    ep.publish(folder, files, verify)
    if not verify:
        ep.publish(folder, {"timing.tsv": ep.tsv(times)})


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("engine", type=Path)
    cli.add_argument("--dest", default="native")
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.engine.resolve(), args.check, args.dest)
