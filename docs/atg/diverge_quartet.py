"""E4. Replay old and native quartet receipts against exact finite tree enumeration."""

import argparse
import csv
import hashlib
import io
import json
import subprocess
import tempfile
from concurrent.futures import ProcessPoolExecutor
from fractions import Fraction
from itertools import combinations
from pathlib import Path

import flow_shape_check as independent
from flow_shape_check import DATA, ROOT, require

OLD = ROOT.parent / "ogi-phylo-results/atg-flow.32u9r9gL/shapes"
MODELS = {
    "single": "network",
    "plain": "plain",
    "pressure": "pressure",
    "loose": "mixed_loose",
    "mixed": "mixed",
}
LIMITS = (1_000_000_000, 512 * 1024**2, 120_000)
MAGIC = "LARCH3-QUARTET-1"


def sha(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()


def write(path, data, verify):
    if verify:
        require(path.read_bytes() == data, f"changed {path}")
    else:
        path.parent.mkdir(parents=True, exist_ok=True)
        with path.open("xb") as f:
            f.write(data)


def tsv(rows):
    out = io.StringIO()
    w = csv.DictWriter(out, list(rows[0]), delimiter="\t", lineterminator="\n")
    w.writeheader()
    w.writerows(rows)
    return out.getvalue().encode()


def dataset():
    with (
        (DATA / "synthetic.tsv").open() as f,
        (OLD / "results.tsv").open() as g,
        (OLD / "proofs.jsonl").open() as p,
    ):
        records = []
        for i, (src, row, line) in enumerate(
            zip(
                csv.DictReader(f, delimiter="\t"),
                csv.DictReader(g, delimiter="\t"),
                p,
                strict=True,
            )
        ):
            d = json.loads(line)
            meta = d["input"]
            require(i == int(src["case"]) == int(row["case"]) == meta["case"])
            for key in ("optimum", "native", "blocks", "n"):
                require(int(src[key]) == int(row[key]))
            require(int(src["shape"]) == int(row["g4"]) == meta["g4"])
            require(int(row["native"]) == meta["native"])
            folder = DATA / "synthetic" / f"{i:03}" / "run" / "proof-000001"
            require(
                sha(folder / "proof.txt") == meta["receipt"]
                and sha(folder / "source.pb") == meta["source"]
            )
            records.append((src, row, meta, d["certs"], folder))
    require(len(records) == 200)
    return records


def convert(tips, meta, cert):
    """Preserve the exact integer solution. Do not fit or round again."""
    require(not cert["wide"])
    pay = sorted((i, atoms[0], atoms[-1], v) for i, atoms, v in cert["pay"])
    msg = sorted(
        (i, j, s, max(v, 0), max(-v, 0))
        for i, j, vector in cert["messages"]
        for s, v in enumerate(vector)
        if v
    )
    lines = [MAGIC, meta["source"], meta["receipt"]]
    for fields in [(tips, cert["D"], len(pay), len(msg), cert["lower"]), *pay, *msg]:
        lines.append(" ".join(map(str, fields)))
    return ("\n".join(lines) + "\n").encode()


def fields(line, size):
    parts = line.split()
    require(len(parts) == size and all(p.isdecimal() for p in parts), "missing integer")
    result = tuple(map(int, parts))
    require(
        max(result) < 2**64 and line == " ".join(map(str, result)),
        "integer range or noncanonical",
    )
    return result


def numeric(blob, meta, mode, args):
    """Decode independently and evaluate with unbounded signed Python integers."""
    require(blob.endswith(b"\n"), "newline")
    lines = blob[:-1].decode("ascii").split("\n")
    require(
        len(lines) >= 4 and lines[:3] == [MAGIC, meta["source"], meta["receipt"]],
        "header",
    )
    n, k, base, prices = args
    m, d, p, h, lower = fields(lines[3], 5)
    require(m == n and d > 0 and len(lines) == 4 + p + h, "count")
    panels = list(combinations(range(n), 4))
    cells = [[0] * 15 for _ in panels]
    remaining = [d] * k
    pairs = set()
    for line in lines[4 : 4 + p]:
        i, a, b, v = fields(line, 4)
        require(i < len(panels) and a <= b < k and v > 0, "payment")
        atoms = (a,) if a == b else (a, b)
        if a != b:
            pairs.add(atoms)
        for t in atoms:
            remaining[t] -= v
            require(remaining[t] >= 0, "overdraft")
        for s, e in enumerate(prices(panels[i], atoms)):
            cells[i][s] += v * e
    if mode == "single":
        require(not pairs, "unexpected pair")
    if mode in ("plain", "pressure"):
        require(len(pairs) <= 1, "too many pairs")
    if mode == "loose":
        require(not h, "message in loose")
    for line in lines[4 + p :]:
        i, j, s, pos, neg = fields(line, 5)
        require(i < j < len(panels) and s < 3, "message")
        common = tuple(sorted(set(panels[i]) & set(panels[j])))
        require(len(common) == 3, "overlap")
        for idx, v in ((i, pos - neg), (j, neg - pos)):
            for t, shape in enumerate(independent.map_to(n, panels[idx], common)):
                if shape == s:
                    cells[idx][t] += v
    raw = base * d + sum(min(z) for z in cells)
    require(-(-raw // d) == lower <= meta["optimum"], "rounded lower")
    return {
        "denominator": d,
        "payments": p,
        "messages": h,
        "quartet": lower,
        "raw": raw,
        "paid_pairs": len(pairs),
        "pair_ids": ",".join(f"{a}-{b}" for a, b in sorted(pairs)),
    }


def historical(args, row, certs):
    for tag in MODELS.values():
        cert = certs[tag]
        independent.protocol(tag, cert, row)
        require(independent.verify(cert, *args) == int(row[tag]) <= int(row["optimum"]))
    return certs["mixed"]


def challenges(binary, out, record):
    """Negative replay checks against case 190, where signed messages lift the ceiling."""
    src, _, meta, _, folder = record
    require(meta["case"] == 190)
    args = independent.instance(src, meta)
    receipt = (out / "converted/190.txt").read_bytes()
    lines = receipt.decode("ascii").splitlines()
    n, d, p, h, bound = fields(lines[3], 5)
    require(p and h and bound == 37)
    caps = []
    with tempfile.TemporaryDirectory() as tmp:
        path = Path(tmp) / "attempt.txt"
        for name, line, value in (
            ("source_pin", 1, "0" * 64),
            ("g4_pin", 2, "0" * 64),
            ("claim", 3, f"{n} {d} {p} {h} {bound + 1}"),
            ("overdraw", 4, f"0 0 1 {d + 1}"),
            ("invalid_shape", 4 + p, "0 4 3 2 0"),
            ("wrong_intersection", 4 + p, "0 34 1 1 0"),
            ("missing_messages", 3, f"{n} {d} {p} 0 {bound}"),
        ):
            altered = lines.copy()
            altered[line] = value
            if name == "missing_messages":
                altered = altered[: 4 + p]
            blob = ("\n".join(altered) + "\n").encode()
            try:
                numeric(blob, meta, "mixed", args)
            except ValueError:
                pass
            else:
                raise ValueError(f"independent replay accepted {name}")
            path.write_bytes(blob)
            task = subprocess.run(
                list(
                    map(
                        str,
                        (binary, "joint", "--verify-quartet", folder, path, *LIMITS),
                    )
                ),
                capture_output=True,
                timeout=140,
                check=False,
            )
            require(
                task.returncode == 2 and not task.stdout and path.read_bytes() == blob,
                name,
            )
            caps.append(
                {
                    "case": 190,
                    "control": name,
                    "independent": "invalid",
                    "native_exit": task.returncode,
                }
            )
    return caps


def prepare(item):
    out, record, verify = item
    src, row, meta, certs, _ = record
    args = independent.instance(src, meta)
    cert = historical(args, row, certs)
    blob = convert(args[0], meta, cert)
    value = numeric(blob, meta, "mixed", args)
    require(value["raw"] == cert["raw"] and value["denominator"] == cert["D"])
    write(out / "converted" / f"{meta['case']:03}.txt", blob, verify)
    return value


def native(binary, folder, path, n, mode=None):
    command = [
        binary,
        "joint",
        "--quartet" if mode else "--verify-quartet",
        folder,
        path,
    ]
    if mode:
        command.extend((n, mode))
    task = subprocess.run(
        list(map(str, (*command, *LIMITS))),
        capture_output=True,
        timeout=140,
        check=False,
    )
    words = task.stdout.decode().split()
    if task.returncode or words[:2] != ["quartet", "status=verified"]:
        raise ValueError(f"{command} {task.returncode} {task.stdout!r} {task.stderr!r}")
    fields = dict(w.split("=", 1) for w in words[2:])
    require(fields.pop("stop") == "none")
    numbers = {k: int(v) for k, v in fields.items()}
    cost = sum(numbers[k + "_work"] for k in ("intake", "discovery", "replay", "write"))
    require(numbers["published"] == int(mode is not None))
    require(
        cost == numbers["work"] <= LIMITS[0] and numbers["peak_bytes"] <= LIMITS[1],
        "counter bounds",
    )
    if mode is None:
        require(not numbers["discovery_work"] and not numbers["write_work"])
    return numbers


def run(item):
    out, binary, record = item
    src, row, meta, certs, folder = record
    args = independent.instance(src, meta)
    old = historical(args, row, certs)
    n, k, base, _ = args
    i = meta["case"]
    directory = f"runs/{i:03}"
    rows = []
    files = {}
    with tempfile.TemporaryDirectory() as tmp:
        for mode, tag in [("converted", "mixed"), *MODELS.items()]:
            generated = None
            if mode == "converted":
                path = out / "converted" / f"{i:03}.txt"
                require(
                    path.read_bytes() == convert(n, meta, old), "conversion mismatch"
                )
            else:
                path = Path(tmp) / f"{mode}.txt"
                generated = native(binary, folder, path, n, mode)
            blob = path.read_bytes()
            quote = numeric(blob, meta, mode, args)
            checked = native(binary, folder, path, n)
            require(path.read_bytes() == blob, "verify modified receipt")
            require(checked["prior"] == meta["g4"] and checked["tips"] == n, "premise")
            require(checked["candidate_bytes"] == len(blob))
            require(checked["lower"] == max(meta["g4"], quote["quartet"]))
            for field in ("denominator", "payments", "messages", "quartet"):
                require(checked[field] == quote[field], "native/Python mismatch")
            if generated:
                for field in (
                    "prior",
                    "lower",
                    "quartet",
                    "tips",
                    "denominator",
                    "payments",
                    "messages",
                    "candidate_bytes",
                    "intake_work",
                    "replay_work",
                ):
                    require(
                        checked[field] == generated[field], "native replay mismatch"
                    )
                files[f"{directory}/{mode}.txt"] = blob
            else:
                require(quote["raw"] == old["raw"] and quote["denominator"] == old["D"])
            prior = max(int(row["pair"]), meta["native"])
            q = quote["quartet"]
            rows.append(
                dict(
                    case=i,
                    mode=mode,
                    n=n,
                    blocks=k,
                    optimum=meta["optimum"],
                    base=base,
                    g4=meta["g4"],
                    native=meta["native"],
                    prior=prior,
                    python=int(row[tag]),
                    **quote,
                    lower=checked["lower"],
                    with_prior=max(prior, q),
                    size=len(blob),
                    **{
                        f: (generated or {}).get(f, "")
                        for f in (
                            "intake_work",
                            "discovery_work",
                            "replay_work",
                            "write_work",
                            "work",
                            "peak_bytes",
                        )
                    },
                    verify_work=checked["work"],
                    verify_peak=checked["peak_bytes"],
                    source=meta["source"],
                    g4_digest=meta["receipt"],
                    recipe=sha(path),
                )
            )
    return rows, files


def compare(rows):
    by = {(r["case"], r["mode"]): r for r in rows}
    require(len(by) == len(rows) == 1200, "coverage")
    summary = []
    pairs = []
    for mode in ("converted", *MODELS):
        items = [by[i, mode] for i in range(200)]
        summary.append(
            {
                "mode": mode,
                "alone": sum(r["quartet"] == r["optimum"] for r in items),
                "with_g4": sum(r["lower"] == r["optimum"] for r in items),
                "beats_prior": sum(r["quartet"] > r["prior"] for r in items),
                "above_prior": sum(r["with_prior"] - r["prior"] for r in items),
                "pooled": sum(r["with_prior"] == r["optimum"] for r in items),
                "vs_python_win": sum(r["quartet"] > r["python"] for r in items),
                "vs_python_loss": sum(r["quartet"] < r["python"] for r in items),
                "vs_python_delta": sum(r["quartet"] - r["python"] for r in items),
                "work": sum(r["work"] or 0 for r in items),
                "verify_work": sum(r["verify_work"] for r in items),
                "peak_bytes": max(
                    max(r["peak_bytes"] or 0, r["verify_peak"]) for r in items
                ),
                "peak_work": max(max(r["work"] or 0, r["verify_work"]) for r in items),
            }
        )
    for challenger, ref in (
        ("plain", "single"),
        ("pressure", "single"),
        ("pressure", "plain"),
        ("mixed", "pressure"),
        ("mixed", "loose"),
        ("mixed", "converted"),
    ):
        contrasts = [(by[i, challenger], by[i, ref]) for i in range(200)]
        for k in ("raw", "quartet", "with_prior"):

            def value(r, k=k):
                return Fraction(r["raw"], r["denominator"]) if k == "raw" else r[k]

            d = [value(a) - value(b) for a, b in contrasts]

            def indices(sign, d=d):
                return ",".join(f"{i:03}" for i, v in enumerate(d) if sign * v > 0)

            pairs.append(
                {
                    "challenger": challenger,
                    "base": ref,
                    "metric": k,
                    "won": sum(v > 0 for v in d),
                    "tied": sum(v == 0 for v in d),
                    "lost": sum(v < 0 for v in d),
                    "delta": sum(d),
                    "wins": indices(1),
                    "losses": indices(-1),
                }
            )
    return summary, pairs


def study(args, pool, records):
    binary = args.binary.resolve()
    fingerprint = sha(binary)
    out = args.out
    rows = []
    files = {}
    for index, (values, receipts) in enumerate(
        pool.map(run, ((out, binary, r) for r in records)), 1
    ):
        rows.extend(values)
        files.update(receipts)
        if index % 25 == 0:
            print(index, "panels verified", flush=True)
    require(len(files) == 1000, "missing native output")
    require(fingerprint == sha(binary), "binary changed during study")
    summary, paired = compare(rows)
    files.update(
        {
            "results.tsv": tsv(rows),
            "methods.tsv": tsv(summary),
            "comparisons.tsv": tsv(paired),
            "controls.tsv": tsv(challenges(binary, out, records[190])),
        }
    )
    manifest = {
        "binary": fingerprint,
        "limits": LIMITS,
        "converted": 200,
        "generated": 1000,
        "verified": 1200,
        "source": {
            p.name: sha(p)
            for p in (
                Path(__file__),
                Path(independent.__file__),
                ROOT / "tests/topology_certify/replay.py",
            )
        },
        "inputs": {
            p.name: sha(p)
            for p in (DATA / "synthetic.tsv", OLD / "results.tsv", OLD / "proofs.jsonl")
        },
        "files": {k: hashlib.sha256(v).hexdigest() for k, v in files.items()},
    }
    files["manifest.json"] = (
        json.dumps(manifest, sort_keys=True, indent=2) + "\n"
    ).encode()
    for path, blob in files.items():
        write(out / path, blob, args.verify)
    print(files["methods.tsv"].decode())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    parser.add_argument("--binary", type=Path)
    parser.add_argument("--jobs", type=int, choices=(1, 2, 3), default=2)
    parser.add_argument("--verify", action="store_true")
    args = parser.parse_args()
    records = dataset()
    with ProcessPoolExecutor(args.jobs) as pool:
        if not args.binary:
            values = list(
                pool.map(prepare, ((args.out, r, args.verify) for r in records))
            )
            print(
                len(values),
                "converted and replayed",
                sum(v["payments"] for v in values),
                "payments",
                sum(v["messages"] for v in values),
                "messages",
            )
        else:
            study(args, pool, records)


if __name__ == "__main__":
    main()
