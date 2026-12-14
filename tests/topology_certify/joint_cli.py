"""Exercise the joint controller and fresh-process replay on generated native trees."""

import argparse
import json
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

from repl import binary_shapes, check_identity, load_fixture, require, score_tree
from replay import native, parse_tree

REPLAY = Path(__file__).resolve().parents[2] / "tools/larch3_joint_replay.py"


def invoke(command, cwd, exit_code):
    # The native controller must work independently of Python or a shell on PATH.
    run = subprocess.run(
        command,
        cwd=cwd,
        check=False,
        text=True,
        stdin=subprocess.DEVNULL,
        capture_output=True,
        timeout=75,
        env=os.environ | {"PATH": str(cwd / "empty-path")},
    )
    require(
        run.returncode == exit_code if exit_code is not None else run.returncode > 0,
        f"{command} gave {run.returncode}, expected {exit_code}\n"
        f"{run.stdout[:800]}\n{run.stderr[:1200]}",
    )
    return run.stdout


def replay(binary, out, summary):
    command = [sys.executable, "-B", REPLAY, out, "--larch3", binary]
    if summary is None:
        invoke(command, out.parent, None)
        return
    row = json.loads(invoke(command, out.parent, 0))
    for k in (
        "lower_bound",
        "upper_bound",
        "gap",
        "globally_optimal",
        "observations_sha256",
        "reference_sha256",
        "status",
    ):
        require(row[k] == summary[k], (k, row, summary))
    require(row["proofs"] == len(summary["proofs"]), row)


def check_literal(path, summary):
    graph = native(path)
    observations, _, _, total, ua = parse_tree(graph, literal=True)
    check_identity(summary, observations, graph.reference, graph.reference_id)
    return total, ua


def joint(binary, source, out, *options, status, rounds=0):
    command = [
        binary,
        "joint",
        "--source",
        source,
        "--out",
        out,
        "--seconds",
        "60",
        "--search-seconds",
        "20",
        "--rounds",
        str(rounds),
        "--memory-mib",
        "1024",
        *options,
    ]
    invoke(command, out.parent, {"invalid": 2, "optimal": 0}.get(status, 3))
    manifest = out / "RESULT.json"
    if status == "invalid":
        require(not manifest.exists(), f"invalid input published {manifest}")
        return
    summary = json.loads(manifest.read_text())
    require(summary["controller"] == "joint" and summary["status"] == status, summary)
    require(summary["globally_optimal"] is (status == "optimal"), summary)
    check_literal(source, summary)
    lower, upper = summary["lower_bound"], summary["upper_bound"]
    if lower is None or upper is None:
        require(summary["gap"] is None and status == "unresolved", summary)
    else:
        require(lower <= upper and summary["gap"] == upper - lower, summary)
        require((lower == upper) == summary["globally_optimal"], summary)
    best = summary["best_checked"]
    if best is not None:
        path = (out / best["path"]).resolve(strict=True)
        require(path.is_relative_to(out), f"nonlocal witness {path}")
        require(
            check_literal(path, summary) == (best["TOTAL"], best["actual_UA"]), best
        )
        require(lower is None or lower <= best["TOTAL"], summary)
    events = [json.loads(s) for s in (out / "LEDGER.jsonl").read_text().splitlines()]
    profiles = [e for e in events if e["event"] == "profile"]
    require(profiles and profiles[0]["kind"] == "founder", events)
    for entry in profiles:
        for key in ("observations_sha256", "reference_sha256"):
            require(entry[key] == summary[key], entry)
        if entry["tree"]:
            require(
                check_literal(out / entry["file"], summary)
                == (entry["total"], entry["actual_ua"]),
                entry,
            )
    proofs = [e for e in events if e["event"] == "proof"]
    require(len(proofs) == summary["attempts"], summary)
    require([e["dir"] for e in proofs if e["verified"]] == summary["proofs"], events)
    require(all(e["verified"] or not e["guided"] for e in proofs), events)
    for endpoint, aggregate in (("lower", max), ("upper", min)):
        key = endpoint + "_bound"
        verified = {
            e["dir"]: e[key] for e in proofs if e["verified"] and e[key] is not None
        }
        require(summary[key] == aggregate(verified.values(), default=None), events)
        if verified:
            require(verified[summary[endpoint + "_proof"]] == summary[key], events)
    require(summary["searches"] <= rounds, summary)
    replay(binary, out, summary)
    return summary, events


def reject_changed_manifest(binary, out, summary):
    manifest = out / "RESULT.json"
    original = manifest.read_bytes()
    try:
        for key, value in (
            ("lower_bound", summary["lower_bound"] - 1),
            ("observations_sha256", "0" * 64),
            ("reference_sha256", "0" * 64),
            ("proofs", summary["proofs"] * 2),
        ):
            manifest.write_text(json.dumps({**summary, key: value}))
            replay(binary, out, None)
    finally:
        manifest.write_bytes(original)
    # A saved command is informational. Replay must build its own invocation.
    script = out / summary["proofs"][0] / "verify.l3"
    script.write_text("invalid replay command\n")
    replay(binary, out, summary)


def exact(binary, root):
    # The fixed UA adds one change on the first site. Enumerate all rooted
    # binary trees so the closure check is independent of the native bound.
    leaves = {"a": b"CCA", "b": b"CCA", "c": b"CAC", "d": b"CAC"}
    reference = b"AAA"
    shape = (("a", "b"), ("c", "d"))
    optimum = min(
        score_tree(t, leaves, reference)[0] for t in binary_shapes(tuple(leaves))
    )
    require(score_tree(shape, leaves, reference) == (optimum, 1) == (3, 1), optimum)
    source = load_fixture(root / "exact.pb", reference, leaves, [shape])
    out = root / "closed"
    summary, _ = joint(binary, source, out, status="optimal", rounds=1)
    require(summary["searches"] == 0 and summary["lower_bound"] == optimum, summary)
    require(summary["stop"] == "optimum", summary)
    require(summary["best_checked"]["actual_UA"] == 1, summary)
    require(summary["proofs"] and not (out / "search-000000").exists(), summary)
    reject_changed_manifest(binary, out, summary)
    return out / summary["proofs"][0]


def fixtures(root):
    # Two distinct topologies on one named basis. Both tie choices on the
    # UA edge can be optimal, so check the UA of each actual exported tree.
    reference = b"A" * 16
    leaves = dict(
        zip(
            "0123456789",
            (
                b"ACCACCCACACAACAC",
                b"CACCAACCCCCAACAA",
                b"CAAACAAACAACAACA",
                b"ACCCACCCCAACAACA",
                b"CACCCACCCCCCAAAC",
                b"CAAAAACCCCCCCCAC",
                b"CACCCACAAACACCCA",
                b"CCCCACCAACCACAAA",
                b"CCAACCCACCCAAACA",
                b"AAACCAAACACACAAA",
            ),
            strict=True,
        )
    )
    founder = ((("0", "1"), ("2", ("3", "4"))), (("5", "6"), ("7", ("8", "9"))))
    donor = ((("9", "6"), ("4", ("5", "1"))), (("3", "2"), ("0", ("7", "8"))))
    require(score_tree(founder, leaves, reference)[0] == 56, "founder score")
    require(score_tree(donor, leaves, reference)[0] == 48, "donor score")
    source = load_fixture(root / "source.pb", reference, leaves, [founder])
    tree = load_fixture(root / "tree.pb", reference, leaves, [donor])
    close = ((("9", "6"), ("4", ("5", "0"))), (("3", "2"), ("1", ("7", "8"))))
    require(score_tree(close, leaves, reference)[0] == 51, "alternate score")
    load_fixture(root / "close.pb", reference, leaves, [close])
    dag = load_fixture(root / "dag.pb", reference, leaves, [founder, donor])
    changed = {**leaves, "0": b"C" + leaves["0"][1:]}
    wrong = load_fixture(root / "wrong.pb", reference, changed, [donor])
    other = load_fixture(root / "other.pb", b"G" + reference[1:], leaves, [donor])
    return source, tree, dag, wrong, other


def check_search(out, events, summary, guided, capped):
    searches = [e for e in events if e["event"] == "search"]
    require(
        len(searches) == summary["searches"] == summary["settings"]["rounds"], events
    )
    job = searches[0]
    require(job["dir"] == "search-000000" and job["guided"] is guided, job)
    donors = [
        e["tree"]
        for e in events
        if e.get("kind") == "donor" and e["event"] == "profile"
    ]
    require(donors == [True, False], events)
    require(job["start_total"] == 48 and job["total"] < 48 and job["improved"], job)
    require(job["qualified"] is not capped, job)
    later = events[events.index(job) + 1 :]
    improvements = [
        e for e in later if e["event"] == "proof" and e["reason"] == "improvement"
    ]
    require(improvements and improvements[0]["verified"], later)
    require(improvements[0]["upper_bound"] <= job["total"], improvements)
    if len(searches) > 1:
        # A second search must draw from the improved witness's proof.
        next_job = searches[1]
        fresh = improvements[0]
        require(next_job["start_total"] == job["total"], next_job)
        require(events.index(fresh) < events.index(next_job), later)
        require(fresh["guided"] and next_job["guide_proof"] == fresh["dir"], later)

    # Check that the proof supplied an actual signal before the search,
    # and that the child jobs received it only in the guided run.
    preceding = events[: events.index(job)]
    guides = [e for e in preceding if e["event"] == "proof" and e["guided"]]
    require(bool(guides) == guided, events)
    if guided:
        (guide,) = guides
        require(guide["dir"] == job["guide_proof"] and guide["verified"], guide)
        require(
            guide["guide_method"] != "none" and 0 < guide["positive_sites"] <= 16, guide
        )
    else:
        require("guide_proof" not in job, job)
    probes = [
        e
        for e in later
        if e.get("reason") in ("score_then_distance", "diversity", "score")
    ]
    require(len(probes) == 1 and probes[0]["verified"], probes)
    require(
        probes[0]["reason"] == ("score_then_distance" if guided else "score"), probes
    )
    require((probes[0]["min_site_distance"] > 0) == guided, probes)
    directory = out / job["dir"]
    child = json.loads((directory / "RESULT.json").read_text())
    require(child["status"] == "checked" and child["controller"] == "native", child)
    require(job["qualified"] == (child["plateau"]["status"] == "qualified"), job)
    require(job["exact"] == child["terminal_chart_exact"], job)
    score = child["best_checked"]["score"]
    require(
        (job["total"], job["actual_ua"]) == (score["TOTAL"], score["actual_UA"]), job
    )
    require(child["settings"].get("guide_sites", 0) == (16 if guided else 0), child)
    records = [
        json.loads(line)
        for line in (directory / "LEDGER.jsonl").read_text().splitlines()
    ]
    paths = [e for e in records if e.get("kind") == "paths"]
    require(paths and any(e.get("guide_sites") == 16 for e in paths) == guided, job)
    if capped:
        require(
            any(
                not e["complete"] and e["work"] <= 1 and e["stop"] == "work_cap"
                for e in paths
            ),
            paths,
        )
    require(any(e.get("kind") == "exchange" and e["verified"] for e in records), job)


def invalid_options(binary, root, source):
    out = root / "bad-options"
    cli = [binary, "joint", "--source", source, "--out", out]
    for args in (
        ["--proof-work", "0"],
        ["--verify-work", "0"],
        ["--path-work", "0"],
        ["--rounds", "9"],
        ["--search-seconds", "15"],
        ["--memory-mib", "1023"],
        ["--seconds", str(1 << 64)],
        ["--unguided", "--unguided"],
        ["--diverse-proofs", "--diverse-proofs"],
        ["--proof-candidates", "7"],
        ["--donor", source] * 7,
    ):
        invoke([*cli, *args], root, 2)
        require(not out.exists(), f"bad joint options created output: {args}")


def check_prices(binary, root, source):
    sys.path.insert(0, str(REPLAY.parents[1] / "docs/atg"))
    from native_hybrid import attach

    # S is the founder (56), W the first donor (48). The distinct-state
    # floor is 16. Spending the five sites in weight row zero adds 7,
    # leaving eleven nonzero residual prices and preserving the prior 40.
    prior = root / "priced"
    shutil.copytree(root / "guided/proof-000000", prior)
    proof = prior / "proof.txt"
    original = proof.read_text()
    proposal = {"total": "23", "terms": [["w", 0, 1, 1]]}
    proof.write_text(attach(original, proposal))
    for mode in ("proof", "guided", "unguided"):
        options = ["--unguided"] if mode == "unguided" else []
        summary, events = joint(
            binary,
            source,
            root / f"prices-{mode}",
            "--prior",
            prior,
            "--proof-candidates",
            "0",
            *options,
            status="bounded",
            rounds=0 if mode == "proof" else 1,
        )
        profiles = [e for e in events if e["event"] == "profile"]
        require(
            [(e["kind"], e["total"]) for e in profiles[:3]]
            == [("founder", 56), ("prior_source", 56), ("prior_witness", 48)],
            profiles,
        )
        imported, incumbent, *_ = [e for e in events if e["event"] == "proof"]
        require(imported["reason"] == "prior" and imported["version"] == 5, imported)
        require(imported["verified"] and imported["lower_bound"] == 40, imported)
        require(incumbent["reason"] == "incumbent" and incumbent["verified"], incumbent)
        require(incumbent["candidate"] == profiles[2]["index"], incumbent)
        if mode == "proof":
            best = summary["best_checked"]
            require(best["literal_sha256"] == profiles[2]["literal_sha256"], best)
            require(best["TOTAL"] == summary["upper_bound"] == 48, summary)
            continue
        (job,) = [e for e in events if e["event"] == "search"]
        require(job["start_total"] == 48 and job["guided"] == (mode == "guided"), job)
        if mode == "guided":
            require(incumbent["price_proof"] == imported["dir"], incumbent)
            require(incumbent["guided"] and job["guide_proof"] == incumbent["dir"], job)
        else:
            require(all("price_proof" not in e for e in events), events)

    # Even though the earlier 40 still dominates this false 24, reject
    # the proposed price vector before profiling it as a valid prior.
    proof.write_text(attach(original, {**proposal, "total": "24"}))
    out = root / "prices-invalid"
    joint(binary, source, out, "--prior", prior, status="invalid", rounds=1)
    require(not (out / "search-000000").exists(), "unverified prices used for search")


def exercise(binary, root):
    different_basis = exact(binary, root)
    source, tree, dag, wrong, other = fixtures(root)
    originals = {p: p.read_bytes() for p in root.glob("*.pb")}
    invalid_options(binary, root, source)
    for order, flag, choice, distance in (
        ("score_then_distance", [], 2, 7),
        ("diversity", ["--diverse-proofs"], 1, 16),
        ("score", ["--unguided"], 2, 0),
    ):
        _, events = joint(
            binary,
            tree,
            root / order,
            "--donor",
            source,
            "--donor",
            root / "close.pb",
            *flag,
            status="bounded",
        )
        (probe,) = [row for row in events if row.get("reason") == order]
        require(
            probe["candidate"] == choice and probe["min_site_distance"] == distance,
            probe,
        )
    joint(binary, dag, root / "dag-source", status="invalid")
    for invalid in (wrong, other):
        joint(
            binary,
            source,
            root / invalid.stem,
            "--donor",
            dag,
            "--donor",
            invalid,
            status="invalid",
        )

    out = root / "baseline"
    base, _ = joint(binary, source, out, status="bounded")
    require(base["proofs"] and base["upper_bound"] == 56, base)
    prior = out / base["proofs"][0]
    # One oversize prior cannot evict sealed evidence, consume a huge copy
    # or prevent the next proof. This run has 384 MiB of verifier scratch.
    oversize = root / "oversize"
    oversize.mkdir()
    shutil.copyfile(source, oversize / "source.pb")
    with (oversize / "proof.txt").open("wb") as stream:
        stream.truncate((384 << 20) + 1)
    mixed = root / "mixed"
    bounded, records = joint(
        binary, source, mixed, "--prior", prior, "--prior", oversize, status="bounded"
    )
    attempts = [e for e in records if e["event"] == "proof"]
    require([e["verified"] for e in attempts] == [True, False, True], attempts)
    require(attempts[1]["stop"] == "memory_limit", attempts)
    require(not (mixed / attempts[1]["dir"] / "proof.txt").exists(), attempts)
    require(
        bounded["lower_proof"] == bounded["upper_proof"] == attempts[0]["dir"], bounded
    )

    # A producer stop must preserve the prior interval. A better literal
    # may be exported without becoming a verified endpoint.
    resumed, events = joint(
        binary,
        tree,
        root / "resumed",
        "--prior",
        prior,
        "--proof-work",
        "1",
        "--proof-candidates",
        "0",
        status="bounded",
    )
    require(
        all(resumed[k] == base[k] for k in ("lower_bound", "upper_bound", "gap")),
        resumed,
    )
    require(resumed["best_checked"]["TOTAL"] == 48 < resumed["upper_bound"], resumed)
    attempts = [e for e in events if e["event"] == "proof"]
    require([e["verified"] for e in attempts] == [True, False], attempts)
    require(
        attempts[0]["reason"] == "prior"
        and attempts[1]["stop"] == "production_incomplete",
        attempts,
    )

    # Same names, reference and alleles. A literal receipt pins its
    # witness edges and mutations even when another tree is compatible.
    stale = root / "stale"
    shutil.copytree(prior, stale)
    require((stale / "witness.pb").is_file(), "missing initial literal pin")
    shutil.copyfile(tree, stale / "witness.pb")
    joint(binary, source, root / "foreign-pin", "--prior", stale, status="invalid")
    joint(
        binary,
        source,
        root / "wrong-basis",
        "--prior",
        different_basis,
        status="invalid",
    )

    for phase, meter, stop in (
        ("proof", "work", "production_incomplete"),
        ("verify", "verify_work", "verification_unresolved"),
    ):
        stopped, events = joint(
            binary,
            source,
            root / f"short-{phase}",
            f"--{phase}-work",
            "1",
            status="unresolved",
            rounds=1 if phase == "verify" else 0,
        )
        require(not stopped["proofs"] and stopped["gap"] is None, stopped)
        attempts = [e for e in events if e["event"] == "proof"]
        require(attempts, events)
        for attempt in attempts:
            require(attempt["stop"] == stop and attempt[meter] <= 1, attempt)
            require(attempt["lower_bound"] is attempt["upper_bound"] is None, attempt)
        if phase == "verify":
            # A generated guide cannot steer the search if replay fails.
            (search,) = [e for e in events if e["event"] == "search"]
            require(not search["guided"] and "guide_proof" not in search, search)

    for name in ("guided", "unguided", "capped"):
        out = root / name
        guided, capped = name != "unguided", name == "capped"
        policy = ["--path-work", "1"] if capped else [] if guided else ["--unguided"]
        summary, events = joint(
            binary,
            source,
            out,
            "--donor",
            tree,
            "--donor",
            dag,
            *policy,
            status="bounded",
            rounds=2 if name == "guided" else 1,
        )
        require(summary["upper_bound"] <= 48, summary)
        check_search(out, events, summary, guided, capped)
    check_prices(binary, root, source)
    require(
        all(p.read_bytes() == before for p, before in originals.items()),
        "joint input changed",
    )
    print("Joint closure, replay, donor identity, work limits and guidance passed")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as tmp:
        exercise(args.binary.resolve(strict=True), Path(tmp).resolve())


if __name__ == "__main__":
    main()
