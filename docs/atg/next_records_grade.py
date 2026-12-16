"""Validate all ten historical intervals, native trial outputs and retained recipes."""

import argparse
import csv
import json
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from tempfile import TemporaryDirectory

import response_proof
from next_records import (
    HISTORY,
    MODES,
    arguments,
    encode,
    history,
    inputs,
    owner,
    parse,
    prior,
    read,
    require,
    roster,
    sha,
    stage_base,
    table,
)
from response_records import ingredients, inventory


def support(proof):
    """Identify q rows by named ranks and weighted site list.

    Also compare simple triangle supports by site triple. A replacement of
    panel ranks for one edge leaves that triple unchanged.
    """
    shapes = {}
    triangles = set()
    with proof.open("rb") as stream:
        for line in stream:
            if not line.startswith(b"topology_certify_hybrid S "):
                continue
            row = dict(x.split("=", 1) for x in line.decode().split()[2:])
            kind = row["kind"]
            if kind not in ("q", "g"):
                continue
            terms = tuple(
                tuple(map(int, t.split(":"))) for t in row["terms"].split(",")
            )
            n = int(row["index"])
            if kind == "q":
                ranks = tuple(i for _, i in terms[:n])
                shapes[int(row["ordinal"])] = (ranks, terms[n:])
            elif (
                n == 2
                and len(terms) == 3
                and all(i in shapes and c == 1 for i, c in terms)
            ):
                factors = [shapes[i][1] for i, _ in terms]
                if all(len(a) == 2 and all(c == 1 for _, c in a) for a in factors):
                    sites = frozenset(i for a in factors for i, _ in a)
                    if len(sites) == 3 and len(set(factors)) == 3:
                        triangles.add(sites)
    return set(shapes.values()), triangles


def retained(start, end):
    previous, triangles = start
    shapes, new_triples = support(end) if end.exists() else (set(), set())
    return {
        **ingredients(end),
        "new_q": len(shapes - previous),
        "triangle_triples": len(new_triples),
        "new_triangle_triples": len(new_triples - triangles),
    }


def check_trial(root, study, out, verifier, task, baseline, old_support, folder_key):
    spec, phase, mode = task
    case = spec["case"]
    tag = f"{phase}/{mode}/{case}"
    folder = study / tag
    previous = baseline[owner(spec, phase)]
    cmd = arguments(spec, phase, mode)
    require(json.loads((folder / "argv.json").read_text()) == cmd, tag + " arguments")
    literal = previous["source_file_sha256"]
    read(folder / "source.pb", literal)
    require(not (folder / "stderr").read_bytes(), tag + " producer stderr")
    producer = (folder / "producer").read_text().strip()
    require(len(producer) == 64 and int(producer, 16) > 0, "producer pin")
    end = folder / "proof.txt"
    v = parse((folder / "stdout").read_bytes(), phase, previous, end.exists())
    require(("shape_panels" in v) == (mode != "widen"), "shape diagnostics")
    require(("conflict_probes" in v) == (mode == "conflicts"), "conflict diagnostics")
    if mode == "conflicts":
        require((v["status"] == "verified") == ("best_lower" in v), "conflict status")
        require(
            {
                "price_vectors",
                "conflict_pairs",
                "conflict_triangles",
                "spread_moves",
                "bundle_rows",
                "complementary",
            }
            <= v.keys(),
            "missing conflict fields",
        )
    checked = None
    evidence = retained(old_support[previous["owner"]], end)
    audit = None
    if end.exists():
        digest = sha(end.read_bytes())
        checked = history.verify(study, verifier, out, spec, tag, literal, digest)
        checked["owner"] = folder_key + "/" + tag
        prior.same_source(checked, previous)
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
    bound = checked or previous
    row = {
        "case": case,
        "phase": phase,
        "mode": mode,
        "input_owner": previous["owner"],
        "history": int(spec["lower"]),
        "best_tree": int(spec["upper"]),
        "gain_history": bound["lower"] - int(spec["lower"]),
        "gain_start": bound["lower"] - previous["lower"],
        "verified_owner": bound["owner"],
        "prior_sha256": previous["proof_sha256"],
        "proof_sha256": checked["proof_sha256"] if checked else "",
        "independent_work": checked["work"] if checked else 0,
        "producer": producer,
        **evidence,
        **v,
    }
    return row, checked, audit


def contrast(group):
    a, b, c = group
    require([r["mode"] for r in group] == list(MODES), "modes")
    for field in (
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
        require(len({r[field] for r in group}) == 1, "mismatch " + field)
    return {
        **{k: a[k] for k in ("case", "phase", "prior", "history")},
        **{r["mode"]: r["lower"] for r in group},
        "delta_widen": c["lower"] - a["lower"],
        "delta_shapes": c["lower"] - b["lower"],
        "gain_history": c["gain_history"],
        **{r["mode"] + "_work": r["work"] for r in group},
        "unresolved": sum(r["status"] != "verified" for r in group),
        **{
            k: c.get(k, 0)
            for k in (
                "published",
                "q_rows",
                "new_q",
                "new_triangle_triples",
                "conflict_pairs",
                "conflict_triangles",
                "spread_moves",
                "bundle_rows",
                "complementary",
            )
        },
    }


def historical(root, rows):
    """Compare only starts whose actual input proof predates this round."""
    pin = "4686e97851d8a2d7987fdc7a0e33156dac4451a644c55d8bf9d582838dda8347"
    raw = read(root / "atg-response.ipIBLdJA/records/trials.tsv", pin)
    old = {
        (r["case"], r["phase"], r["mode"]): r
        for r in csv.DictReader(raw.decode().splitlines(), delimiter="\t")
    }
    matched = 0
    for row in rows:
        mode = {"widen": "control", "shapes": "joint"}.get(row["mode"])
        if mode is None:
            continue
        phase = "native" if row["phase"] == "record" else "cold"
        before = old[row["case"], phase, mode]
        if before["prior_sha256"] != row["prior_sha256"]:
            continue
        require(
            all(
                str(row[k]) == before[k]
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
                )
            ),
            "changed earlier control",
        )
        matched += 1
    require(matched == 16, "wrong historical comparator count")
    return matched


def audit(root, study, out, binary, jobs, folder_key):
    pin = sha(binary.read_bytes())
    specs = inputs(root)
    baseline = stage_base(root, binary, out, jobs)
    previous = json.loads((study / "base.json").read_text())
    require(
        previous["history"] == HISTORY and previous["owners"] == baseline,
        "changed baseline",
    )
    tasks = roster(specs, MODES)
    old_support = {}
    for s, phase, mode in tasks:
        first = owner(s, phase)
        if first not in old_support:
            old_support[first] = support(root / arguments(s, phase, mode)[3])

    def check(task):
        return check_trial(
            root, study, out, binary, task, baseline, old_support, folder_key
        )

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
    groups = [contrast(rows[i : i + 3]) for i in range(0, len(rows), 3)]
    require(len(groups) == len(prior.OPEN) + len(prior.COLD), "missing comparison")
    table(out / "pairs.tsv", groups)
    intervals = [
        prior.consolidate(
            s, baseline, [r for r in candidates if r["case"] == s["case"]]
        )
        for s in specs
    ]
    table(out / "intervals.tsv", intervals)
    read(binary, pin)
    result = {
        "history": HISTORY,
        "verifier": pin,
        "study": folder_key,
        "producers": sorted({r["producer"] for r in rows}),
        "unchanged_controls": historical(root, rows),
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
        previous = json.loads(manifest.read_text())
        require(inventory(study) == previous["files"], "archive changed")
        with TemporaryDirectory() as work:
            fresh = Path(work) / "replay"
            new = audit(root, study, fresh, binary, args.jobs, previous["study"])
            require(inventory(fresh) == inventory(study / "grade"), "changed replay")
            require(previous == dict(new, files=previous["files"]), "changed ledger")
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
