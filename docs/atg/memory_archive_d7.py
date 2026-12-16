"""Reissue or audit native d7 dormant recovery on the pinned 4246 prefix."""

import argparse
import json
import subprocess
from fractions import Fraction
from pathlib import Path

import construct_records_bank as banks
import construct_records_grade as grade
import construct_records_pack as records
import memory_archive as archive
import numpy as np
from frontier_actions import digest, require
from response_proof import audit
from violation_d7 import COLUMNS, LATE, POOLS, SOURCE, pinned, projections, verify

WIN = tuple(i + 1 for i in COLUMNS)
PRIOR = "462e07d9dc9ef31736d75e0be376cf176d620f1eef5fe846a75273789978a284"
PACK = "9320c3e64a14d5bcb6fee77fd09df03119965e0829bdd43ce22d595c8956a43d"
CHECK = b'load(S,"../source.pb");\ntopology_verify(S,"proof.txt",120000000000,4294967296,300000);\n'


def translate(path):
    # The offline continuation encoded 639 new projections by appending
    # weighted premises to the frame. Use checkpoint diversity recipes so
    # the native decoder can rebuild them from the original prior instead.
    lines = path.read_text().splitlines()
    require(lines[0] == "BANK1 15585 21832 3076 20691 512", "prefix dimensions")
    replaced = 0
    for i in range(19474, 20691):
        j = 21204 + i
        if lines[j].startswith("P 0 "):
            _, rhs, divisor, n, *terms = lines[i + 1].split()
            require(divisor == "1" and set(terms[1::2]) == {"1"}, "diversity normal")
            sites = " ".join(f"{int(k) + 1} 1" for k in terms[::2])
            lines[j] = f"P 5 {rhs} {n} {sites}"
            replaced += 1
    require(replaced == 639, "translated count")
    return ("\n".join(lines) + "\n").encode()


def setup(q, out, issue):
    root = q / "bridge"
    src = root / "d7fromstar"
    old = root / "win/d7"

    def put(name, data):
        path = out / name
        if issue:
            with path.open("xb") as f:
                f.write(data)
        require(path.read_bytes() == data, name)

    put("prior.txt", pinned(src / "prior.txt", PRIOR).read_bytes())
    put("source.pb", pinned(src / "source.pb", SOURCE).read_bytes())
    points = []
    for stage, bank_sha, name, sha in LATE:
        b = banks.load(pinned(root / stage / "d7/bank.txt", bank_sha))
        points.append(verify(b, pinned(root / name, sha), 4246))
    p = np.stack(points)
    require(
        (b.evaluate(p) < 0).sum(axis=0).tolist() == [607, 17, 2, 0], "active bank hits"
    )
    put("four.txt", banks.wire(p))
    put("survivor.txt", (root / "survivor.txt").read_bytes())
    put(
        "sites.txt",
        ("POINTS1 1 15585\n" + " ".join(map(str, p[-1, :15585])) + "\n").encode(),
    )
    put("start.bank", translate(old / "bank.txt"))
    keys, _ = records.names(old / "bank.txt")
    ids = {k: i for i, k in enumerate(keys)}
    previous = json.loads(pinned(old / "solution.json", PACK).read_bytes())
    picks = sorted((ids[k], v) for k, v in grade.projected(previous) if v)
    require(len(picks) == 2526 and previous["endpoint"] == 4246, "prior support")
    lines = [
        "WARM1 15585 21832 3076 20691 512 2526",
        *(f"M {i} {v.numerator} {v.denominator}" for i, v in picks),
    ]
    put("warm.txt", ("\n".join(lines) + "\n").encode())
    # Rebuild every RHS independently against the source, then drop it.
    distinct, _ = projections(root)
    rows = [
        row
        for name in POOLS
        for row in archive.supports(root / (name + ".json"), 15585)
    ]
    put("pool.txt", archive.encode(15585, rows))
    catalog = {tuple(j + 1 for j in js): h for js, h in distinct}
    require(
        list(catalog) == list(dict.fromkeys(rows)) and len(catalog) == 23014,
        "support order",
    )
    first = {key: i for i, key in reversed(list(enumerate(rows)))}
    return p, catalog, first


def run(binary, path, tag):
    path.mkdir()
    args = [
        "joint",
        "--widen-counter",
        "../source.pb",
        "../prior.txt",
        "proof.txt",
        16,
        24000,
        0,
        540000000000,
        4294967296,
        720000,
        "--bank-out",
        "bank.txt",
        "--bank-in",
        "../start.bank",
    ]
    if tag == "carry":
        args.extend(["--warm", "../warm.txt"])
    names = {"scan": "four", "lp": "sites"}
    args.extend(
        [
            "--archive",
            "../pool.txt",
            int(tag != "scan"),
            "--archive-out",
            "history.txt",
            "--carry",
            "--pivots",
            1 if tag == "scan" else 65536,
            "--converge",
            "--points",
            "../" + names.get(tag, "survivor") + ".txt",
        ]
    )
    proc = subprocess.run(
        [binary, *map(str, args)],
        cwd=path,
        capture_output=True,
        check=False,
        timeout=760,
    )
    (path / "stdout").write_bytes(proc.stdout)
    (path / "stderr").write_bytes(proc.stderr)
    require(proc.returncode == 0, proc)


def fields(raw, name):
    text = raw.decode()
    (line,) = [v for v in text.splitlines() if v.startswith(name + " ")]
    pairs = [s.split("=", 1) for s in line[len(name) + 1 :].split()]
    out = {k: int(v) if v.isdigit() else v for k, v in pairs}
    require(len(pairs) == len(out), "duplicate key")
    return out


def replay(binary, path, issue, endpoint, charge):
    if issue:
        (path / "check.l3").write_bytes(CHECK)
    require((path / "check.l3").read_bytes() == CHECK, "script")
    proc = subprocess.run(
        [binary, "--script-mode", "submission", "--script", "check.l3"],
        cwd=path,
        capture_output=True,
        check=True,
        timeout=330,
    )
    if issue:
        (path / "check.stdout").write_bytes(proc.stdout)
        (path / "check.stderr").write_bytes(proc.stderr)
    for raw in [proc.stdout, (path / "check.stdout").read_bytes()]:
        v = fields(raw, "topology_verify S")
        require(
            v["status"] == "verified"
            and v["lower_bound"] == endpoint
            and v["upper_bound"] == 4291,
            v,
        )
    require(
        not proc.stderr and not (path / "check.stderr").read_bytes(),
        "verification stderr",
    )
    a = audit(path.parent / "source.pb", path / "proof.txt")
    require(
        a["lower"] == endpoint and Fraction(a["total"]) == charge,
        "independent arithmetic",
    )


def assess(binary, path, tag, data, issue):
    p, catalog, first = data
    d = fields((path / "stdout").read_bytes(), "widen")
    require(
        d["status"] == "verified"
        and d["stop"] == "none"
        and not (path / "stderr").read_bytes(),
        d,
    )
    require(
        d["archive_read"] == 24364
        and d["archive_unique"] == 23014
        and d["archive_active"] == 597,
        d,
    )
    require(
        d["work"]
        == sum(d[k + "_work"] for k in ("intake", "discovery", "replay", "write")),
        d,
    )
    require(
        d["archive_published"]
        and d["archive_history_bytes"] == (path / "history.txt").stat().st_size,
        d,
    )
    sites, k, live, converged, rows = archive.margins(path / "history.txt")
    scan, lp = tag == "scan", tag == "lp"
    require(
        sites == 15585 and (k, live) == ((4, 8) if scan else (0, 0) if lp else (1, 1)),
        "survivors",
    )
    require(
        list(rows) == list(catalog) and sum(r.active for r in rows.values()) == 597,
        "rows",
    )
    require(d["archive_exact"] == int(not lp) and d["archive_kept"] == int(not scan), d)
    for key, r in rows.items():
        require(r.ordinal == first[key] and r.debit == catalog[key], "source pricing")
        expect = tuple(
            r.debit - sum(int(x[j - 1]) for j in key) for x in p[len(p) - k :]
        )
        require(
            r.signed == expect and r.hits == (live if key == WIN else 0),
            "signed deficits",
        )
    selected = [r for r in rows.values() if r.selected]
    if scan:
        require(
            not selected and rows[WIN].signed == (1, 1, -1, 1) and not converged, "scan"
        )
        require(
            (path / "bank.txt").read_bytes()
            == (path.parent / "start.bank").read_bytes(),
            "changed bank",
        )
        print(
            tag,
            "work",
            d["work"],
            "exact",
            d["archive_exact"],
            rows[WIN].signed,
            flush=True,
        )
        return
    require(
        converged
        and len(selected) == 1
        and d["bank_rows"] == 21204
        and d["carry_restores"] == 1,
        d,
    )
    prices = [r.price for r in rows.values() if not r.active and r.debit > 0]
    w = rows[WIN].price
    rank = (1 + sum(v > w + 1e-8 for v in prices), sum(v >= w - 1e-8 for v in prices))
    require(
        rank == (82, 146)
        and d["archive_priced"] == sum(x > 1e-8 for x in prices) == 146,
        "LP ranking",
    )
    row = selected[0]
    require(
        (row.price == max(prices) and row.sites != WIN) if lp else row.sites == WIN,
        "selection",
    )
    if lp:
        cold = path.parent / "cold/history.txt"

        def bits(history):
            return [
                (v[1], v[2], v[6])
                for line in history.read_bytes().splitlines()[1:]
                if (v := line.split())
            ]

        require(bits(path / "history.txt") == bits(cold), "unmatched cold LP deficits")
        require(
            row.ordinal == 15975
            and row.debit == sum(int(p[-1, j - 1]) for j in row.sites) == 11,
            "LP-only selection",
        )
    new = banks.load(path / "bank.txt")
    violations = np.flatnonzero(new.evaluate(p[-1:])[:, 0] < 0)
    require(violations.tolist() == ([] if lp else [20691]), "surviving bank assignment")
    before = (path.parent / "start.bank").read_bytes().splitlines()
    after = (path / "bank.txt").read_bytes().splitlines()
    ordinal = 20691
    require(
        after.pop(1 + 21204 + ordinal)
        == (
            "P 5 "
            + str(row.debit)
            + " "
            + str(len(row.sites))
            + " "
            + " ".join(f"{j} 1" for j in row.sites)
        ).encode(),
        "new recipe",
    )
    require(
        after.pop(1 + ordinal)
        == (
            "R "
            + str(row.debit)
            + " 1 "
            + str(len(row.sites))
            + " "
            + " ".join(f"{j - 1} 1" for j in row.sites)
        ).encode(),
        "new inequality",
    )
    require(after[1:] == before[1:], "other rows changed")
    target = 4246 if lp else 4247
    charge = Fraction(d["pack_n"], d["pack_d"])
    require(d["lower"] == target and d["published"], "endpoint")
    replay(binary, path, issue, target, charge)
    print(
        tag,
        "work",
        d["work"],
        "pivots",
        d["pivots"],
        "rank",
        rank,
        "pick",
        row.sites,
        "charge",
        charge,
        "value",
        target,
        "proof",
        digest(path / "proof.txt"),
        flush=True,
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("reach", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("binary", type=Path)
    cli.add_argument(
        "--issue", action="store_true", help="run the solver in a new directory"
    )
    args = cli.parse_args()
    args.out.mkdir(exist_ok=not args.issue)
    binary = args.binary.resolve()
    data = setup(args.reach.resolve(), args.out, args.issue)
    for tag in ("scan", "cold", "carry", "lp"):
        path = args.out / tag
        if args.issue:
            run(binary, path, tag)
        assess(binary, path, tag, data, args.issue)
