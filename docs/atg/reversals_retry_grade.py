"""Reconcile the paired terminal replay, including failed attempts and controls."""

import argparse
import re
from collections import Counter
from pathlib import Path

import numpy as np
from alternatives_rights import read_rows, verify_pins
from construct_panel_donors import seal
from frontier_actions import digest, ledger, read, require
from futures_hold_retry import CAP, RESERVE, fields, prefix
from futures_hold_retry_project import BANKS, FIELDS
from reversals_retry import ORDER, key, lock, schedule
from stitches_rights import collection, owner, save
from stitches_rights_grade import verify_call

TIME = re.compile(rb" (?:(?:[\w]+_)?(?:elapsed|first_floor)_ns|millis_limit)=\d+")
TERMINAL = (
    "prod_limit",
    "verify_limit",
    "source",
    "witness",
    "script",
    "claim",
    "upper",
    "version",
    "phase",
    "production",
)
COMMIT = (
    "jobs",
    "generation",
    "epoch",
    "total",
    "ua",
    "source_sha256",
    "witness_sha256",
    "producer_work",
    "chart_work",
    "membership_work",
    "trace_work",
    "publication_work",
    "reserved_bytes",
)


def millis_free(line):
    return TIME.sub(b"", line)


def read_claim(row):
    p = Path(row["candidate"])
    require(
        digest(p) == row["proof_sha"] and digest(Path(row["receipt"])) == row["pin"],
        "archived replay",
    )
    raw = p.read_bytes()
    h, body = raw.split(b"\n", 1)
    return fields(millis_free(h).decode(), "topology_certify"), body


def compare_evidence(a, b, compacted):
    """Compare separate native files. Only time telemetry and dropped fields vary."""
    full, body = read_claim(a)
    out, rest = read_claim(b)
    if compacted:
        for name in full:
            if name.startswith(FIELDS) or name == "reprice_rows":
                if out[name] != ("1" if name.endswith("denominator") else "0"):
                    return "nonempty_omission"
                full[name] = out[name]
        body = b"".join(
            line
            for line in body.splitlines(keepends=True)
            if not line.startswith(BANKS)
        )
    if full != out:
        return "header:" + ",".join(
            k for k in full.keys() | out.keys() if full.get(k) != out.get(k)
        )
    if millis_free(body) != millis_free(rest):
        return "body"
    return ""


def reason(row):
    if row["status"] in ("not_requested", "absent"):
        return row["status"]
    if row["version"] != "2":
        return "version"
    lower = int(row["claim"])
    aux = max(int(row["structural"]), int(row["weighted"]))
    if lower == aux:
        return "competing_tie"
    if row["phase"] not in ("blocks", "cheap"):
        return "other_phase"
    if not any(int(row[j]) for j in ("blocks", "weights", "cutoffs")):
        return "nothing_to_omit"
    return "independent_candidate"


def compare_parts(a, b):
    if a["status"] in ("not_requested", "absent") or b["status"] in (
        "not_requested",
        "absent",
    ):
        return "" if a["status"] == b["status"] else "attempt"
    diff = [k for k in TERMINAL if a[k] != b[k]]
    if diff:
        return ",".join(diff)
    compact = b["compact_status"] == "compact"
    if compact and reason(a) != "independent_candidate":
        return "ineligible"
    if compact and any(
        int(a[x]) != int(b["omitted_" + x]) for x in ("blocks", "weights", "cutoffs")
    ):
        return "omitted_rows"
    return compare_evidence(a, b, compact)


def checks(r):
    path = Path(r["folder"])
    run = path / "run"
    require(
        digest(run / "LEDGER.jsonl") == r["archive"]
        and digest(run / "RESULT.json") == r["result"]
        and digest(path / "solve.json") == r["command"],
        "changed route",
    )
    events = ledger(run)
    report = read(run / "RESULT.json")
    commits = [e for e in events if e["event"] == "commit"]
    for e in commits:
        d = run / e["snapshot"]
        for file in ("source", "witness"):
            require(digest(d / (file + ".pb")) == e[file + "_sha256"], "commitment")
    require(
        report["best_checked"]["TOTAL"] == commits[-1]["total"] == int(r["price"]),
        "terminal score",
    )
    expected = (
        commits[-1]["online_used"] + int(r["production"]) + int(r["verification"])
    )
    require(expected == int(r["work"]) == report["online_used"], "terminal meter")
    return [tuple(e[k] for k in COMMIT) for e in commits]


def arm(baseline, rows):
    value, path = baseline
    for part in rows:
        if int(part["verified"]) and int(part["bound"]) > value:
            value = int(part["bound"])
            path = part.get("candidate") or part["proof"]
    return value, path


def project(root, policy, check):
    h = root / "panel"
    q = root / "retry"
    controls = read_rows(h / ("live-" + policy + ".tsv"))
    inputs = [collection(h / "rights", s) for s in ("opening", "tbr", "label")]
    keys = {key(r) for r in schedule(root) if r["policy"] == policy}
    require(
        len(controls) == len(keys) == 80 and keys == {key(r) for r in controls},
        "ordinary cohort",
    )
    roster = []
    parts = []
    for mode in ("regular", "compact"):
        base = q / mode
        verify_pins(base / (policy + "-launch.json"))
        t = read_rows(base / (policy + "-runs.tsv"))
        p = read_rows(base / (policy + "-proofs.tsv"))
        require(len(t) == 80 and {key(r) for r in t} == keys, "runs")
        require(
            len(p) == 240
            and {(*key(r), int(r["step"])) for r in p}
            == {(*k, i) for i in range(3) for k in keys},
            "attempts",
        )
        roster.append({key(r): r for r in t})
        parts.append({(*key(r), int(r["step"])): r for r in p})
    rr = read_rows(q / "regular" / (policy + "-retry7.tsv"))
    retries = {(*key(r), r["phase"]): r for r in rr}
    require(len(rr) == len(retries) == 160, "retry coverage")
    allparts = []
    allroutes = []
    for row in controls:
        g, c, p = k = key(row)
        ident = {"group": g, "case": c, "policy": p}
        entries = [s[owner(row)] for s in inputs]
        _, prior, _ = prefix(entries, row)
        inherited = (0, "")
        for r in entries[: 2 if p == "tbr24" else 3]:
            if r["folder"]:
                v = verify_call(r, entries[0])
                if v["lower"] > inherited[0]:
                    inherited = v["lower"], v["proof"]
        a, b = [t[k] for t in roster]
        require(
            int(a["paid"]) == int(row["total"])
            and int(a["price"]) == int(row["price"]),
            "ordinary log",
        )
        for run in (a, b):
            require(
                int(run["paid"])
                == int(row["spent"]) + int(run["work"]) + RESERVE
                <= CAP,
                "paid cap",
            )
        same = checks(a) == checks(b)
        pa, pb = ([m[*k, i] for i in range(3)] for m in parts)
        misses = 0
        for i, (u, v) in enumerate(zip(pa, pb, strict=True)):
            diff = compare_parts(u, v)
            misses += bool(diff)
            allparts.append(
                {
                    **ident,
                    "step": i,
                    "reason": reason(u),
                    "mode": v["compact_status"],
                    "mismatch": diff,
                    "regular": u["status"],
                    "compact": v["status"],
                    "verified_before": int(u["verified"]),
                    "verified_after": int(v["verified"]),
                    "claim": u.get("claim", ""),
                    "was": int(u["proof_bytes"]),
                    "now": int(v["proof_bytes"]),
                    "old_verify": int(u["verification"]),
                    "new_verify": int(v["verification"]),
                    "production": int(v["production"]),
                    "old_qa": int(u["verifier_work"]),
                    "new_qa": int(v["verifier_work"]),
                }
            )
        before = arm(inherited, pa)
        after = arm(inherited, pb) if same and not misses else inherited
        require(
            before[0] == prior["lower"] == int(row["floor"])
            and after[0] <= int(b["price"]),
            "verified owners",
        )
        extra = [retries[*k, s] for s in ("small", "large")]
        retried = arm(before, extra)
        retry_cost = sum(int(r["header"]) + int(r["work"]) for r in extra)
        require(
            int(a["paid"]) + retry_cost <= CAP and retried[0] <= int(a["price"]),
            "retry budget",
        )
        allroutes.append(
            {
                **ident,
                "regular": before[0],
                "compact": after[0],
                "inherited": inherited[0],
                "gain": after[0] - before[0],
                "price": int(a["price"]),
                "same": int(same),
                "misses": misses,
                "regular_work": int(a["paid"]),
                "compact_work": int(b["paid"]),
                "delta": int(b["paid"]) - int(a["paid"]),
                "retry": retried[0],
                "retry_work": int(a["paid"]) + retry_cost,
                "retry_calls": sum(int(x["attempts"]) for x in extra),
                "retry_ok": sum(int(x["verified"]) for x in extra),
                "regular_proof": before[1],
                "compact_proof": after[1],
                "retry_proof": retried[1],
                "regular_cpu": a["cpu"],
                "compact_cpu": b["cpu"],
                "qa_cpu": sum(float(x["verifier_cpu"]) for x in pa + pb),
            }
        )
    path = q / "grade"
    path.mkdir(exist_ok=True)
    save(path / (policy + "-routes.tsv"), allroutes, check)
    save(path / (policy + "-proofs.tsv"), allparts, check)
    return allroutes, allparts


def summarize(g, p, r, t):
    outcomes = [v for v in r if v["group"] == g]
    proof = [v for v in t if v["group"] == g]
    require(len(outcomes) == (64 if g == "base" else 16), "group size")
    picked = [v for v in proof if v["mode"] == "compact"]
    gain = np.array([v["gain"] for v in outcomes])
    indices = np.random.default_rng(7719466).integers(
        0, len(outcomes), size=(5000, len(outcomes))
    )
    ci = np.quantile(gain[indices].sum(axis=1), [0.025, 0.975])
    return {
        "group": g,
        "policy": p,
        "n": len(outcomes),
        "paid": sum(v["same"] and not v["misses"] for v in outcomes),
        **{
            k: sum(v[k] for v in outcomes)
            for k in (
                "price",
                "regular",
                "compact",
                "gain",
                "retry",
                "regular_work",
                "compact_work",
                "delta",
                "retry_work",
                "retry_calls",
                "retry_ok",
            )
        },
        "ci_low": float(ci[0]),
        "ci_high": float(ci[1]),
        "wins": int(sum(gain > 0)),
        "losses": int(sum(gain < 0)),
        "max_work": max(v["compact_work"] for v in outcomes),
        "emitted": len(picked),
        "full": sum(v["mode"] == "full" for v in proof),
        "ties": sum(v["reason"] == "competing_tie" for v in proof),
        "missing": sum(v["mode"] == "absent" for v in proof),
        "old_fails": sum(v["regular"] == "unresolved" for v in proof),
        "new_fails": sum(v["compact"] == "unresolved" for v in proof),
        "fresh": sum(v["verified_after"] > v["verified_before"] for v in proof),
        "lost": sum(v["verified_before"] > v["verified_after"] for v in proof),
        "old_bytes": sum(v["was"] for v in picked),
        "new_bytes": sum(v["now"] for v in picked),
        "old_verify": sum(v["old_verify"] for v in proof),
        "new_verify": sum(v["new_verify"] for v in proof),
    }


def run(root, policies, check):
    lock(root, True)
    base = root / "retry"
    summary = []
    routes = []
    proofs = []
    for p in policies:
        r, t = project(root, p, check)
        for g in ("base", "multi"):
            data = summarize(g, p, r, t)
            print(data, flush=True)
            summary.append(data)
        routes += r
        proofs += t
    if tuple(policies) == ORDER:
        files = []
        for name, rows in [
            ("summary", summary),
            ("routes", routes),
            ("proofs", proofs),
        ]:
            file = base / (name + ".tsv")
            save(file, rows, check)
            files.append(file)
        for mode in ("regular", "compact"):
            files.extend(sorted((base / mode).glob("*.tsv")))
        seal(
            base / "ready.json",
            [Path(__file__).resolve(), base / "dispatch.json", *files],
            check,
        )
        print(
            Counter(
                (v["reason"], v["mode"], v["regular"], v["compact"], v["mismatch"])
                for v in proofs
            ),
            flush=True,
        )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("policies", nargs="*")
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.policies or ORDER, args.check)
