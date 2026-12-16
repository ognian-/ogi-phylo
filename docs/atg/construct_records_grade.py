"""Audit bank continuations, refit solutions and all proposed global record receipts."""

import argparse
import json
from concurrent.futures import ThreadPoolExecutor
from fractions import Fraction as Q
from math import ceil
from pathlib import Path
from tempfile import TemporaryDirectory

import construct_points
import construct_records as c
import construct_records_bank as banks
import construct_records_pack as refit
import construct_records_run as run
import hybrid
import native_hybrid
import numpy as np
import response_proof
from construct_records import encode, history, prior, read, require, sha, table
from response_records import inventory

REFITS = {
    "first": "external",
    "second": "external-more",
    "frozen": "external-frozen",
    "third": "external-third",
}


def projected(raw):
    keys = []
    for kind, index, terms, n, d in native_hybrid.proposals(raw["terms"]):
        row = {
            "kind": kind,
            "index": index,
            "terms": ",".join(f"{i}:{v}" for i, v in terms),
        }
        key = construct_points.recipe(row, keys)
        keys.append(key)
        yield key, Q(n, d)


def check_packing(path, bank, folder, stage_keys):
    raw = (folder / "run.json").read_bytes()
    info = json.loads(raw)
    require(info["bank"] == sha(path.read_bytes()), "unmatched refit input")
    summary = {
        "lp_status": info["status"],
        "lp_seconds": info["seconds"],
        "report_pin": sha(raw),
    }
    if info["status"]:
        require(
            not (folder / "proof.txt").exists(),
            "unresolved refit unexpectedly published",
        )
        return summary
    solution = (folder / "solution.json").read_bytes()
    obj = json.loads(solution)
    if "receipt" in info:
        read(folder / "proof.txt", info["receipt"])
    else:
        require(not (folder / "proof.txt").exists(), "unexpected refit receipt")
    keys, divisors = refit.names(path)
    indices = {k: j for j, k in enumerate(keys)}
    chosen = {}
    known = set(stage_keys)
    new = {"m": 0, "q": 0, "g": 0}
    for key, mass in projected(obj):
        require(key in indices, "foreign recipe")
        if key not in known:
            new[key[0]] += 1
        if not mass:
            continue
        i = indices[key]
        start, end = bank.rows.indptr[i : i + 2]
        row = {
            int(j) if j < bank.sites else ("occ", int(j)): Q(int(v), divisors[i])
            for j, v in zip(
                bank.rows.indices[start:end], bank.rows.data[start:end], strict=True
            )
        }
        chosen[i] = (row, Q(int(bank.rhs[i]), divisors[i]), mass)
    total, *state = hybrid.exact(bank.base, chosen)
    bonus = (
        hybrid.mod_extra(*state, obj["prime"], cap=4096)[0] if obj["prime"] else Q(0)
    )
    require(
        total == Q(info["total"]) == Q(obj["total"])
        and bonus == Q(info["bonus"]) == Q(obj["bonus"])
        and ceil(total + bonus) == obj["endpoint"] == info["endpoint"],
        "exact refit",
    )
    return {
        **summary,
        "solution_pin": sha(solution),
        "lp": str(total),
        "lp_extra": str(bonus),
        "lp_round": ceil(total + bonus),
        "new_q": new["q"],
        "new_m": new["m"],
        "new_g": new["g"],
    }


def audit_case(root, study, s, controls, producer):
    name = s["case"]
    path = study / name
    basis = study / "inputs" / name
    raw, labels, control = c.initial(root, s, controls)
    read(basis / "points.txt", sha(raw))
    read(basis / "labels.json", sha(labels))
    rows, proposals = [], []
    banks_by_stage = {}
    best = int(s["lower"])
    report = {
        "case": name,
        "prior": best,
        "historic_counter": best,
        "conflicts_work": control["conflicts_work"],
        "counter_work": control["counter_work"],
    }
    for stage, prev in run.PREDECESSOR.items():
        folder = path / stage
        prev_bank = banks_by_stage.get(prev)
        read(folder / "producer", sha((producer + "\n").encode()))
        read(folder / "source.pb", s["lower_source_file_sha256"])
        read(folder / "argv.json", sha(encode(run.arguments(s, stage))))
        require(not (folder / "stderr").read_bytes(), "producer diagnostic")
        v = run.parse(folder, s, stage)
        require(v["status"] == "verified", "unresolved producer")
        price = (folder / "points.txt").read_bytes()
        generation = json.loads((folder / "generation.json").read_text())
        require(len(price) == v["point_bytes"], "price wire")
        file = folder / "bank.txt"
        bank = banks.load(file)
        banks_by_stage[stage] = bank
        if prev is None:
            start_keys = refit.names(file)[0]
        fingerprint = sha(file.read_bytes())
        require(
            bank.rows.shape == (v["bank_rows"], v["bank_columns"])
            and bank.base == v["bank_base"],
            "bank shape",
        )
        require(
            v["bank_loaded"]
            == ((path / prev / "bank.txt").stat().st_size if prev else 0),
            "bank import",
        )
        if stage in ("start", "frozen"):
            require(price == raw and generation["kind"] == "fixed", "frozen controls")
        else:
            points = banks.decode(price, b"POINTS2")
            if stage == "first":
                require(
                    np.array_equal(points, banks.seed(prev_bank, basis, best)),
                    "restored seed",
                )
            target = run.goal(s, stage, path / prev, run.parse(path / prev, s, prev))
            scores = prev_bank.verify(points)
            require(
                np.all(scores == generation["objective"])
                and target == generation["target"] <= scores[0]
                and (generation["target_status"] == "found")
                == bool(scores[0] == target),
                "objective",
            )
            after = np.all(bank.evaluate(points) >= 0, axis=0)
            require(
                v["point_initial"] == v["point_count"] == len(points)
                and v["point_stale"] == 0
                and v["point_live"] == int(after.sum())
                and v["point_eliminated"] == int((~after).sum()),
                "filter",
            )
        if v["published"]:
            proposals.append(folder)
        exact = {}
        if stage in REFITS:
            owner = "recovery" if name == "d3" and stage == "first" else REFITS[stage]
            external = study.parent / owner / name
            exact = check_packing(file, bank, external, start_keys)
            if (external / "proof.txt").exists():
                proposals.append(external)
            require(
                bool((external / "proof.txt").exists())
                == (exact.get("lp_round", 0) > best),
                "refit publication",
            )
        pack = Q(v["pack_n"], v["pack_d"]) if v["pack_d"] else None
        extra = Q(v["pack_extra"], v["pack_d"]) if pack is not None else None
        if pack is not None:
            require(ceil(pack + extra) <= v["lower"], "retained native lower")
        row = {
            "case": name,
            "stage": stage,
            "price": generation["kind"],
            "point_score": generation.get("objective"),
            "target": generation.get("target"),
            "target_status": generation.get("target_status"),
            "generate_seconds": generation["generation_seconds"],
            "bank": fingerprint,
            "native_pack": str(pack) if pack is not None else None,
            "native_bonus": str(extra) if extra is not None else None,
            **v,
            **exact,
        }
        rows.append(row)
        report[stage + "_native"] = v["lower"]
        if stage in REFITS:
            report[stage + "_refit"] = exact.get("lp_round")
        if stage in ("second", "third"):
            report[stage + "_target"] = generation["target"]
            report[stage + "_point"] = generation["objective"]
    report["renewed_work"] = sum(r["work"] for r in rows if r["stage"] != "frozen")
    report["frozen_work"] = next(r["work"] for r in rows if r["stage"] == "frozen")
    print("checked banks", name, flush=True)
    return rows, proposals, report


def replay(root, out, binary, s, folder, previous):
    proof = folder / "proof.txt"
    pin = sha(proof.read_bytes())
    owner = str(folder.relative_to(root))
    result = history.verify(
        root, binary, out, s, owner, previous["source_file_sha256"], pin
    )
    prior.same_source(result, previous)
    audit = response_proof.audit(folder / "source.pb", proof)
    require(result["lower"] == audit["lower"] > previous["lower"], "strict record")
    return result, {"owner": owner, **audit}


def audit(root, study, binary, out, jobs, extra):
    pin = sha(binary.read_bytes())
    specs = c.inputs(root)
    old = c.baseline(root, binary, out, jobs)
    require(
        json.loads((study / "base.json").read_text())
        == {"binary": c.BINARY, "history": c.PIN, "owners": old},
        "historical inputs",
    )
    controls = c.old_controls(root)
    producer = sha((study.parent / "pre/install/bin/larch3").read_bytes())
    cases = [s for s in specs if int(s["gap"])]

    def check(s):
        return audit_case(root, study, s, controls, producer)

    with ThreadPoolExecutor(jobs) as pool:
        results = list(pool.map(check, cases))
    rows = [r for trials, _, _ in results for r in trials]
    fields = dict.fromkeys(k for r in rows for k in r)
    table(out / "trials.tsv", [{**fields, **r} for r in rows])
    reports = [r for _, _, r in results]
    candidates = [
        (s, path)
        for s, (_, folders, _) in zip(cases, results, strict=True)
        for path in folders
    ]
    for key in extra:
        folder = study.parent / key
        s = next(s for s in cases if s["case"] == folder.name)
        candidates.append((s, folder))
    require(len({p for _, p in candidates}) == len(candidates), "duplicate owner")

    def verify(t):
        s, path = t
        return replay(root, out, binary, s, path, old[s["lower_owner"]])

    with ThreadPoolExecutor(jobs) as pool:
        outputs = list(pool.map(verify, candidates))
    receipts = [r for r, _ in outputs]
    table(out / "receipts.tsv", [*old.values(), *receipts])
    table(out / "arithmetic.tsv", [a for _, a in outputs])
    intervals = [
        prior.consolidate(s, old, [r for r in receipts if r["case"] == s["case"]])
        for s in specs
    ]
    table(out / "intervals.tsv", intervals)
    final = {r["case"]: r["lower"] for r in intervals}
    table(out / "pairs.tsv", [{**r, "verified": final[r["case"]]} for r in reports])
    read(binary, pin)
    result = {
        "verifier": pin,
        "producer": producer,
        "prior": c.PIN,
        "extra": extra,
        "historical": len(old),
        "new_replays": len(receipts),
        "trials": len(rows),
        "records": {r["case"]: r["lower"] for r in intervals if r["improvement"]},
    }
    print(result, flush=True)
    return result


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("study", type=Path)
    cli.add_argument("binary", type=Path)
    cli.add_argument("--jobs", type=int, default=1)
    cli.add_argument(
        "--extra", nargs="*", default=["points/joint/d1", "points/joint/d3"]
    )
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    root, study, binary = (
        args.archive.resolve(),
        args.study.resolve(),
        args.binary.resolve(),
    )
    manifest = study / "run.json"
    if args.check:
        evidence = json.loads(manifest.read_text())
        require(evidence["files"] == inventory(study), "study changed")
        with TemporaryDirectory() as work:
            fresh = Path(work) / "grade"
            report = audit(root, study, binary, fresh, args.jobs, evidence["extra"])
            require(inventory(fresh) == inventory(study / "grade"), "changed grade")
            require(evidence == dict(report, files=evidence["files"]), "changed ledger")
    else:
        report = audit(root, study, binary, study / "grade", args.jobs, args.extra)
        manifest.write_bytes(encode(dict(report, files=inventory(study))))
