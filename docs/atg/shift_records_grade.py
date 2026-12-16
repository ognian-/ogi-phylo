"""Audit pricing, rational solutions and both receipt owners for each global interval."""

import argparse
import json
from concurrent.futures import ThreadPoolExecutor
from fractions import Fraction as Q
from math import ceil
from pathlib import Path
from tempfile import TemporaryDirectory

import construct_counter_ceiling as prices
import construct_points_check as checker
import construct_records as earlier
import construct_records_bank as banks
import construct_records_grade as grade
import construct_records_pack as refit
import construct_records_run as previous
import numpy as np
import response_proof
import shift_records as s
import shift_records_run as run
from shift_records import encode, history, prior, read, require, sha, table
from shift_records_refit import folder


def reconstruct(raw, obs, ref, cache):
    header, *lines = raw.splitlines()
    require(
        header.split()
        == [b"PROJECTIONS1", str(len(ref)).encode(), str(len(lines)).encode()],
        "pool header",
    )
    pool = []
    for line in lines:
        tag, *fields = line.split()
        n, width, claim, *rest = map(int, fields)
        key = ("q", (tuple(rest[:n]), tuple(banks.pairs(rest[n:], width))))
        _, rhs = checker.price(key, obs, ref, cache)
        require(tag == b"Q" and claim == rhs, "projection debit")
        pool.append((key, rhs))
    return pool


def choose(entries, mode, limit, count):
    """Independent selection using sets of point IDs and diminishing integer weights."""
    ids = [
        i
        for i, (hit, tie) in entries.items()
        if mode in ("all", "cells") or hit or (mode == "combined" and tie)
    ]
    if mode in ("all", "cells") or len(ids) <= limit:
        return ids[:limit]
    hits, ties = [0] * count, [0] * count
    chosen = set()
    reserved = False

    def score(i):
        hit, tie = entries[i]
        value = sum(
            (1 << 21) // (hits[k] + 1) + (0 if hits[k] else 1 << 32) for k in hit
        )
        if mode == "combined":
            value += sum((1 << 20) // (ties[k] + 1) for k in tie)
            if not reserved and not hit and tie:
                value += 1 << 30
        return value

    for _ in range(limit):
        top = max((i for i in ids if i not in chosen), key=score)
        chosen.add(top)
        hit, tie = entries[top]
        reserved |= not hit
        for k in hit:
            hits[k] += 1
        for k in tie:
            ties[k] += 1
    return sorted(chosen)


def selected(pool, known, points, mode, v, cap=run.SUPPORT_LIMIT):
    if mode == "base":
        require(not any(k.startswith("proj_") for k in v), "base pool")
        return []
    entries = {}
    seen = set(known)
    for i, ((_, (_, terms)), rhs) in enumerate(pool):
        if (terms, rhs) in seen:
            continue
        seen.add((terms, rhs))
        slack = sum(points[:, c - 1] * w for c, w in terms) - rhs
        entries[i] = (set(np.flatnonzero(slack < 0)), set(np.flatnonzero(slack == 0)))
    limit = 2048 if mode == "cells" else cap
    take = choose(entries, mode, limit, len(points))
    expected = {
        "limit": limit,
        "read": len(pool),
        "unique": len(entries),
        "violating": sum(bool(hit) for hit, _ in entries.values()),
        "tight": sum(not hit and bool(tie) for hit, tie in entries.values()),
        "kept": len(take),
        "kept_tight": sum(not entries[i][0] and bool(entries[i][1]) for i in take),
        "covered": len(set().union(*(entries[i][0] for i in take))),
        "mask": sum(1 << i for i in take) if len(pool) <= 64 else 0,
    }
    for k, n in expected.items():
        require(v["proj_" + k] == n, (k, n, v["proj_" + k]))
    return [pool[i] for i in take]


def check_bank(base, keys, div, path, chosen, points, v):
    bank = banks.load(path)
    require(
        bank.rows.shape == (v["bank_rows"], v["bank_columns"])
        and bank.base == v["bank_base"] == base.base
        and bank.sites == base.sites
        and bank.labels == base.labels,
        "bank shape",
    )
    after = np.all(bank.evaluate(points) >= 0, axis=0)
    require(
        v["point_initial"] == v["point_count"] == len(points)
        and v["point_stale"] == 0
        and v["point_live"] == int(after.sum())
        and v["point_eliminated"] == int((~after).sum()) == v.get("proj_covered", 0),
        "filter",
    )
    names, divisors = refit.names(path)
    n = next((i for i, k in enumerate(keys) if k[0] == "g"), len(keys))
    require(
        names == [*keys[:n], *(k for k, _ in chosen), *keys[n:]]
        and divisors == [*div[:n], *([1] * len(chosen)), *div[n:]],
        "continuation",
    )
    idx = np.r_[0:n, n + len(chosen) : len(names)]
    require(
        not (bank.rows[idx] != base.rows).nnz
        and np.array_equal(bank.rhs[idx], base.rhs),
        "changed inherited coefficients",
    )
    for j, ((_, (_, terms)), debit) in enumerate(chosen, n):
        lo, hi = bank.rows.indptr[j : j + 2]
        row = tuple(
            zip(bank.rows.indices[lo:hi] + 1, bank.rows.data[lo:hi], strict=True)
        )
        require(row == terms and debit == bank.rhs[j], "reconstructed row")
    return bank


def audit_cover(bank, folder, objective, target):
    raw = json.loads((folder / "cover.json").read_bytes())
    upper = prices.validate(bank, raw["d"], raw["values"])
    require(upper == Q(raw["upper"]) >= objective, "covering objective")
    status = raw.get("integer_status")
    outcome = "not_tested"
    if status is not None:
        witness = folder / "point.txt"
        outcome = "unresolved"
        if witness.exists():
            point = banks.decode(witness.read_bytes(), b"POINTS2")
            require(
                len(point) == 1 and bank.verify(point)[0] == target, "integer target"
            )
            outcome = "verified"
    return {
        "cover": str(upper),
        "exact_lp": int(objective == upper),
        "integer_status": status,
        "at_record": outcome,
    }


def audit_case(study, spec, old, producer):
    name = spec["case"]
    path = study / name
    start = path / "inputs"
    root = study.parent.parent
    files = json.loads(read(root / s.PREVIOUS / "records/run.json", s.RUN))["files"]
    file = start / "bank.txt"
    read(file, files[name + "/first/bank.txt"])
    read(start / "source.pb", spec["lower_source_file_sha256"])
    read(start / "prior.txt", old["lower_proof_sha256"])
    read(start / "points.txt", files[name + "/start/points.txt"])
    wire, point_score = run.panel(study, name)
    read(start / "prices.txt", sha(wire))
    points = banks.decode(wire, b"POINTS2")
    base = banks.load(file)
    keys, div = refit.names(file)
    known = {
        (key[1][1], int(base.rhs[i])) for i, key in enumerate(keys) if key[0] == "q"
    }
    obs, ref = checker.observations(name)
    prices_cache, pools, rows, candidates = {}, {}, [], []
    for mode in run.MODES:
        trial = folder(path, mode)
        read(trial / "producer", sha((producer + "\n").encode()))
        read(trial / "source.pb", spec["lower_source_file_sha256"])
        read(trial / "argv.json", sha(encode(run.command(mode))))
        require(not (trial / "stderr").read_bytes(), "stderr")
        v = previous.parse(trial, old, "start")
        require(
            v["status"] == "verified"
            and v["converge"] == 1
            and v["pivot_limit"] == 16384
            and v["bank_loaded"] == file.stat().st_size
            and v["point_bytes"] == len(wire),
            "trial",
        )
        raw = run.proposal(study, name, mode)
        if raw:
            read(trial / "pool.txt", sha(raw))
            require(v["proj_bytes"] == len(raw), "pool bytes")
            if raw not in pools:
                pools[raw] = reconstruct(raw, obs, ref, prices_cache)
        chosen = selected(pools.get(raw, []), known, points, mode, v)
        final = trial / "bank.txt"
        bank = check_bank(base, keys, div, final, chosen, points, v)
        fitted = path / "refit" / mode
        exact = grade.check_packing(final, bank, fitted, keys)
        lp = Q(exact["lp"])
        check = audit_cover(bank, fitted, lp, int(spec["lower"]))
        pack = Q(v["pack_n"], v["pack_d"])
        bonus = Q(v["pack_extra"], v["pack_d"])
        require(
            pack <= Q(check["cover"])
            and max(v["prior"], ceil(pack + bonus)) == v["lower"],
            "native charge",
        )
        if name == "d3" and mode == "base":
            require(
                lp == Q(249835272, 31489) and check["exact_lp"] and v["lower"] == 7935,
                "d3 LP regression",
            )
        if v["published"]:
            candidates.append((trial, v["lower"]))
        if (fitted / "proof.txt").exists():
            candidates.append((fitted, exact["lp_round"]))
        rows.append(
            {
                "case": name,
                "mode": mode,
                "history": spec["lower"],
                "objective": point_score,
                "native_pack": str(pack),
                "native_bonus": str(bonus),
                "native_round": ceil(pack + bonus),
                "bank": sha(final.read_bytes()),
                **v,
                **exact,
                **check,
            }
        )
    print("checked", name, "proposals", sum(map(len, pools.values())), flush=True)
    return rows, candidates


def replay(root, binary, out, item, owners):
    spec, path, lower = item
    previous = owners[spec["lower_owner"]]
    owner = str(path.relative_to(root))
    result = history.verify(
        root,
        binary,
        out,
        spec,
        owner,
        previous["source_file_sha256"],
        sha((path / "proof.txt").read_bytes()),
    )
    prior.same_source(result, previous)
    audit = response_proof.audit(path / "source.pb", path / "proof.txt")
    require(result["lower"] == audit["lower"] == lower, "receipt")
    return result, {"owner": owner, **audit}


def audit(study, binary, out, jobs, extra):
    pin = sha(binary.read_bytes())
    root = study.parent.parent
    specs = {r["case"]: r for r in s.inputs(root)}
    premises = {r["case"]: r for r in earlier.inputs(root)}
    owners = s.baseline(root, binary, out, jobs)
    require(
        json.loads((study / "base.json").read_bytes())
        == {"binary": s.RELEASE, "history": s.PIN, "owners": owners},
        "baseline",
    )
    rows, candidates = [], []
    for name in s.TRIALS:
        case, trials = audit_case(study, specs[name], premises[name], pin)
        rows.extend(case)
        candidates.extend((specs[name], path, n) for path, n in trials)
    for record in extra:
        name, path, n = record.split(",")
        candidates.append((specs[name], study.parent / path, int(n)))
    fields = dict.fromkeys(k for r in rows for k in r)
    table(out / "trials.tsv", [{**fields, **r} for r in rows])
    with ThreadPoolExecutor(jobs) as pool:
        trials = list(
            pool.map(lambda item: replay(root, binary, out, item, owners), candidates)
        )
    receipts = [row for row, _ in trials]
    table(out / "receipts.tsv", [*owners.values(), *receipts])
    table(out / "arithmetic.tsv", [audit for _, audit in trials])
    intervals = [
        prior.consolidate(spec, owners, [x for x in receipts if x["case"] == name])
        for name, spec in specs.items()
    ]
    table(out / "intervals.tsv", intervals)
    read(binary, pin)
    result = {
        "binary": pin,
        "prior": s.PIN,
        "extra": extra,
        "historical": len(owners),
        "trials": len(rows),
        "exact_lp": sum(r["exact_lp"] for r in rows),
        "new_replays": len(receipts),
        "records": {r["case"]: r["lower"] for r in intervals if r["improvement"]},
    }
    print(result, flush=True)
    return result


def inventory(study):
    return {
        str(p.relative_to(study)): sha(p.read_bytes())
        for p in sorted(study.rglob("*"))
        if p.is_file() and p != study / "run.json"
    }


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("study", type=Path)
    cli.add_argument("binary", type=Path)
    cli.add_argument("--jobs", type=int, default=1)
    cli.add_argument("--extra", nargs="*", default=[])
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    study = args.study.resolve()
    binary = args.binary.resolve()
    manifest = study / "run.json"
    if args.check:
        evidence = json.loads(manifest.read_bytes())
        require(evidence["files"] == inventory(study), "study changed")
        with TemporaryDirectory() as work:
            fresh = Path(work) / "grade"
            report = audit(study, binary, fresh, args.jobs, evidence["extra"])
            require(inventory(fresh) == inventory(study / "grade"), "changed grade")
            require(evidence == dict(report, files=evidence["files"]), "changed ledger")
    else:
        report = audit(study, binary, study / "grade", args.jobs, args.extra)
        manifest.write_bytes(encode(dict(report, files=inventory(study))))
