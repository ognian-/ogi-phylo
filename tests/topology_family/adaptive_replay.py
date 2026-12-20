#!/usr/bin/env python3
"""Black-box replay, tampering and resource tests for adaptive frontier plans.

Run python3 -B tests/topology_family/adaptive_replay.py LARCH3 R21_ARCHIVE A6_RUN.
All output directories and damaged copies are private to this process.
"""

import csv
import json
import subprocess
import sys
import tempfile
from collections import Counter
from pathlib import Path


FILES = ("adaptive.json", "adaptive.tsv", "lookahead.tsv", "bounds.tsv", "projections.tsv")
PLAN = "plan-topologies"
VERIFY = "verify-plan"


def snapshot(folder):
    return {p.name: p.read_bytes() for p in folder.iterdir()}


def check_adaptive(files, flags):
    assert set(FILES) <= files.keys()
    frontier = json.loads(files["frontier.json"])
    assert frontier["reused"] is ("--reuse" in flags)
    assert frontier["pair_budget"] == int(flags[flags.index("--pairs") + 1])
    budget = int(flags[flags.index("--adaptive") + 1])
    assert frontier["adaptive_budget"] == budget
    for key in ("partitioned", "multiset"):
        assert (key in frontier) == ("--" + key in flags)
        if key in frontier:
            assert (frontier[key]["score"], frontier[key]["trees"]) == (2217, "162")
    # A split can add only two children. Check the bound over all roots.
    rows = list(csv.DictReader(files["adaptive.tsv"].decode().splitlines(), delimiter="\t"))
    roots = frontier["partition_count"] - frontier["partitions_rejected"]
    adaptive = json.loads(files["adaptive.json"])
    assert adaptive["roots"] == roots and adaptive["split_budget"] == budget
    assert 0 < adaptive["splits"] <= budget, adaptive
    assert adaptive["nodes"] == len(rows) == roots + 2 * adaptive["splits"], adaptive
    if "--partitioned" in flags:
        assert (adaptive["score"], adaptive["trees"]) == (2217, "162")


def change(name, raw):
    """Keep syntax valid while changing one numeric claim."""
    if name.endswith(".json"):
        obj = json.loads(raw)
        obj["splits"] += 1
        return (json.dumps(obj, separators=(",", ":")) + "\n").encode()
    header, row, *rest = raw.splitlines()
    fields = row.split(b"\t")
    target = {"adaptive.tsv": b"mass", "lookahead.tsv": b"perfect",
              "bounds.tsv": b"packed_n", "projections.tsv": b"lower"}
    i = header.split(b"\t").index(target[name])
    fields[i] = str(int(fields[i]) + 1).encode()
    return b"\n".join([header, b"\t".join(fields), *rest, b""])


def run(tool, r21, a6, tmp):
    cold = r21 / "candidate/panels/validation/cold"
    source = cold / "d8/solution"
    prior = a6 / "plan-d8"
    archived = snapshot(prior)
    counts = Counter()

    def invoke(label, flags, expected="accepted", op=PLAN, folder=None, solution=source):
        verify = op.startswith("verify-")
        if folder is None:
            folder = tmp / f"result-{sum(counts.values())}"
        before = snapshot(folder) if folder.exists() else None
        args = [tool, op, "--source", solution / "witness.pb", "--result" if verify else "--out",
                folder, "--seconds", "300", *flags]
        p = subprocess.run(args, capture_output=True, timeout=330)
        detail = (label, op, flags, p.returncode, p.stdout[:500], p.stderr[:500])
        assert p.returncode == {"accepted": 0, "usage": 2, "rejected": 2, "limited": 3}[expected], detail
        if expected == "usage":
            assert not p.stdout and b"--adaptive" in p.stderr, detail
            report = None
        else:
            report = json.loads(p.stdout if expected == "accepted" else p.stderr)
            assert report["operation"] == op and report["complete"] is (expected == "accepted"), detail
            if expected != "accepted":
                assert report.get("error"), detail
        if verify or expected != "accepted":
            assert (snapshot(folder) if folder.exists() else None) == before, detail
        else:
            assert (folder / "RESULT.json").is_file(), detail
        assert not list(tmp.glob("*.tmp.*")), detail
        counts[expected] += 1
        return folder, report

    cert = ["--certificate", source / "certificate"]
    fresh = [*cert, "--frontier"]
    base = [*fresh, "--reuse", prior]
    paired = [*base, "--pairs", "36"]
    scoring = ["--partitioned", "--multiset"]
    ordinary = [*paired, *scoring]
    one = ["--adaptive", "1"]
    full = [*ordinary, *one]

    for bad in [[], ["0"], ["-1"], ["1.5"], ["1x"], [str(1 << 64)], ["1", *one]]:
        invoke("bad split budget", [*paired, "--adaptive", *bad], "usage")
    for bad in [base, [*base, "--partitioned"], [*cert, "--pairs", "1"],
                ["--frontier", "--pairs", "1"], [*paired, "--slack"], [*paired, "--probes", "1"]]:
        invoke("incompatible plan flags", [*bad, *one], "usage")
    invoke("unpaired verification", [*base, *one], "usage", VERIFY, prior)
    for op in ("optimal-topologies", "verify-topologies", "symbolic-topologies", "verify-symbolic",
               "count-topologies", "verify-count", "query-topologies", "verify-query",
               "query-grammar", "verify-grammar", "factor-grammar", "verify-factor"):
        flags = ["--grammar", a6 / "d8/grammar.tsv"] if "grammar" in op or op == "verify-factor" else []
        invoke("not a plan", [*flags, *one], "usage", op, tmp / "absent")
    invoke("direct frontier", [*base, "--direct", *one], "usage", "optimal-topologies")

    # d8 has a tight certificate. A conditional invocation reaches the
    # certificate guard instead of treating the ordinary plan as conditional.
    _, failure = invoke("already optimal", [*full, "--if-better"], "rejected")
    assert "certificate" in failure["error"], failure
    invoke("small memory", [*full, "--memory-mib", "1"], "limited")
    invoke("small work", [*full, "--work", "1"], "limited")

    # The historical pair workflow remains reproducible without --adaptive.
    control, baseline = invoke("A6 control", ordinary)
    assert snapshot(control) == archived
    invoke("A6 verification", ordinary, op=VERIFY, folder=control)
    invoke("no adaptive proof", full, "rejected", VERIFY, control)

    result, report = invoke("full pairs", full)
    payload = snapshot(result)
    check_adaptive(payload, full)
    assert report["work"] > baseline["work"]
    # A6 pair, closure and partition receipts describe the incoming family.
    # Extra accounting must not replace these with the post-split subfamilies.
    for name in archived.keys() - {"frontier.json"}:
        assert payload[name] == archived[name], name
    before = json.loads(archived["frontier.json"])
    after = json.loads(payload["frontier.json"])
    assert all(after[k] == value for k, value in before.items())
    _, replay = invoke("full verification", full, op=VERIFY, folder=result)
    invoke("no replacement", full, "rejected", folder=result)
    invoke("wrong pair budget", [*base, "--pairs", "1", *scoring, *one], "rejected", VERIFY, result)
    invoke("wrong split budget", [*ordinary, "--adaptive", "2"], "rejected", VERIFY, result)
    invoke("missing split budget", ordinary, "rejected", VERIFY, result)
    invoke("different scoring", [*paired, *one], "rejected", VERIFY, result)

    # Use measured charges. Both writing and replay must finish at the exact
    # allowance and fail cleanly one unit earlier, even after writing files.
    for op, saved, work in [(PLAN, None, report["work"]), (VERIFY, result, replay["work"])]:
        _, error = invoke("one unit short", [*full, "--work", str(work - 1)], "limited", op, saved)
        assert error["work"] < work and "work" in error["error"], error
        exact, again = invoke("exact allowance", [*full, "--work", str(work)], "accepted", op, saved)
        assert again["work"] == work and snapshot(exact) == payload

    # Exercise optional charts independently, fresh planning, and partial
    # pair selection. A short list of pairs can leave several levels to split.
    short = [*base, "--pairs", "1", *one]
    prefix, _ = invoke("one split", short)
    check_adaptive(snapshot(prefix), short)
    partial = [*base, "--pairs", "1", "--adaptive", "4"]
    for label, flags in [("unscored", partial), ("partitioned", [*partial, "--partitioned"]),
                         ("fresh multiset", [*fresh, "--multiset", *one, "--pairs", "36"])]:
        folder, _ = invoke(label, flags)
        invoke(label, flags, op=VERIFY, folder=folder)
        files = snapshot(folder)
        check_adaptive(files, flags)
        if flags == partial:
            assert json.loads(files["adaptive.json"])["splits"] == 4
            for name in ("lookahead.tsv", "bounds.tsv", "projections.tsv"):
                assert files[name].startswith((prefix / name).read_bytes()), name

    # d5 exhausts all eligible choices before making a split. Its header-only
    # lookahead trace is still required, even for a very large split budget.
    d5 = cold / "d5/solution"
    exhausted = ["--certificate", d5 / "certificate", "--frontier", "--reuse", a6 / "plan-d5",
                 "--pairs", "6", "--adaptive", "1000000"]
    empty, _ = invoke("no candidates", exhausted, solution=d5)
    summary = json.loads((empty / "adaptive.json").read_bytes())
    assert summary["candidates"] == summary["splits"] == 0 and summary["nodes"] == summary["roots"]
    invoke("no candidates", exhausted, op=VERIFY, folder=empty, solution=d5)
    trace = empty / "lookahead.tsv"
    assert len(trace.read_bytes().splitlines()) == 1
    trace.unlink()
    invoke("missing empty trace", exhausted, "rejected", VERIFY, empty, d5)

    # Alter one artifact at a time in a plan that just passed native replay.
    # Restore the original bytes between probes, including the final newline.
    for name in FILES:
        path, raw = result / name, payload[name]
        for label, altered in [("edited", change(name, raw)), ("truncated", raw[:-1]), ("missing", None)]:
            assert altered != raw, name
            if altered is None:
                path.unlink()
            else:
                path.write_bytes(altered)
            invoke(f"{label} {name}", full, "rejected", VERIFY, result)
            path.write_bytes(raw)
    assert snapshot(result) == payload and snapshot(prior) == archived
    print(json.dumps(dict(counts), sort_keys=True))


if __name__ == "__main__":
    if len(sys.argv) != 4 or not __debug__:
        sys.exit("Run python3 -B tests/topology_family/adaptive_replay.py LARCH3 R21_ARCHIVE A6_RUN")
    with tempfile.TemporaryDirectory(prefix="larch3-adaptive-") as workdir:
        run(*(Path(arg).resolve(strict=True) for arg in sys.argv[1:]), Path(workdir))
