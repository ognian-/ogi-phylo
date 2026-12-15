"""E0. Capture mutually disjoint, self-contained decision panels.

build reads prefix literals and historical endpoints. extract needs only
the sealed panel. Neither step can inspect a fresh continuation.
"""

import argparse
import csv
import hashlib
import importlib
import io
import json
import time
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import frontier_trials as ft
import numpy as np
import realize_geometry as charts
import realize_trials as rt
import survive_predict as sp
from directed_geometry import check
from geometry_forecast import support

HISTORY = [
    (7719301, "atg-realize.tKbsBRi2", ("train", "test"), 140),
    (7719302, "atg-survive.CYM2Q0qV", ("test",), 60),
]
FRESH = 7719303
MODULES = ("direct", "hull", "stars", "sheaf")
SOURCE = Path(__file__).parent


def sha(raw):
    return hashlib.sha256(raw).hexdigest()


def encode(value):
    return (
        json.dumps(value, sort_keys=True, allow_nan=False, separators=(",", ":")) + "\n"
    ).encode()


def tsv(rows):
    out = io.StringIO()
    writer = csv.DictWriter(out, list(rows[0]), delimiter="\t", lineterminator="\n")
    writer.writeheader()
    writer.writerows(rows)
    return out.getvalue().encode()


def publish(folder, files, verify=False):
    for name, value in files.items():
        dest = folder / name
        if verify:
            check(dest.read_bytes() == value, f"changed {dest}")
        else:
            dest.parent.mkdir(parents=True, exist_ok=True)
            with dest.open("xb") as f:
                f.write(value)


def pins(folder, files):
    return {f: sha((folder / f).read_bytes()) for f in files}


def require_pins(folder, expected):
    check(expected == pins(folder, expected), "changed files in " + str(folder))


def capture(job):
    folder, seed, row = job
    case = row["case"]
    x = ft.data(f"literal-{seed}/{case}")
    items = {c["id"]: c for c in row["candidates"]}
    check(
        len(row["candidates"]) == len(items) and set(items) == set(sp.ALL),
        "incomplete menu",
    )

    # Explicit allowlist prevents a continuation donor from becoming a covariate.
    def path(name):
        return f"inputs/{case}/{name}.pb"

    check(row["prefix"] == [path(i) for i in range(4)], "expected prefix")
    files = list(row["prefix"])
    for a, c in items.items():
        n = 0 if a == "hold" else 2 if c["pack"] in ("cross", "split") else 1
        check(c["paths"] == [path(f"{a}-{j}") for j in range(n)], "package")
        files.extend(c["paths"])
    check(
        set(row) == {"case", "prefix", "split", "stages", "candidates"},
        "unexpected prefix fields",
    )
    literals = {}
    decoded = {}
    for rel in files:
        raw = (folder / rel).read_bytes()
        v = charts.literal(raw, x)
        decoded[rel] = v
        literals[rel] = [
            sha(raw),
            v.r,
            v.bits,
            v.genome.hex(),
            [k.hex() for k in v.children],
            v.cost,
        ]
    prefix = [decoded[p] for p in row["prefix"]]
    costs = ft.scores(x)
    check(
        encode(row["stages"]) == encode([rt.stage(x, costs, t) for t in range(3)]),
        "price stages",
    )
    scores = np.ravel(costs)
    before = int(scores[support(prefix)].min())
    for item in items.values():
        slate = prefix + [decoded[q] for q in item["paths"]]
        ids = support(slate)
        check(len(ids) == item["features"]["support_size"], "physical count")
        check(
            item["physical"]
            == {
                "before": before,
                "after": int(scores[ids].min()),
                "folded": int(scores[support(slate, True)].min()),
            },
            "physical prices",
        )
    obs = sha(encode(x["leaves"]))
    ref = sha(x["reference"].encode())
    prefix_key = sha(encode([literals[k][0] for k in row["prefix"]]))
    return {
        "uid": f"{seed}/{case}",
        "role": "test" if seed == FRESH else "train",
        "obs": obs,
        "ref": ref,
        "prefix_key": prefix_key,
        "row": row,
        "data": x,
        "literals": literals,
    }


def decode(record):
    row = record["row"]

    def lit(path):
        _, r, bits, genome, child, cost = record["literals"][path]
        return charts.Literal(
            r, bits, bytes.fromhex(genome), tuple(bytes.fromhex(c) for c in child), cost
        )

    return (
        row,
        record["data"],
        [lit(p) for p in row["prefix"]],
        {a["id"]: list(map(lit, a["paths"])) for a in row["candidates"]},
    )


def validate(records):
    for key in ("uid", "obs", "prefix_key"):
        check(len({r[key] for r in records}) == len(records), "repeated " + key)
    check(
        [r["role"] for r in records] == ["train"] * 200 + ["test"] * 60, "founder order"
    )


def build(run, workers, verify):
    evidence = {}
    jobs = []
    labels = []
    for seed, sub, parts, count in HISTORY + [(FRESH, None, ("test",), 60)]:
        root = run.parent / sub if sub else run / "fresh"
        source = root / "physical"
        rows = []
        for part in parts:
            raw = (source / (part + ".jsonl")).read_bytes()
            evidence[f"{seed}/{part}"] = sha(raw)
            rows.extend(map(json.loads, raw.splitlines()))
        check(len(rows) == count, "cohort size")
        jobs.extend((source, seed, r) for r in rows)
        if seed == FRESH:
            continue
        files = [("held" if p == "test" else p) + ".tsv" for p in parts]
        evidence[f"{seed}/labels"] = pins(root / "actions", files)
        y = sp.labels(root / "actions", files, [r["case"] for r in rows])
        for i, r in enumerate(rows):
            items = {item["id"]: item for item in r["candidates"]}
            for j, a in enumerate(sp.ALL):
                check(
                    y["action"][i, j] == items[a]["physical"]["after"],
                    "historical quote",
                )
                labels.append(
                    {
                        "uid": f"{seed}/{r['case']}",
                        "candidate_id": a,
                        **{
                            k: int(y[k][i, j])
                            for k in (
                                "action",
                                "arrival",
                                "search1",
                                "literal",
                                "delta",
                            )
                        },
                    }
                )
    with ProcessPoolExecutor(max_workers=workers) as pool:
        records = list(pool.map(capture, jobs))
    validate(records)
    index = []
    for r in records:
        items = {a["id"]: a for a in r["row"]["candidates"]}
        for k in sp.ALL:
            item = items[k]
            index.append(
                {z: r[z] for z in ("uid", "role", "obs", "ref", "prefix_key")}
                | {
                    "candidate_id": k,
                    "action_sha": sha(
                        encode(
                            [
                                r["prefix_key"],
                                item["installed"],
                                [r["literals"][path][0] for path in item["paths"]],
                            ]
                        )
                    ),
                    **item["physical"],
                }
            )
    files = {
        "prefix.jsonl": b"".join(map(encode, records)),
        "index.tsv": tsv(index),
        "historical.tsv": tsv(labels),
    }
    seal = {
        "sources": evidence,
        "files": {k: sha(v) for k, v in files.items()},
        "ids": sp.ALL,
    }
    files["manifest.json"] = encode(seal)
    publish(run / "panel", files, verify)
    print(
        "verified" if verify else "built",
        len(records),
        "menus,",
        len(index),
        "offers,",
        len(labels),
        "training labels",
        sha(files["manifest.json"]),
    )


def panel(run):
    folder = run / "panel"
    manifest = json.loads((folder / "manifest.json").read_bytes())
    require_pins(folder, manifest["files"])
    check(manifest["ids"] == sp.ALL, "candidate order")
    records = list(map(json.loads, (folder / "prefix.jsonl").read_bytes().splitlines()))
    validate(records)
    return records


def measure(job):
    key, record = job
    row, x, prefix, offers = decode(record)
    if key == "direct":
        start = time.process_time_ns()
        v = sp.features(row)
        names = {"price": list(v[0])}
        data = {"price": np.array([list(r.values()) for r in v])}
    else:
        module = importlib.import_module("geo_" + key)
        start = time.process_time_ns()
        data = module.features(row, x, prefix, offers)
        names = {k: list(module.NAMES[k]) for k in data}
    elapsed = time.process_time_ns() - start
    for k, m in data.items():
        check(
            len(set(names[k])) == len(names[k]) and len(names[k]) > 0,
            "invalid feature names",
        )
        check(
            m.shape == (sp.H, len(names[k])) and np.isfinite(m).all(),
            f"{key} {k} dimensions",
        )
    return names, data, elapsed


def extract(run, key, workers, verify):
    records = panel(run)
    folder = run / "panel"
    with ProcessPoolExecutor(max_workers=workers) as pool:
        rows = list(pool.map(measure, ((key, r) for r in records)))
    names = rows[0][0]
    check(all(r[0] == names for r in rows), "unstable features")
    data = {name: np.stack([r[1][name] for r in rows]) for name in names}
    # Discard summation jitter below the stored precision. A hash check
    # still applies to every published array including during verification.
    for arr in data.values():
        np.round(arr, 8, out=arr)
        arr[arr == 0] = 0.0
    payload = io.BytesIO()
    np.savez(payload, **data)
    code = "survive_predict.py" if key == "direct" else "geo_" + key + ".py"
    meta = {
        "names": names,
        "prefix": sha((folder / "prefix.jsonl").read_bytes()),
        "code": pins(SOURCE, [code]),
        "sha256": sha(payload.getvalue()),
    }
    publish(
        folder, {key + ".npz": payload.getvalue(), key + ".json": encode(meta)}, verify
    )
    if not verify:
        publish(
            folder,
            {
                key + "-time.tsv": tsv(
                    [
                        {"uid": r["uid"], "cpu_ns": a[2]}
                        for r, a in zip(records, rows, strict=True)
                    ]
                )
            },
        )
    print(
        key,
        {k: v.shape[-1] for k, v in data.items()},
        round(sum(r[2] for r in rows) * 1e-9, 3),
        "CPU s",
    )


def load(run):
    folder = run / "panel"
    records = panel(run)
    prefix = sha((folder / "prefix.jsonl").read_bytes())
    out = {}
    for key in MODULES:
        info = json.loads((folder / (key + ".json")).read_bytes())
        require_pins(SOURCE, info["code"])
        check(prefix == info["prefix"], "mismatched panel")
        path = folder / (key + ".npz")
        check(sha(path.read_bytes()) == info["sha256"], "modified features")
        with np.load(path, allow_pickle=False) as arrays:
            check(set(arrays) == set(info["names"]), "missing feature")
            for k, names in info["names"].items():
                a = arrays[k]
                check(
                    a.shape == (len(records), sp.H, len(names))
                    and np.isfinite(a).all(),
                    "features",
                )
                out[key + "." + k] = a
    return records, out


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("run", type=Path)
    parser.add_argument("phase", choices=["build", *MODULES])
    parser.add_argument("--workers", type=int, default=3)
    parser.add_argument("--verify", action="store_true")
    args = parser.parse_args()
    if args.phase == "build":
        build(args.run, args.workers, args.verify)
    else:
        extract(args.run, args.phase, args.workers, args.verify)


if __name__ == "__main__":
    main()
