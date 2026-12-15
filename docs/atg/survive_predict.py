"""Forecast intervention survival from candidate and prefix facts only.

Run with <old archive> <fresh archive> freeze, then score, then check.
No file from the new continuation is used for fitting or nomination.
"""

import argparse
import csv
import io
import json
import time
from pathlib import Path
from types import SimpleNamespace

import numpy as np
import survive_predict_apply
from directed_geometry import check
from frontier_geometry import digest, encoded, table
from scipy.optimize import minimize

PLAN = {
    "primary": "Terminal TOTAL saving from survive vs hold, compared also with greedy and fixed. Positive savings help. All 60 paired founders.",
    "training": "All 140 historical founders with 11 non-hold actions and a matched hold. Diagnostic OOF with three seeded 5-fold splits grouped by founder.",
    "validation": "60 disjoint founders, seed 7719302. Prefix and candidate labels only. No continuation donor or action outcomes.",
    "prediction": "Three-class logit of win, loss and tie. Shrunk magnitudes conditional on sign. Two strata by positive immediate gain. Terminal win probability times size minus terminal loss probability times size.",
    "decision": "Hold unless expected saving >0.5. Risk requires >1 and predicted loss probability <0.25. Budget adds predicted work increment <=0 to primary.",
    "controls": "Hold, packed current, fixed 0-graft, cheapest current, no abstention, immediate-only, direct regression, random, 32 donor-bundle outcome shuffles across founders.",
    "billing": "Two jobs everywhere. Report selection CPU, solve and check CPU, total and proof-free work. Last affordable checkpoint sensitivity. Include every opportunity foregone by holding.",
    "ridge": 0.05,
    "seed": 811599,
    "bootstrap": 4000,
    "nulls": 32,
}
IDS = [f"{i}-{pack}" for i in range(3) for pack in ("packed", "split", "graft")] + [
    "anchor",
    "cross",
]
ALL = IDS + ["hold"]
H = len(IDS)
SIMPLE = ["early", "flat"]


def read_rows(path):
    with path.open() as f:
        return list(csv.DictReader(f, delimiter="\t"))


def labels(directory, files, cases):
    rows = [r for f in files for r in read_rows(directory / f)]
    by = {(r["case"], r["candidate_id"]): r for r in rows}
    check(len(by) == len(rows) == len(cases) * len(ALL), "action coverage")
    check(all(r["ok"] == "1" and r["jobs"] == "2" for r in rows), "execution")
    d = {
        k: np.array([[float(by[c, i][k]) for i in ALL] for c in cases])
        for k in (
            "prefix",
            "action",
            "arrival",
            "search1",
            "literal",
            "gap",
            "work",
            "proof_work",
            "verify_work",
            "solve_cpu",
            "check_cpu",
        )
    }
    check((d["prefix"] == d["prefix"][:, [-1]]).all(), "prefix")
    d["nonproof"] = d["work"] - d["proof_work"] - d["verify_work"]
    d["gain"] = d["literal"][:, [-1]] - d["literal"]
    d["delta"] = d["work"] - d["work"][:, [-1]]
    return d


def features(row):
    """No founder ID, seed, suffix, next donor, solve outcome or timing."""
    items = {i["id"]: i for i in row["candidates"]}
    check(set(items) == set(ALL) and len(row["stages"]) == 3, "prefix")
    now = row["stages"][2]
    base = items["hold"]["physical"]["before"]
    out = []
    for action in IDS:
        item = items[action]
        quote = item["physical"]
        f = item["features"]
        early = base - quote["after"]
        check(early >= 0 and quote["before"] == base, "physical")
        d = {
            "early": early,
            "flat": int(early == 0),
            "before": base,
            "initial_gap": base - now["B"],
            "after_gap": quote["after"] - quote["folded"],
            "literal_gap": f["literal"] - base,
            "literal_over_chart": f["literal"] - quote["after"],
            "current": int(action.startswith("0-")),
            "prior": int(action.startswith("1-")),
            "contacts": len(now["contacts"]),
        }
        for key in (
            "root_hamming",
            "root_matches",
            "donor_count",
            "top_aliases",
            "new_aliases",
            "assignment_excess",
            "new_support",
        ):
            d[key] = f[key]
        for pack in ("graft", "split", "anchor", "cross"):
            d[pack] = int(item["pack"] == pack)
        for t, stage in enumerate(row["stages"]):
            root = next(r for r in stage["roots"] if r["root"] == item["root"])
            d[f"margin{t}"] = root["B"] - stage["B"]
            d[f"drift{t}"] = stage["B"] - now["B"]
            rights = [x for x in item["installed"] if x in stage["contacts"]]
            ids = sorted(stage["contacts"].index(x) for x in rights)
            d[f"coverage{t}"] = len(ids)
            price = min([stage["B"]] + [stage["single"][j] for j in ids])
            joint = next((v for a, b, v in stage["pairs"] if ids == [a, b]), price)
            d[f"single{t}"] = stage["B"] - price
            d[f"pair{t}"] = price - joint
        out.append(d)
    return out


def panel(root, files, size):
    records = [
        json.loads(line)
        for fname in files
        for line in (root / "physical" / fname).read_text().splitlines()
    ]
    cases = [r["case"] for r in records]
    fingerprints = [
        digest((root / "physical" / r["prefix"][0]).read_bytes()) for r in records
    ]
    check(len(set(cases)) == len(records) == size, "menu count")
    start = time.process_time()
    rows = [features(r) for r in records]
    names = list(rows[0][0])
    x = np.array([[[d[k] for k in names] for d in menu] for menu in rows], float)
    return SimpleNamespace(
        cases=cases,
        fingerprints=fingerprints,
        records=records,
        names=names,
        x=x,
        elapsed=time.process_time() - start,
    )


def scaled(train, test):
    mu = train.mean(axis=0)
    sigma = train.std(axis=0)
    sigma[sigma < 1e-8] = 1

    def transform(x):
        return np.column_stack((np.ones(len(x)), np.clip((x - mu) / sigma, -4, 4)))

    return transform(train), transform(test)


def ridge(x, y, penalty):
    reg = np.eye(x.shape[1]) * len(x) * penalty
    reg[0, 0] = 0
    return np.linalg.solve(x.T @ x + reg, x.T @ y)


def proba(x, w):
    logits = np.column_stack((x @ w, np.zeros(len(x))))
    ex = np.exp(logits - logits.max(axis=1, keepdims=True))
    return ex / ex.sum(axis=1, keepdims=True)


def fit(train, y, cost, test, simple=False, export=None):
    """Tie is the reference outcome. Separate positive and flat immediate moves."""
    n, m, _ = test.shape
    if simple:
        train = train[:, :, : len(SIMPLE)]
        test = test[:, :, : len(SIMPLE)]
    a = train.reshape(-1, train.shape[-1])
    b = test.reshape(-1, test.shape[-1])
    gain = y.ravel()
    out = {
        k: np.zeros(len(b))
        for k in (
            "win",
            "loss",
            "tie",
            "size_win",
            "size_loss",
            "direct",
            "cost",
            "prior_loss",
        )
    }
    for active in (True, False):
        idx = (a[:, 0] > 0) == active
        jdx = (b[:, 0] > 0) == active
        x, z = scaled(a[idx], b[jdx])
        target = gain[idx]
        one = np.column_stack((target > 0, target < 0, target == 0)).astype(float)
        lam = PLAN["ridge"]

        def obj(vec, x=x, one=one, lam=lam):
            w = vec.reshape(-1, 2)
            p = proba(x, w)
            ll = -np.sum(one * np.log(np.maximum(1e-150, p))) / len(x)
            grad = x.T @ (p[:, :2] - one[:, :2]) / len(x)
            grad[1:] += lam * w[1:]
            return ll + lam * np.sum(w[1:] ** 2) / 2, grad.ravel()

        sol = minimize(
            obj,
            np.zeros(x.shape[1] * 2),
            jac=True,
            method="L-BFGS-B",
            options={"ftol": 1e-12},
        )
        check(sol.success, "multinomial fit")
        pred = proba(z, sol.x.reshape(-1, 2))
        if export is not None:
            sigma = a[idx].std(axis=0)
            sigma[sigma < 1e-8] = 1
            model = {
                "mean": a[idx].mean(axis=0).tolist(),
                "scale": sigma.tolist(),
                "logit_win_loss": sol.x.reshape(-1, 2).tolist(),
                "n": len(x),
            }
            export["strict" if active else "flat"] = model
        for i, k in enumerate(("win", "loss", "tie")):
            out[k][jdx] = pred[:, i]
            if i < 2:
                mask = one[:, i] > 0
                coefficients = ridge(x[mask], abs(target[mask]), 1.0)
                strength = z @ coefficients
                if export is not None:
                    model[k] = coefficients.tolist()
                    model[k + "_max"] = max(abs(target[mask]))
                out["size_" + k][jdx] = np.clip(strength, 1, max(abs(target[mask])))
        out["prior_loss"][jdx] = one[:, 1].mean()
        out["direct"][jdx] = z @ ridge(x, target, lam)
        out["cost"][jdx] = z @ ridge(x, cost.ravel()[idx], 0.5)
    out["net"] = out["win"] * out["size_win"] - out["loss"] * out["size_loss"]
    return {k: v.reshape(n, m) for k, v in out.items()}


def decide(train, y, cost, test, seed, controls=True):
    rng = np.random.default_rng(seed)
    pred = fit(train, y, cost, test)
    simple = fit(train, y, cost, test, True)
    g = pred["net"]

    def pick(values, th=0.5):
        return np.where(values.max(1) > th, values.argmax(1), H)

    n = len(test)
    choices = {
        "hold": np.full(n, H),
        "carry": np.full(n, 0),
        "fixed": np.full(n, 2),
        "greedy": test[:, :, 0].argmax(1),
        "random": rng.integers(H, size=n),
        "survive": pick(g),
        "forced": g.argmax(1),
        "risk": pick(np.where(pred["loss"] < 0.25, g, -np.inf), 1),
        "budget": pick(np.where(pred["cost"] <= 0, g, -np.inf)),
        "direct": pick(pred["direct"]),
        "now": pick(simple["net"]),
    }
    if controls:
        for i in range(PLAN["nulls"]):
            shuffled = rng.permutation(len(train))
            null = fit(train, y[shuffled], cost[shuffled], test)
            choices[f"shuffle{i:02}"] = pick(null["net"])
    pred.update(early=test[:, :, 0], now=simple["net"], now_loss=simple["loss"])
    return choices, pred


def lock(pre, root, write):
    out = root / "predict"
    out.mkdir(exist_ok=True)
    old = panel(pre, ["train.jsonl", "test.jsonl"], 140)
    new = panel(root, ["test.jsonl"], 60)
    check(old.names == new.names and old.names[:2] == SIMPLE, "feature agreement")
    check(len(set(old.fingerprints + new.fingerprints)) == 200, "founder overlap")
    old.labels = labels(pre / "actions", ["train.tsv", "held.tsv"], old.cases)
    check(
        np.array_equal(
            old.x[:, :, 0], (old.labels["prefix"] - old.labels["action"])[:, :H]
        ),
        "train quotes",
    )
    start = time.process_time()
    choices, pred = decide(
        old.x,
        old.labels["gain"][:, :H],
        old.labels["delta"][:, :H],
        new.x,
        PLAN["seed"],
    )
    elapsed = time.process_time() - start
    rows = [
        {"case": c, "model": model, "candidate_id": ALL[indices[j]]}
        for j, c in enumerate(new.cases)
        for model, indices in choices.items()
    ]
    forecasts = [
        dict(case=c, candidate_id=a, **{k: v[j, i] for k, v in pred.items()})
        for j, c in enumerate(new.cases)
        for i, a in enumerate(IDS)
    ]
    files = {
        "choices.tsv": table(rows),
        "forecast.tsv": table(forecasts),
        "PLAN.json": encoded(PLAN),
    }
    pins = {
        "choices_sha256": digest(files["choices.tsv"]),
        "files": {k: digest(v) for k, v in files.items()},
        "feature_names": new.names,
        "proposals": digest((root / "physical/test.jsonl").read_bytes()),
        "training": {
            k: digest((pre / k).read_bytes())
            for k in (
                "physical/train.jsonl",
                "physical/test.jsonl",
                "actions/train.tsv",
                "actions/held.tsv",
            )
        },
    }
    # Reusable exports are derived from pre-action data only. Keep the
    # historical nomination manifest unchanged and verify these separately.
    model = coefficients(old, new, pred)
    prefix = table(
        [
            dict(
                case=c, candidate_id=a, **dict(zip(new.names, new.x[j, i], strict=True))
            )
            for j, c in enumerate(new.cases)
            for i, a in enumerate(IDS)
        ]
    )
    decisions, details = survive_predict_apply.apply(
        model, io.StringIO(prefix.decode())
    )
    check(
        decisions == [r for r in rows if r["model"] == "survive"], "standalone choices"
    )
    for item, forecast in zip(details, forecasts, strict=True):
        check(
            all(
                abs(item[k] - forecast[k]) < 1e-7 for k in ("win", "loss", "tie", "net")
            ),
            "standalone forecast",
        )
    files["prefix.tsv"] = prefix
    files["coefficients.json"] = encoded(model)
    files["freeze.json"] = encoded(pins)
    for name, data in files.items():
        p = out / name
        if write and not p.exists():
            p.write_bytes(data)
        check(p.read_bytes() == data, "freeze changed " + name)
    print(
        pins["choices_sha256"],
        "holds",
        {
            k: int(sum(v == H))
            for k, v in choices.items()
            if not k.startswith("shuffle")
        },
        flush=True,
    )
    return out, old, new, choices, pred, elapsed


def take(a, indices):
    return a[np.arange(len(indices)), indices]


def paired(d, draw):
    boot = d[draw].sum(1)
    return {
        "total": d.sum(),
        "low": np.quantile(boot, 0.025),
        "high": np.quantile(boot, 0.975),
        "wins": (d > 0).sum(),
        "losses": (d < 0).sum(),
        "ties": (d == 0).sum(),
        "leave_one_min": d.sum() - d.max(),
        "leave_one_max": d.sum() - d.min(),
    }


def assess(split, choices, pred, d):
    y = d["gain"]
    n = len(y)
    best = y.max(1)
    draw = np.random.default_rng(PLAN["seed"] + 5).integers(
        n, size=(PLAN["bootstrap"], n)
    )
    rows = []
    for model, chosen in choices.items():
        g = take(y, chosen)
        missed = (chosen == H) & (best > 0)
        early = take(d["prefix"] - d["action"], chosen)
        est = take(np.column_stack((pred["net"], np.zeros(n))), chosen)
        risk = take(np.column_stack((pred["loss"], np.zeros(n))), chosen)
        stats = {
            k: take(d[k], chosen).sum()
            for k in ("literal", "gap", "work", "nonproof", "solve_cpu", "check_cpu")
        }
        stats.update(
            {
                k + "_saving": (d[k][:, -1] - take(d[k], chosen)).sum()
                for k in ("arrival", "action", "search1")
            }
        )
        rows.append(
            dict(
                split=split,
                model=model,
                active=(chosen != H).sum(),
                **paired(g, draw),
                **stats,
                immediate=(early > 0).sum(),
                retained=((early > 0) & (g > 0)).sum(),
                reversed=((early > 0) & (g < 0)).sum(),
                hold_misses=missed.sum(),
                hold_regret=best[missed].sum(),
                regret=(best - g).sum(),
                optimal=(g == best).sum(),
                expected=est.sum(),
                expected_losses=risk.sum(),
            )
        )
    cal = []
    strict = pred["early"] > 0
    target = y[:, :H]
    sel = choices["survive"][:, None] == np.arange(H)
    subsets = {
        "all": strict | ~strict,
        "strict": strict,
        "flat": ~strict,
        "selected": sel,
        "selected_strict": sel & strict,
    }
    for lo, hi in ((0, 0.15), (0.15, 0.25), (0.25, 0.35), (0.35, 0.5), (0.5, 1.01)):
        subsets[f"strict_{lo}_{hi}"] = (
            strict & (pred["loss"] >= lo) & (pred["loss"] < hi)
        )
    for name, mask in subsets.items():
        if not mask.any():
            continue
        v = target[mask]
        risk = pred["loss"][mask]
        losses = (v < 0).astype(float)

        # Cluster loss differences by founder, including zeros for founders
        # without an eligible candidate. Bootstrap the ratio, not individual rows.
        def brier(key, mask=mask, losses=losses):
            return ((pred[key][mask] - losses) ** 2).mean()

        dif = (
            (pred["loss"] - (target < 0)) ** 2 - (pred["now_loss"] - (target < 0)) ** 2
        ) * mask
        numer = dif.sum(1)[draw].sum(1)
        denom = mask.sum(1)[draw].sum(1)
        delta = numer[denom > 0] / denom[denom > 0]
        cal.append(
            dict(
                split=split,
                subset=name,
                count=len(v),
                founders=mask.any(1).sum(),
                wins=sum(v > 0),
                ties=sum(v == 0),
                losses=sum(v < 0),
                predicted_losses=risk.sum(),
                predicted_wins=pred["win"][mask].sum(),
                prior_brier=brier("prior_loss"),
                early_brier=brier("now_loss"),
                loss_brier=brier("loss"),
                loss_delta_low=np.quantile(delta, 0.025),
                loss_delta_high=np.quantile(delta, 0.975),
                expected=pred["net"][mask].sum(),
                earned=v.sum(),
                **{
                    key + "_rmse": np.mean((pred[key][mask] - v) ** 2) ** 0.5
                    for key in ("net", "now", "direct")
                },
            )
        )
    return rows, cal


def grouped(old):
    """Repeated random partitions of the historical founders for diagnostics."""
    y = old.labels["gain"][:, :H]
    cost = old.labels["delta"][:, :H]
    n = len(y)
    summaries = []
    cal = []
    members = []
    for rep in range(3):
        rng = np.random.default_rng(PLAN["seed"] + rep + 1)
        fold = rng.permutation(n) % 5
        choices = {}
        pred = {}
        for k in range(5):
            test = fold == k
            a, p = decide(
                old.x[~test],
                y[~test],
                cost[~test],
                old.x[test],
                PLAN["seed"] + 10 * rep + k,
                False,
            )
            for key, vals in a.items():
                choices.setdefault(key, np.empty(n, int))[test] = vals
            for key, vals in p.items():
                pred.setdefault(key, np.empty_like(y))[test] = vals
        rows, records = assess(f"old{rep}", choices, pred, old.labels)
        summaries.extend(rows)
        cal.extend(records)
        members.extend(
            dict(
                case="old/" + c,
                repetition=rep,
                fold=fold[j],
                **{k: ALL[v[j]] for k, v in choices.items()},
            )
            for j, c in enumerate(old.cases)
        )
    return summaries, cal, members


def ladder(ledger):
    """Cumulative session meters and profile costs at each (re)proof."""
    profile = proof = 0
    points = []
    for line in ledger.read_text().splitlines():
        e = json.loads(line)
        if e["event"] == "profile":
            profile += e["work"]
        if e["event"] == "commit":
            last = e
            # Snapshot reads are charged separately from profile events.
            folder = ledger.parent / e["snapshot"]
            profile += sum(
                (folder / f).stat().st_size
                for f in ("source.pb", "witness.pb", "trace.jsonl")
            )
        if e["event"] == "proof":
            proof += e["work"] + e["verify_work"]
            work = profile + sum(
                last[k + "_work"]
                for k in ("chart", "membership", "producer", "publication", "trace")
            )
            check(
                last["snapshot"] == e["snapshot"] and e["verified"], "proof checkpoint"
            )
            search = sum(last[k + "_work"] for k in ("chart", "membership", "producer"))
            points.append((work + proof, work, last["total"], search))
    check(len(points) == 3, "checkpoint count")
    return points


def integrate(meter, bounds, costs, metrics, prefix, choices):
    """Mean saving under a common uniform ceiling over the historical IQR.

    Partition each matched pair's interval at all six paid checkpoints.
    Report the contribution while both sides afford equal numbers of jobs
    separately from intervals in which either side reaches an extra job.
    Count no-proof prefix vs proved arrival as unequal progress.
    """
    lo, hi = map(int, bounds)
    n = len(costs)
    boot = np.random.default_rng(PLAN["seed"] + 5).integers(
        n, size=(PLAN["bootstrap"], n)
    )
    result = []
    for name, pick in choices.items():
        if name.startswith("shuffle"):
            continue
        a, b = costs[:, -1], take(costs, pick)
        score_a = np.column_stack((prefix, metrics[:, -1]))
        score_b = np.column_stack((prefix, take(metrics, pick)))
        knots = np.sort(
            np.column_stack((np.full(n, lo), np.full(n, hi), a, b)).clip(lo, hi), axis=1
        )
        widths = np.diff(knots, axis=1)

        def index(c, knots=knots):
            return (c[:, :, None] <= knots[:, None, :-1]).sum(axis=1)

        i, j = index(a), index(b)
        v = np.take_along_axis(score_a, i, axis=1) - np.take_along_axis(
            score_b, j, axis=1
        )
        area = v * widths
        weight = hi - lo
        diff = area.sum(1) / weight

        # Independently integrate by summing checkpoint improvements, each
        # multiplied by the measure of budgets that can afford it.
        def integral(c, values, weight=weight):
            return values[:, 0] * weight + (
                np.diff(values, axis=1) * (hi - c.clip(lo, hi))
            ).sum(1)

        check(
            np.array_equal(integral(a, score_a) - integral(b, score_b), area.sum(1)),
            "AUC",
        )
        result.append(
            dict(
                meter=meter,
                lo=lo,
                hi=hi,
                model=name,
                **paired(diff, boot),
                tied_progress=area[i == j].sum() / weight,
                more_progress=area[i < j].sum() / weight,
                less_progress=area[i > j].sum() / weight,
                more_exposure=widths[i < j].sum() / weight,
                less_exposure=widths[i > j].sum() / weight,
            )
        )
    return result


def caps(directory, old, new, choices):
    """Common native meter sensitivities. Never substitute unobserved savings."""
    labels = new.labels
    ladder_rows = np.array(
        [
            [ladder(directory / "held/runs" / c / a / "run/LEDGER.jsonl") for a in ALL]
            for c in new.cases
        ]
    )
    for j, key in enumerate(("arrival", "search1", "literal")):
        check(np.array_equal(ladder_rows[:, :, j, 2], labels[key]), key)
    summaries = []
    auc = []

    def record(meter, cap, jobs, score, cost):
        for model, act in choices.items():
            if model.startswith("shuffle"):
                continue
            g = score[:, -1] - take(score, act)
            jj = take(jobs, act)
            summaries.append(
                {
                    "meter": meter,
                    "cap": cap,
                    "model": model,
                    "saving": g.sum(),
                    "wins": sum(g > 0),
                    "ties": sum(g == 0),
                    "losses": sum(g < 0),
                    "jobs_at_prefix": sum(jj < 0),
                    "arrivals": sum(jj == 0),
                    "one": sum(jj == 1),
                    "two": sum(jj == 2),
                    "spent": take(cost, act).sum(),
                }
            )

    for k, key in enumerate(("work", "nonproof")):
        billed = ladder_rows[:, :, :, k]
        check(np.array_equal(billed[:, :, -1], labels[key]), key + " terminal billing")
        check((np.diff(billed, axis=-1) >= 0).all(), "monotone meter")
        quantiles = np.quantile(
            old.labels[key], [0.25, 0.5, 0.75], method="inverted_cdf"
        )
        auc.extend(
            integrate(
                key,
                quantiles[[0, -1]],
                billed,
                ladder_rows[:, :, :, 2],
                labels["prefix"][:, 0],
                choices,
            )
        )
        for cap in quantiles:
            afforded = (billed <= cap).sum(2) - 1

            def pick(vals, afforded=afforded):
                return np.take_along_axis(
                    vals, afforded.clip(min=0)[:, :, None], axis=-1
                )[:, :, 0]

            # Every decision starts from a known common incumbent. If no
            # arrival proof is reachable, keep that tree, debit the whole cap.
            score = np.where(
                afforded < 0, labels["prefix"], pick(ladder_rows[:, :, :, 2])
            )
            work = np.where(afforded < 0, cap, pick(billed))
            record(key, int(cap), afforded, score, work)
    cuts = json.loads((directory / "caps.json").read_text())["caps"]
    search = ladder_rows[:, :, :, 3] - ladder_rows[:, :, 0:1, 3]
    auc.extend(
        integrate(
            "search",
            (cuts[0], cuts[-1]),
            search,
            ladder_rows[:, :, :, 2],
            labels["prefix"][:, 0],
            choices,
        )
    )
    rows = read_rows(directory / "budgets.tsv")
    check(len(rows) == len(cuts) * len(new.cases) * len(ALL), "search caps")
    for cap in cuts:
        by = {(r["case"], r["candidate_id"]): r for r in rows if int(r["cap"]) == cap}

        def field(name, by=by):
            return np.array([[int(by[c, a][name]) for a in ALL] for c in new.cases])

        js = field("jobs")
        score = field("score")
        check(np.array_equal((search <= cap).sum(2) - 1, js), "search checkpoint")
        check(
            np.array_equal(
                score,
                np.take_along_axis(ladder_rows[:, :, :, 2], js[:, :, None], axis=-1)[
                    :, :, 0
                ],
            ),
            "search recost",
        )
        record("search", cap, js, score, field("search_work"))
    return summaries, auc


def charge(new, old):
    """Regenerate the prefix and all legal package prices, no continuation."""
    import realize_trials as rt

    quote = []
    prev = rt.SEED
    rt.SEED = 7719302
    try:
        for record in new.records:
            t = time.process_time()
            x = rt.data(record["case"])
            names = rt.f.names(x)
            costs = rt.f.scores(x)
            check(
                record["stages"] == [rt.stage(x, costs, k) for k in range(3)],
                "prefix prices",
            )
            mode = int(record["case"].split("-")[-1]) % 4
            old_lits = []

            def literal(root, bits, graft, x=x, old_lits=old_lits):
                _, _, label, value = rt.assignment(
                    x, root, bits, old_lits[root][2] if graft else None
                )
                return root, bits, label, value

            for i, (r, b) in enumerate(rt.PREFIX):
                old_lits.append(literal(r, b, i >= 2 and mode & (1 << r)))
            for action in record["candidates"]:
                donors = []
                rights = action["installed"]
                pieces = (
                    [[k] for k in rights]
                    if action["pack"] in ("split", "cross")
                    else ([rights] if rights else [])
                )
                for subset in pieces:
                    r = names[subset[0]][0]
                    bits = rt.PREFIX[r][1]
                    for item in subset:
                        _, slot, allele = names[item]
                        bits = (bits & ~(1 << slot)) | (allele << slot)
                    donors.append(literal(r, bits, action["pack"] == "graft"))
                price, n, k = rt.closure(costs, old_lits + donors)
                folded = rt.closure(
                    costs,
                    [(r, b, np.array([0]), v) for r, b, _, v in old_lits + donors],
                )[0]
                f = action["features"]
                d = [
                    min(int((a != top).sum()) for q, _, a, _ in old_lits if q == r)
                    for r, _, top, _ in donors
                ]
                check(
                    (price, folded, n, k, sum(d), d.count(0))
                    == (
                        action["physical"]["after"],
                        action["physical"]["folded"],
                        f["support_size"],
                        f["top_aliases"],
                        f["root_hamming"],
                        f["root_matches"],
                    ),
                    "quotation",
                )
            quote.append(time.process_time() - t)
    finally:
        rt.SEED = prev
    t = time.process_time()
    fit(old.x, old.labels["gain"][:, :H], old.labels["delta"][:, :H], new.x)
    return {
        "quote": sum(quote),
        "quotes": quote,
        "fit_and_predict": time.process_time() - t,
        "new_features": new.elapsed,
        "old_features": old.elapsed,
    }


def search_panel(directory, p):
    """Checkpoint scores and cumulative incremental search work from ledgers."""

    def read(c, a):
        split = "train" if c.startswith("train-") else "held"
        ledger = directory / split / "runs" / c / a / "run/LEDGER.jsonl"
        events = map(json.loads, ledger.read_text().splitlines())
        commits = [e for e in events if e["event"] == "commit"]
        check([c["jobs"] for c in commits[-3:]] == [0, 1, 2], "search horizon")
        return [
            [
                sum(c[k + "_work"] for k in ("chart", "membership", "producer")),
                c["total"],
            ]
            for c in commits[-3:]
        ]

    q = np.array([[read(c, a) for a in ALL] for c in p.cases])
    for step, k in enumerate(("arrival", "search1", "literal")):
        check(np.array_equal(q[:, :, step, 1], p.labels[k]), "checkpoint price")
    return q[:, :, :, 0] - q[:, :, 0:1, 0], q[:, :, :, 1]


def exploratory(args, old, new, choices):
    """Post hoc objective ablation. Never called by freeze.

    Hold the feature basis and direct ridge penalty fixed. Fit the average
    score saving over the uniform historical search budget interval.
    """
    t, v = search_panel(args.pre / "actions", old)
    lo, mid, hi = np.quantile(
        t[:, :, 1:], [0.25, 0.5, 0.75], method="inverted_cdf"
    ).astype(int)
    check(
        [lo, mid, hi]
        == json.loads((args.root / "actions/caps.json").read_text())["caps"],
        "historical caps",
    )
    exposure = (hi - np.clip(t[:, :, 1:], lo, hi)) / (hi - lo)
    expected = v[:, :, 0] + (np.diff(v, axis=-1) * exposure).sum(-1)
    target = expected[:, [-1]] - expected

    # Positive immediate and flat offers use the same separate standardization
    # as the terminal-only ridge. There is no calibration on new outcomes.
    def predict(x, y, test):
        a, b = x.reshape(-1, x.shape[-1]), test.reshape(-1, test.shape[-1])
        values = np.zeros(len(b))
        for active in (True, False):
            i = (a[:, 0] > 0) == active
            j = (b[:, 0] > 0) == active
            u, w = scaled(a[i], b[j])
            values[j] = w @ ridge(u, y.ravel()[i], PLAN["ridge"])
        g = values.reshape(test.shape[:2])
        return np.where(g.max(1) > 0.5, g.argmax(1), H), g

    historical = []
    for rep in range(3):
        fold = np.random.default_rng(PLAN["seed"] + rep + 1).permutation(len(t)) % 5
        a = np.full(len(t), H)
        for k in range(5):
            test = fold == k
            a[test], _ = predict(old.x[~test], target[~test, :H], old.x[test])
        historical.append({"active": sum(a != H), "area": take(target, a).sum()})
    selected, values = predict(old.x, target[:, :H], new.x)
    cost, metric = search_panel(args.root / "actions", new)
    forecasts = np.column_stack((values, np.zeros(len(values))))
    models = {
        "area": selected,
        "direct": choices["direct"],
        "survive": choices["survive"],
    }
    result = integrate(
        "search", (lo, hi), cost, metric, new.labels["prefix"][:, 0], models
    )
    for row in result:
        act = models[row["model"]]
        row.update(
            active=sum(act != H),
            prediction=take(forecasts, act).sum(),
            terminal=take(new.labels["gain"], act).sum(),
        )
    return {
        "warning": "Retrospective objective comparison after the held evaluation. No new prospective test.",
        "historical": historical,
        "fresh": result,
        "exploratory_choices": {
            c: ALL[j] for c, j in zip(new.cases, selected, strict=True)
        },
    }


def coefficients(old, new, pred):
    """Expose the fitted policy, then reconstruct its predictions independently."""
    model = {"columns": old.names}
    fit(
        old.x,
        old.labels["gain"][:, :H],
        old.labels["delta"][:, :H],
        new.x,
        export=model,
    )
    # Check that the *serialized* parameters suffice to recover decisions.
    saved = json.loads(encoded(model))
    g = np.zeros(pred["net"].shape)
    for stratum, idx in (("strict", new.x[:, :, 0] > 0), ("flat", new.x[:, :, 0] == 0)):
        m = saved[stratum]
        v = ((new.x[idx] - m["mean"]) / m["scale"]).clip(-4, 4)
        w = np.column_stack((np.ones(len(v)), v))
        odds = np.exp(w @ np.asarray(m["logit_win_loss"]))
        probabilities = odds / (1 + odds.sum(1, keepdims=True))
        for j, k in enumerate(("win", "loss")):
            check(
                np.allclose(probabilities[:, j], pred[k][idx], atol=1e-8, rtol=0),
                "serialized odds",
            )
            size = np.clip(w @ np.array(m[k]), 1, m[k + "_max"])
            g[idx] += (1 - 2 * j) * size * probabilities[:, j]
    check(np.allclose(pred["net"], g, atol=1e-7, rtol=0), "serialized utility")
    check(
        np.array_equal(
            np.where(g.max(1) > 0.5, g.argmax(1), H),
            np.where(pred["net"].max(1) > 0.5, pred["net"].argmax(1), H),
        ),
        "serialized choices",
    )
    return saved


def evaluate(args, out, old, new, choices, pred, elapsed):
    directory = args.root / "actions"
    new.labels = labels(directory, ["held.tsv"], new.cases)
    d = new.labels
    check(
        np.array_equal(new.x[:, :, 0], (d["prefix"] - d["action"])[:, :H]),
        "held quotes",
    )
    for p in (old, new):
        check((p.labels["prefix"][:, 0] == p.x[:, 0, 2]).all(), "prior score")
    rows, cal = assess("new", choices, pred, d)
    oof, cal_oof, members = grouped(old)
    budgets, auc = caps(directory, old, new, choices)
    timing = charge(new, old)
    timing["fit_all_including_nulls"] = elapsed
    selected = choices["survive"]
    gains = d["gain"]
    g = take(gains, selected)
    opt = gains.max(1)
    cases = [
        dict(
            case="new/" + c,
            candidate_id=ALL[selected[j]],
            gain=g[j],
            best=opt[j],
            regret=opt[j] - g[j],
            oracle=",".join(a for i, a in enumerate(ALL) if gains[j, i] == opt[j]),
            **{
                k: take(gains, v)[j]
                for k, v in choices.items()
                if not k.startswith("shuffle")
            },
        )
        for j, c in enumerate(new.cases)
    ]
    boot = np.random.default_rng(PLAN["seed"] + 5).integers(
        len(g), size=(PLAN["bootstrap"], len(g))
    )
    compare = [
        dict(
            control=k, differ=(v != selected).sum(), **paired(g - take(gains, v), boot)
        )
        for k, v in choices.items()
        if not k.startswith("shuffle") and k != "survive"
    ]
    # Preserve the selected action histogram exactly, including all holds.
    rng = np.random.default_rng(PLAN["seed"] + 71)
    permuted = np.array(
        [take(gains, rng.permutation(selected)).sum() for _ in range(4000)]
    )
    summary = {
        "oracle": opt.sum(),
        "opportunities": (opt > 0).sum(),
        "hold": d["literal"][:, -1].sum(),
        "median_shuffled_labels": np.median(
            [r["total"] for r in rows if r["model"].startswith("shuffle")]
        ),
        "action_permutation": np.quantile(permuted, [0.025, 0.5, 0.975]).tolist(),
        "action_permutation_ge": (permuted >= g.sum()).mean(),
        "held_sha256": digest((directory / "held.tsv").read_bytes()),
        "budget_sha256": digest((directory / "budgets.tsv").read_bytes()),
    }
    files = {
        "policies.tsv": table(rows + oof),
        "calibration.tsv": table(cal + cal_oof),
        "historical.tsv": table(members),
        "cases.tsv": table(cases),
        "contrasts.tsv": table(compare),
        "caps.tsv": table(budgets),
        "auc.tsv": table(auc),
        "explore.json": encoded(exploratory(args, old, new, choices)),
        "summary.json": encoded(summary),
    }
    for name, data in files.items():
        p = out / name
        if args.mode == "score" and not p.exists():
            p.write_bytes(data)
        check(p.read_bytes() == data, "score changed " + name)
    if args.mode == "score" and not (out / "cpu.json").exists():
        (out / "cpu.json").write_bytes(encoded(timing))
    print(summary)
    print(next(r for r in rows if r["model"] == "survive"))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("pre", type=Path)
    parser.add_argument("root", type=Path)
    parser.add_argument("mode", choices=("freeze", "score", "check"))
    args = parser.parse_args()
    state = lock(args.pre, args.root, args.mode == "freeze")
    if args.mode != "freeze":
        evaluate(args, *state)


if __name__ == "__main__":
    main()
