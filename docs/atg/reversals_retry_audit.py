"""Cross-check omission counters and decompose the paired trial by proof request."""

import argparse
from pathlib import Path

from alternatives_rights import read_rows, verify_pins
from construct_panel_donors import seal
from frontier_actions import digest, require
from futures_hold_retry import fields
from reversals_retry import ORDER, SIZES, events, key
from stitches_rights import save

OMITTED = {
    "blocks": ("structural_rows", "structural_block"),
    "clauses": ("structural_clause_rows", "structural_clause"),
    "weights": ("weight_rows", "weight_row"),
    "cutoffs": ("reprice_rows", "reprice"),
    "structural_lower": ("structural_lower", None),
    "weighted_lower": ("weighted_lower", None),
}


def claim(row):
    src = Path(row["candidate"])
    require(digest(src) == row["proof_sha"], "proof digest")
    header, body = src.read_bytes().split(b"\n", 1)
    return fields(header.decode(), "topology_certify"), body


def omitted(header, body):
    out = {}
    for name, (field, prefix) in OMITTED.items():
        count = int(header[field])
        if prefix:
            token = ("topology_certify_" + prefix + " ").encode()
            require(
                body.count(b"\n" + token) + body.startswith(token) == count,
                "body count " + name,
            )
        out["omitted_" + name] = count
    return out


def audit(q, p):
    routes = [r for r in read_rows(q / "routes.tsv") if r["policy"] == p]

    def per_mode(m):
        return {
            (*key(r), int(r["step"])): r for r in read_rows(q / m / (p + "-proofs.tsv"))
        }

    orig, alt = map(per_mode, ("regular", "compact"))
    result = []
    for r in routes:
        k = key(r)
        ev = events(q / "compact" / k[0] / k[1] / p)
        arms = [[table[*k, i] for i in range(3)] for table in (orig, alt)]
        require(
            len(ev) == 3 and r["same"] == "1" and r["misses"] == "0",
            "incomplete composition",
        )
        for i, (before, after) in enumerate(zip(*arms, strict=True)):
            e = ev[i]
            require(
                int(before["prod_limit"]) == int(after["prod_limit"]) == SIZES[i]
                and int(before["verify_limit"])
                == int(after["verify_limit"])
                == 1_000_000,
                "changed grants",
            )
            emitted = after["compact_status"] == "compact"
            dropped = {n: v for n, v in e.items() if n.startswith("omitted_")}
            require(
                e["compact_proofs"] and e["compact_status"] == after["compact_status"],
                "mode",
            )
            if emitted:
                full, slim = claim(before), claim(after)
                require(
                    omitted(*full) == dropped and not any(omitted(*slim).values()),
                    "dropped counters",
                )
            else:
                require(not dropped, "unreported modification")
            old, new = int(before["bound"]), int(after["bound"])
            better = min(new, int(r["compact"])) > max(
                int(r["regular"]),
                *(int(a["bound"]) for j, a in enumerate(arms[1]) if i != j),
            )
            # Accounting contrast on already issued receipts. No new solver policy.
            gain = max(0, new - int(r["regular"]))
            missed = int(r["compact"]) - max(
                int(r["regular"]),
                *(int(a["bound"]) for j, a in enumerate(arms[1]) if i != j),
            )
            require(
                better == (missed > 0)
                and old <= int(r["regular"])
                and new <= int(r["compact"]),
                "owner",
            )
            result.append(
                {
                    "group": k[0],
                    "case": k[1],
                    "policy": p,
                    "step": i,
                    "mode": after["compact_status"],
                    "phase": before["phase"],
                    "credited": int(better),
                    "standalone_gain": gain,
                    "essential_gain": missed,
                    "old_ver": int(before["verification"]),
                    "new_ver": int(after["verification"]),
                    "old_ok": int(before["verified"]),
                    "new_ok": int(after["verified"]),
                    "old_bytes": int(before["proof_bytes"]),
                    "new_bytes": int(after["proof_bytes"]),
                    **{name: dropped.get("omitted_" + name, 0) for name in OMITTED},
                }
            )
    return result


def run(root, check):
    q = root / "retry"
    pins = [Path(__file__).resolve(), q / "old.json", q / "ready.json"]
    for path in pins[1:]:
        verify_pins(path)
    rows = [row for p in ORDER for row in audit(q, p)]
    require(len(rows) == 1200, "coverage")
    cols = (
        "credited",
        "standalone_gain",
        "essential_gain",
        "old_ver",
        "new_ver",
        "old_ok",
        "new_ok",
        "old_bytes",
        "new_bytes",
        "blocks",
        "clauses",
        "weights",
        "cutoffs",
    )
    totals = []
    for step in range(3):
        for mode in ("full", "compact"):
            rs = [r for r in rows if r["mode"] == mode and r["step"] == step]
            totals.append(
                {
                    "step": step,
                    "mode": mode,
                    "count": len(rs),
                    **{field: sum(r[field] for r in rs) for field in cols},
                }
            )
    for name, table in (("attribution", rows), ("stages", totals)):
        path = q / f"{name}.tsv"
        save(path, table, check)
        pins.append(path)
    seal(q / "attribution.json", pins, check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.check)
