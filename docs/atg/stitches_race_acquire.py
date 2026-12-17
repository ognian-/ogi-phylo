"""Price supplementary acquisition policies and failed optimism against realized purchases."""

import numpy as np
from alternatives_race_model import CASES
from frontier_actions import require
from stitches_race_gate import GATES
from stitches_race_grade import comparison, data, run, totals


def measure(s):
    _, _, _, gates, results, paid = data(s)
    labels = []
    for c, r in gates.items():
        fixed = paid[c, "fixed"]
        other = paid[c, "forced2"]
        prices = []
        for route in (fixed, other):
            served = route[6:]
            costs = [v for v in served if v["step"] != "terminal"]
            require(not costs or costs[0]["step"] == "step2", "branch mismatch")
            if len(costs) == 3 and all(int(v["complete"]) for v in costs):
                prices.append(sum(int(v["work"]) for v in costs) + 8000000)
        labels.append(
            {
                "case": c,
                "remaining": int(r["left"]),
                "median": int(r["median_work"]),
                "high": int(r["high_work"]),
                "required": max(prices) if len(prices) == 2 else "",
                **{
                    "gain_" + m: int(results[c, "double"]["score"])
                    - int(results[c, m]["score"])
                    for m in ("strict", "spectral", "fixed", "forced2", "triple")
                },
                "physical": int(r["private"]),
                "positive": int(float(r["benefit"]) > 0),
                "joined": int(r["both"]),
                "union": int(r["either"]),
            }
        )
    estimates = []
    for key in ("median", "high"):
        full = [r for r in labels if r["required"] != ""]
        error = np.array([r[key] - r["required"] for r in full])
        estimates.append(
            {
                "rule": key,
                "n": len(labels),
                "completed": len(full),
                "accepted": sum(r[key] <= r["remaining"] for r in labels),
                "bias": float(error.mean()),
                "mae": float(np.abs(error).mean()),
                "median_ae": float(np.median(np.abs(error))),
                "false_skip": sum(
                    r[key] > r["remaining"] >= r["required"] for r in full
                ),
                "unsafe": sum(
                    r[key] <= r["remaining"]
                    and (r["required"] == "" or r["required"] > r["remaining"])
                    for r in labels
                ),
            }
        )
    schedules = []
    for m in ("strict", "spectral"):
        double = {c: results[c, "double"] for c in CASES}
        allin = {c: results[c, m] for c in CASES}
        for gate in GATES:
            selected = {c for c, r in gates.items() if int(r[gate])}
            values = {c: allin[c] if c in selected else double[c] for c in CASES}
            for ref, control in (("double", double), (m, allin)):
                schedules.append(
                    {
                        "finish": m,
                        "buy": len(selected),
                        **totals(values),
                        **{
                            "job_delta" if key == "jobs" else key: val
                            for key, val in comparison(
                                values, control, gate, ref
                            ).items()
                        },
                    }
                )
    return {"gates": schedules, "bills": labels, "risk": estimates}


if __name__ == "__main__":
    run(measure)
