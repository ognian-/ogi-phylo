"""Cross-check every new terminal receipt with the pre-feature native verifier."""

import argparse
from pathlib import Path

from alternatives_rights import read_rows
from construct_panel_donors import lanes, seal
from frontier_actions import digest, require
from futures_hold_retry import fields, verify_candidate
from reversals_retry import ORDER, PRIOR, key
from stitches_rights import save


def replay(root, p, cpu, exe, check):
    g, c, m = key(p)
    info = {
        "group": g,
        "case": c,
        "policy": m,
        "step": p["step"],
        "mode": p["compact_status"],
        "status": p["status"],
        "verified": int(p["verified"]),
        "proof_sha": p.get("proof_sha", ""),
    }
    if not info["proof_sha"]:
        require(not info["verified"], "missing verified attempt")
        return info
    src = Path(p["candidate"])
    require(digest(src) == p["proof_sha"], "unbound receipt")
    out = root / "retry/old" / g / c / m / p["step"]
    with src.open("rb") as f:
        claim = fields(f.readline().decode(), "topology_certify")
    result = verify_candidate(
        exe, out, src.parent, claim, int(p["verify_limit"]), cpu, check
    )
    require(
        result["verified"] == info["verified"]
        and result["status"] == p["status"]
        and result["work"] == int(p["verification"])
        and result["bound"] == int(p["bound"])
        and digest(out / "verify.l3") == p["script"],
        "old verifier mismatch",
    )
    return {**info, **result}


def run(root, policies, cpus, check):
    q = root / "retry"
    exe = root.parent / PRIOR / "release/final/bin/larch3"
    pins = [Path(__file__).resolve(), exe]
    for policy in policies:
        src = q / "compact" / (policy + "-proofs.tsv")
        rows = read_rows(src)
        require(len(rows) == 240 and policy in ORDER, "coverage")
        result = lanes(rows, cpus, lambda p, cpu: replay(root, p, cpu, exe, check))
        out = q / (policy + "-old.tsv")
        save(out, result, check)
        pins.extend((src, out))
        print(
            policy,
            len(result),
            sum(r["verified"] for r in result),
            sum(r.get("work", 0) for r in result),
            flush=True,
        )
    if tuple(policies) == ORDER:
        seal(q / "old.json", pins, check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("policies", nargs="*")
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--cpus", default="7,15")
    a = cli.parse_args()
    run(
        a.archive.resolve(),
        a.policies or ORDER,
        list(map(int, a.cpus.split(","))),
        a.check,
    )
