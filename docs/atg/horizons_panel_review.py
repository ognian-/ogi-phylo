"""Reconcile identical settlements with different regional scan charges in separate calls."""

from pathlib import Path
from unittest.mock import patch

import horizons_panel_audit as audit
from construct_panel_donors import seal
from frontier_actions import ledger, require
from horizons_panel_start import parser
from stitches_rights import save


def events(root, k):
    folder = (
        root
        / "live"
        / k["group"]
        / k["case"]
        / k["policy"]
        / "run"
        / f"search-{k['round'] - 1:06d}"
    )
    return [e for e in ledger(folder) if e["event"] == "enrichment-job"]


def match(root, checks, a, b):
    require(len(a) <= len(b), "short history")
    delta = 0
    for p, q in zip(a, b, strict=False):
        if not audit.shared(p, {**q, "used": p["used"]}):
            return False
        # The local cursor, all paid publication identities and prices must agree.
        # Compare actual producer work, without crediting a stop for another route's fee.
        d = p["used"] - q["used"]
        if d != delta:
            x, y = events(root, p), events(root, q)
            require(
                sum(r["work"] for r in x) - sum(r["work"] for r in y) == d - delta,
                "unexplained charge",
            )
            for m, n in zip(x, y, strict=True):
                if m["work"] == n["work"]:
                    continue
                require(
                    m["kind"] == n["kind"] == "regional"
                    and all(
                        m[k] == n[k]
                        for k in (
                            "input_TOTAL",
                            "generation",
                            "regional_seed",
                            "offers",
                            "selected",
                            "stop",
                        )
                    ),
                    "different regional history",
                )
                checks.append(
                    {
                        "group": p["group"],
                        "case": p["case"],
                        "stop": p["policy"],
                        "extension": q["policy"],
                        "slice": p["round"],
                        "stop_grant": m["allowance"],
                        "other_grant": n["allowance"],
                        "stop_work": m["work"],
                        "other_work": n["work"],
                        "extra": m["work"] - n["work"],
                        "witness": p["witness"],
                        "price": p["price"],
                    }
                )
            delta = d
    return True


def run(h, check):
    root = h / "long"
    checks = []
    with patch.object(audit, "matches", lambda a, b: match(root, checks, a, b)):
        audit.run(h, True, check)
    if checks:
        save(root / "regional.tsv", checks, check)
    seal(
        root / "review.json",
        [
            Path(__file__).resolve(),
            root / "audit.json",
            *([root / "regional.tsv"] if checks else []),
        ],
        check,
    )
    print("different regional charges", len(checks))


if __name__ == "__main__":
    a = parser().parse_args()
    run(a.archive.resolve(), a.check)
