"""Substitute complete prospective panels on every row of a saved d10 relaxation."""

import hashlib
import json

import construct_records_bank as banks
import numpy as np
from alternatives_growth import base_cli, state


def check(a):
    s = state(a)
    bank = banks.Bank(s.bank.sites, s.bank.base, s.A, s.B, s.bank.labels)
    survivors = []
    report = {
        "system": a.source,
        "rows": len(s.B),
        "columns": s.bank.columns,
        "panels": [],
    }
    seen = set()
    for path in a.points:
        raw = path.read_bytes()
        pts = banks.decode(raw, b"POINTS2")
        missed = (bank.evaluate(pts) < 0).sum(axis=0)
        costs = bank.objective(pts)
        if not np.all(costs == 625):
            raise ValueError("foreign d10 cost")
        report["panels"].append(
            {
                "name": path.name,
                "sha": hashlib.sha256(raw).hexdigest(),
                "length": len(pts),
                "surviving": int(sum(missed == 0)),
                "missed": list(map(int, missed)),
            }
        )
        print(path.name, len(pts), int(sum(missed == 0)), flush=True)
        for row in pts[missed == 0]:
            key = row.tobytes()
            if key not in seen:
                survivors.append(row)
                seen.add(key)
    report["unique"] = len(survivors)
    if survivors:
        chosen = np.array(survivors[:64])
        if not np.all(bank.verify(chosen) == 625):
            raise ValueError("survivor cost")
        (s.q / f"{a.name}.points").write_bytes(banks.wire(chosen))
    (s.q / f"{a.name}.json").write_text(json.dumps(report, indent=2) + "\n")
    print("verified", len(s.B), s.bank.columns, len(survivors))


if __name__ == "__main__":
    check(base_cli(__doc__).parse_args())
