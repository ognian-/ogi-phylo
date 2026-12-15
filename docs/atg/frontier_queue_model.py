"""Problem-held-out forecasts and realized work frontiers for frontier_queue.py.

The model is deliberately small. A prediction at target K may use the witness,
the pre-existing advisory probe and K itself. No counts from the cutoff attempt
are available to it. Only a paid and replayed job supplies the outcome.
"""

from collections import Counter, defaultdict
from math import exp, log, log1p

import numpy as np
from frontier_queue import MODES, M, require

MODELS = ("constant", "size", "slack")


def group(rows, key):
    out = defaultdict(list)
    for row in rows:
        out[row[key]].append(row)
    return out


def features(job, attempt, model, mode):
    if model == "constant":
        return []
    x = [log1p(job[k]) for k in ("leaves", "nodes", "sites", "active", "cap")]
    if model == "size":
        return x
    # The U-1 probe is completed before cutoff pricing. Unobserved masks
    # do not contribute a zero-distance price.
    k = attempt["target"]
    distances = [(max(0, k + 1 - p), max(0, k + 1 - q)) for p, q in job["probe"]]
    near = [min(a, b) for a, b in distances]
    both = [a + b for a, b in distances]
    signals = [
        log1p(job["probe_work"]),
        log1p(job["upper_at_commit"] - k),
        log1p(k),
        log1p(min(near, default=k + 1)),
        log1p(min(both, default=2 * (k + 1))),
        sum(1 / (1 + a) for a in near) / max(1, len(near)),
        sum(1 / (1 + a) for a in both) / max(1, len(both)),
        len(near) / max(1, job["nominated"]),
    ]
    return x + signals + [float(mode == m) for m in MODES[1:]]


def fit(rows, model, verifier):
    # Each problem contributes unit total weight, regardless of how many
    # targets a successful treatment unlocked. The two pseudo-observations
    # at the training mean implement Beta(1,1) smoothing for the intercept.
    counts = Counter(r["case"] for r in rows)
    w = np.array([1 / counts[r["case"]] for r in rows])
    x = np.asarray([features(r["job"], r, model, r["mode"]) for r in rows])
    y = np.asarray(
        [log(r["job"]["verify"]) if verifier else r["excluded"] for r in rows]
    )
    mean = np.average(x, axis=0, weights=w)
    sd = np.sqrt(np.average((x - mean) ** 2, axis=0, weights=w))
    sd[sd < 1e-10] = 1

    def design(z):
        return np.column_stack([np.ones(len(z)), np.clip((z - mean) / sd, -6, 6)])

    x = design(x)
    penalty = np.eye(x.shape[1])
    penalty[0, 0] = 0
    if verifier:
        beta = np.linalg.solve((x.T * w) @ x + penalty, x.T @ (w * y))
    else:
        x = np.vstack([x, np.eye(1, x.shape[1]), np.eye(1, x.shape[1])])
        w = np.r_[w, 1, 1]
        y = np.r_[y, 0, 1]
        beta = np.zeros(x.shape[1])
        for _ in range(50):
            p = 1 / (1 + np.exp(-np.clip(x @ beta, -40, 40)))
            grad = x.T @ (w * (p - y)) + penalty @ beta
            hess = (x.T * (w * p * (1 - p))) @ x + penalty
            delta = np.linalg.solve(hess, grad)
            beta -= delta
            if np.linalg.norm(delta) < 1e-10:
                break
        require(np.linalg.norm(delta) < 1e-8, "logistic fit did not converge")

    def score(row, mode):
        z = features(row["job"], row, model, mode)
        linear = float((design(np.asarray([z])) @ beta)[0])
        return exp(linear) if verifier else 1 / (1 + exp(-linear))

    return score


def predict(jobs):
    events = []
    for job in jobs:
        for i, scope in enumerate(job["attempts"]):
            events.append(
                {
                    **scope,
                    "ordinal": i,
                    "job": job,
                    **{k: job[k] for k in ("case", "cap", "mode", "cohort")},
                }
            )
    first = [r for r in events if r["ordinal"] == 0]
    queue = {}
    for problem, held in group(events, "case").items():
        train = [r for r in events if r["case"] != problem]
        receipts = [r for r in first if r["case"] != problem]
        require(
            train
            and receipts
            and all(
                r["job"]["observation"] != held[0]["job"]["observation"] for r in train
            ),
            problem,
        )
        for model in MODELS:
            probability = fit(train, model, False)
            cost = fit(receipts, model, True)
            for row in held:
                row[model + "_p"] = probability(row, row["mode"])
                if row["ordinal"] == 0:
                    row[model + "_v"] = cost(row, row["mode"])
                    if row["mode"] == "normal" and model == "slack":
                        # Only one state is visible. Compare forecasts of
                        # hypothetical orderings at the ordinary first K.
                        for m in MODES:
                            row[m + "_utility"] = probability(row, m) / (
                                row["cap"] * M + cost(row, m)
                            )
                        queue[problem, row["cap"]] = max(
                            MODES, key=lambda m: row[m + "_utility"]
                        )
    return [
        {k: v for k, v in r.items() if k != "job"}
        | {"verify": r["job"]["verify"] if not r["ordinal"] else ""}
        for r in events
    ], queue


def metrics(events):
    # Sum founder-level means, then divide by the number of founders.
    # No claim of independent samples across caps or attempts.
    rows = []
    for cohort, part in group(events, "cohort").items():
        for case, observed in group(part, "case").items():
            for model in MODELS:
                costs = [r for r in observed if r["ordinal"] == 0]
                errors = [abs(log(r[model + "_v"] / r["verify"])) for r in costs]
                brier = [(r[model + "_p"] - r["excluded"]) ** 2 for r in observed]
                primary = [(r[model + "_p"] - r["excluded"]) ** 2 for r in costs]
                rows.append(
                    {
                        "cohort": cohort,
                        "case": case,
                        "model": model,
                        "targets": len(observed),
                        "receipts": len(costs),
                        "excluded": sum(r["excluded"] for r in observed),
                        "first_excluded": sum(r["excluded"] for r in costs),
                        "brier": sum(brier) / len(brier),
                        "first_brier": sum(primary) / len(primary),
                        "log_cost_error": sum(errors) / len(errors),
                    }
                )
    return rows


def frontiers(jobs, queue):
    # One completed receipt can be chosen at each available envelope. Do
    # not mix floors or pretend separate solves are incremental prefixes.
    jobs_by_task = {(j["case"], j["cap"], j["mode"]): j for j in jobs}
    points = []
    areas = []
    decisions = []
    arms = (*MODES, "queue", "oracle")
    for variant in ("fresh", "pooled"):
        for problem, rows in group(jobs, "case").items():
            if variant == "fresh":
                rows = [r for r in rows if r["cohort"] == "fresh"]
            if not rows:
                continue
            schedules = group(rows, "mode")
            schedules["oracle"] = rows
            for cap in sorted({r["cap"] for r in rows}):
                baseline = jobs_by_task[problem, cap, "normal"]
                choice = queue.get((problem, cap), "normal")
                chosen = jobs_by_task[problem, cap, choice]
                schedules["queue"].append(chosen)
                if variant == "pooled":
                    attempts = [
                        jobs_by_task[problem, cap, m]["attempts"] for m in MODES
                    ]
                    targets = [s[0]["target"] if s else None for s in attempts]
                    common = all(s for s in attempts) and len(set(targets)) == 1
                    decisions.append(
                        {
                            "case": problem,
                            "cap": cap,
                            "cohort": chosen["cohort"],
                            "common": common,
                            "choice": choice,
                            "normal_target": targets[0],
                            "normal_excluded": attempts[0][0]["excluded"]
                            if common
                            else "",
                            "chosen_excluded": chosen["attempts"][0]["excluded"]
                            if common
                            else "",
                            "normal_lower": baseline["lower"],
                            "chosen_lower": chosen["lower"],
                            "normal_spend": baseline["spend"],
                            "chosen_spend": chosen["spend"],
                        }
                    )
            # A common *actual spend* threshold, with unused work permitted.
            low = max(min(x["spend"] for x in schedules[m]) for m in arms)
            budgets = sorted({x["spend"] for x in rows if x["spend"] >= low})
            distance = Counter()
            for i, budget in enumerate(budgets):
                high = budgets[i + 1] if i + 1 < len(budgets) else budget + 1
                choices = {}
                for m in arms:
                    feasible = [x for x in schedules[m] if x["spend"] <= budget]
                    choices[m] = max(feasible, key=lambda x: (x["lower"], -x["spend"]))
                for m, j in choices.items():
                    gain = j["lower"] - choices["normal"]["lower"]
                    distance[m] += gain * (high - budget)
                    points.append(
                        {
                            "panel": variant,
                            "case": problem,
                            "budget": budget,
                            "through": high - 1,
                            "policy": m,
                            "mode": j["mode"],
                            "cap": j["cap"],
                            "spend": j["spend"],
                            "floor": j["lower"],
                            "gain": gain,
                        }
                    )
            areas.append(
                dict(
                    panel=variant,
                    case=problem,
                    minimum=low,
                    maximum=budgets[-1],
                    **{m: distance[m] / (budgets[-1] + 1 - low) for m in arms},
                )
            )
    return decisions, points, areas
