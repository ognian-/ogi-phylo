"""Reopen all historical and candidate certificates independently of point prices."""

import argparse
import csv
import json
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from tempfile import TemporaryDirectory

import next_records as old
import next_records_grade as previous
import phase_records as p
import response_proof
from next_records import encode, history, prior, read, require, sha, table
from phase_records_effects import effects
from response_records import inventory


def directed(root, study, out, verifier, task, baseline, supports, folder_key):
    spec, phase, mode = task
    case = spec["case"]
    tag = f"{phase}/{mode}/{case}"
    folder = study / tag
    start = baseline[old.owner(spec, phase)]
    cmd = p.arguments(spec, phase)
    read(folder / "argv.json", sha(encode(cmd)))
    raw = read(folder / "points.txt", sha(p.point_file(study, case, mode)))
    read(root / cmd[3], start["proof_sha256"])
    literal = start["source_file_sha256"]
    read(folder / "source.pb", literal)
    require(not (folder / "stderr").read_bytes(), tag + " producer stderr")
    producer = (folder / "producer").read_text().strip()
    end = folder / "proof.txt"
    v = old.parse((folder / "stdout").read_bytes(), phase, start, end.exists())
    require((v["status"] == "verified") == ("best_lower" in v), "counter status")
    if v["status"] == "verified":
        count = int(raw.split(maxsplit=2)[1])
        require(
            v["point_bytes"] == len(raw)
            and v["point_count"] == count
            and v["point_single"] <= v["point_covered"] <= count
            and v["point_hits"] <= v["point_offers"]
            and v["point_bundles"] <= 2 * v["rounds"],
            tag + " point diagnostics",
        )
    evidence = previous.retained(supports[start["owner"]], end)
    checked = audit = None
    if end.exists():
        digest = sha(end.read_bytes())
        checked = history.verify(study, verifier, out, spec, tag, literal, digest)
        checked["owner"] = folder_key + "/" + tag
        prior.same_source(checked, start)
        require(
            checked["lower"] == v["lower"]
            and checked["version"] == 5
            and int(checked["hybrid_prime"]) == v["prime"]
            and v["candidate_bytes"] == v["write_work"] == end.stat().st_size,
            tag + " inconsistent replay",
        )
        audit = response_proof.audit(folder / "source.pb", end)
        require(
            (audit["lower"], audit["q"], audit["paid_q"], audit["q_cuts"])
            == (v["lower"], evidence["q_rows"], evidence["q_paid"], evidence["q_cuts"]),
            tag + " arithmetic audit",
        )
    elif v["status"] == "verified":
        require(not v["write_work"], "unpublished write")
    bound = checked or start
    row = {
        "case": case,
        "phase": phase,
        "mode": mode,
        "input_owner": start["owner"],
        "history": int(spec["lower"]),
        "best_tree": int(spec["upper"]),
        "gain_history": bound["lower"] - int(spec["lower"]),
        "gain_start": bound["lower"] - start["lower"],
        "verified_owner": bound["owner"],
        "prior_sha256": start["proof_sha256"],
        "proof_sha256": checked["proof_sha256"] if checked else "",
        "points_sha256": sha(raw),
        "independent_work": checked["work"] if checked else 0,
        "producer": producer,
        **evidence,
        **v,
    }
    return row, checked, audit


def contrast(group):
    a, b = group[:2]
    extra = group[2] if len(group) > 2 else {}
    expected = []
    if a["phase"] == "cold":
        expected = [p.SHUFFLED]
    elif a["case"] in prior.COLD:
        expected = [p.RESTORED]
    require(
        [r["mode"] for r in group] == p.MODES + expected,
        "mode ordering",
    )
    for k in (
        "case",
        "phase",
        "prior",
        "history",
        "prior_sha256",
        "input_owner",
        "width",
        "group_limit",
        "rounds",
    ):
        require(len({r[k] for r in group}) == 1, "mismatch " + k)
    return {
        **{k: a[k] for k in ("case", "phase", "prior", "history")},
        "conflicts": a["lower"],
        "counter": b["lower"],
        "shuffled": extra.get("lower") if p.SHUFFLED in expected else None,
        "restored": extra.get("lower") if p.RESTORED in expected else None,
        "delta": b["lower"] - a["lower"],
        "gain_history": b["gain_history"],
        "conflicts_work": a["work"],
        "counter_work": b["work"],
        "shuffled_work": extra.get("work") if p.SHUFFLED in expected else None,
        "restored_work": extra.get("work") if p.RESTORED in expected else None,
        "unresolved": sum(r["status"] != "verified" for r in group),
        **{
            k: b.get(k)
            for k in (
                "published",
                "q_rows",
                "new_q",
                "new_triangle_triples",
                "point_count",
                "point_offers",
                "point_hits",
                "point_kept",
                "point_single",
                "point_covered",
                "point_bundles",
            )
        },
    }


def unchanged(root, rows):
    raw = read(
        root / p.ARCHIVE / "trials.tsv",
        "551f54a0f2a200d664c5bfb784b8eb7ff86ff7737240142fa433ce48ac4db58f",
    )
    controls = {
        (r["case"], r["phase"]): r
        for r in csv.DictReader(raw.decode().splitlines(), delimiter="\t")
        if r["mode"] == p.CONTROL
    }
    total = 0
    for row in rows:
        if row["mode"] != p.CONTROL:
            continue
        before = controls[row["case"], row["phase"]]
        if before["prior_sha256"] != row["prior_sha256"]:
            continue
        for k in (
            "published",
            "lower",
            "status",
            "stop",
            "proof_sha256",
            "work",
            "width",
            "group_limit",
            "rounds",
        ):
            require(before[k] == str(row[k]), "earlier control changed " + k)
        total += 1
    require(total == 10, "missing historical controls")
    return total


def audit(root, study, out, binary, jobs, folder_key):
    pin = sha(binary.read_bytes())
    specs = p.inputs(root)
    baseline = p.baseline(root, binary, out, jobs)
    base = json.loads((study / "base.json").read_text())
    require(
        base["history"] == p.HISTORY and base["owners"] == baseline,
        "changed baseline",
    )
    cases = old.roster(specs, [p.CONTROL])
    tasks = [
        (s, phase, mode)
        for s, phase, _ in cases
        for mode in p.MODES + ([p.SHUFFLED] if phase == "cold" else [])
    ] + p.restored_cases(root)
    supports = {
        old.owner(s, phase): previous.support(root / old.arguments(s, phase, mode)[3])
        for s, phase, mode in cases
    }

    def check(task):
        control = task[2] == p.CONTROL
        checker = previous.check_trial if control else directed
        outcome = checker(
            root, study, out, binary, task, baseline, supports, folder_key
        )
        expected = base["binary"] if control else pin
        require(outcome[0]["producer"] == expected, "producer changed")
        return outcome

    with ThreadPoolExecutor(jobs) as pool:
        results = list(pool.map(check, tasks))
    rows = [r for r, _, _ in results]
    candidates = [c for _, c, _ in results if c]
    audits = [{"owner": c["owner"], **a} for _, c, a in results if a]
    fields = dict.fromkeys(k for r in rows for k in r)
    table(out / "trials.tsv", [{**fields, **r} for r in rows])
    table(out / "receipts.tsv", [*baseline.values(), *candidates])
    if audits:
        table(out / "arithmetic.tsv", audits)
    groups = [
        contrast([r for r in rows if (r["case"], r["phase"]) == (s["case"], phase)])
        for s, phase, _ in cases
    ]
    table(out / "pairs.tsv", groups)
    intervals = [
        prior.consolidate(
            s, baseline, [r for r in candidates if r["case"] == s["case"]]
        )
        for s in specs
    ]
    table(out / "intervals.tsv", intervals)
    summary, games = [], {}
    for trial, _, checked in results:
        if trial["phase"] == "cold":
            stats, game = effects(study, trial, checked)
            summary.append(stats)
            games[trial["case"] + "/" + trial["mode"]] = game
    table(out / "effects.tsv", summary)
    (out / "games.json").write_bytes(encode(games))
    read(binary, pin)
    result = {
        "history": p.HISTORY,
        "verifier": pin,
        "study": folder_key,
        "producers": sorted({r["producer"] for r in rows}),
        "unchanged_controls": unchanged(root, rows),
        "initial_replays": len(baseline),
        "new_replays": len(candidates),
        "unresolved": sum(g["unresolved"] for g in groups),
        "gains": {r["case"]: r["improvement"] for r in intervals if r["improvement"]},
    }
    print(result, flush=True)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("study", type=Path)
    parser.add_argument("binary", type=Path)
    parser.add_argument("--jobs", type=int, default=1)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    root, study, binary = (
        args.archive.resolve(),
        args.study.resolve(),
        args.binary.resolve(),
    )
    manifest = study / "run.json"
    if args.check:
        result = json.loads(manifest.read_text())
        require(inventory(study) == result["files"], "archive changed")
        with TemporaryDirectory() as work:
            fresh = Path(work) / "replay"
            new = audit(root, study, fresh, binary, args.jobs, result["study"])
            require(inventory(fresh) == inventory(study / "grade"), "changed replay")
            require(result == dict(new, files=result["files"]), "changed ledger")
    else:
        new = audit(
            root,
            study,
            study / "grade",
            binary,
            args.jobs,
            str(study.relative_to(root)),
        )
        manifest.write_bytes(encode(dict(new, files=inventory(study))))


if __name__ == "__main__":
    main()
