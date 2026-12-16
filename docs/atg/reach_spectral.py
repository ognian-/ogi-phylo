"""Frozen first-parent priors from conditional legal child incidence."""

import argparse
from collections import defaultdict
from pathlib import Path

import geo_panel as ep
import numpy as np
from frontier_actions import digest, read, require
from resume_spectral_geometry import operator
from shift_utility import ridge
from survive_predict import read_rows

SEED = 7719317
GEOMETRY = ("direct", "normalized", "spectral", "shuffle")
MODELS = ("price", "context", *GEOMETRY)
STEPS = ("arrival", "search1", "search2", "search4")
TARGETS = (*STEPS, "utility")
PRIOR = "atg-resume.GAZBbePV"


def conflict(a, b):
    # Same split on different first children. Ambiguity is consistent
    # whenever either state remains in the intersection at this site.
    r, x = a
    s, y = b
    return ((r | x) & (s | y) & ~((r & s) | (x & y))).bit_count()


def incidence(parents, arcs):
    columns = sorted({a["split"] for a in arcs})
    index = {name: j for j, name in enumerate(columns)}
    rows = {r["parent"]: i for i, r in enumerate(parents)}
    a = np.zeros((len(rows), len(columns)))
    z = np.zeros((*a.shape, 7))
    masks = defaultdict(dict)
    for r in arcs:
        i = rows[r["parent"]]
        j = index[r["split"]]
        require(not a[i, j] and int(r["gain"]) > 0, "arc collision")
        gain = int(r["gain"]) + int(r["reply_gain"])
        a[i, j] = gain
        m = int(r["mask_ref"]), int(r["mask_alt"])
        masks[j][i] = m
        z[i, j, :6] = [
            gain,
            int(r["novel"]),
            int(r["reply_count"]),
            int(r["parent_flip"]),
            (m[0] & m[1]).bit_count(),
            int(r["reply_gain"]),
        ]
    for j, col in masks.items():
        for i, x in col.items():
            z[i, j, 6] = sum(conflict(x, y) for y in col.values()) / max(
                1, len(col) - 1
            )
    for i, r in enumerate(parents):
        require(
            int(r["before"]) - int(r["price"]) == int(a[i].max()), "unreachable price"
        )
    return a, z


def summaries(a, z):
    out = {}
    for model, w in zip(GEOMETRY, operator(a), strict=True):
        p = (np.maximum(w, 0) + 1e-6) * (a > 0)
        p /= p.sum(axis=1, keepdims=True)
        means = (z * p[:, :, None]).sum(axis=1)
        # Expected mass placed by other parents on a physically shared split.
        shared = (p * (p.sum(axis=0) - p)).sum(axis=1) / max(1, len(a) - 1)
        spread = ((a - means[:, 0, None]) ** 2 * p).sum(axis=1)
        out[model] = np.column_stack((means, shared, spread)).round(9).tolist()
    return out


def keyfile(path, files):
    files[str(path)] = digest(path)
    return read_rows(path)


def menus(q, files, discovery):
    base = q.parent / PRIOR if discovery else q
    spec = keyfile(base / "policy/roster.tsv", files)
    require(
        all(int(s["seed"]) == SEED - int(discovery) for s in spec),
        "wrong seed",
    )
    data = q / "temporal" / ("prior" if discovery else "fresh")
    parents = defaultdict(list)
    for r in keyfile(data / "parents.tsv", files):
        if r.get("status", "offer") == "offer":
            parents[r["case"]].append(r)
    arcs = defaultdict(list)
    for r in keyfile(data / "arcs.tsv", files):
        arcs[r["case"]].append(r)
    entries = {}
    for s in spec:
        c = s["case"]
        options = sorted(parents[c], key=lambda r: r["parent"])
        entries[c] = {}
        if not options:
            require(not arcs[c], "orphan arc")
            continue
        require(len(options) == len({r["parent"] for r in options}), "parent ID")
        a, z = incidence(options, arcs[c])
        summary = summaries(a, z)
        for i, r in enumerate(options):
            require(r["before"] == s["admission"], "intervention price")
            entries[c][r["parent"]] = {
                "data": r,
                "context": [
                    int(r["before"]),
                    int(s["acquisition_work"]) / 1e6,
                    int(s["work"]) / 1e6,
                ],
                "common": [
                    len(options),
                    a.shape[1],
                    int((a[i] > 0).sum()),
                    int(r["mask_changed"]),
                    int(r["mask_ambiguous"]),
                ],
                "features": {m: summary[m][i] for m in GEOMETRY},
            }
    require(len(entries) == 64, "roster")
    return entries


def vector(item, quote, m):
    if m == "price":
        return []
    x = [*item["context"], int(item["data"]["before"]) - quote]
    if m != "context":
        x.extend(item["common"])
        x.extend(item["features"][m])
    return x


def train(q, files):
    menus0 = menus(q, files, True)
    source = q.parent / PRIOR / "spectral"
    offers = {r["case"]: r for r in keyfile(source / "unseen.tsv", files)}
    paid = keyfile(source / "paid.tsv", files)
    y = []
    x = defaultdict(list)
    links = []
    for r in paid:
        case = r["case"]
        p = offers[case]
        matching = [
            m
            for m in menus0[case].values()
            if m["data"]["neutral_sha"] == p["neutral_sha"]
        ]
        require(len(matching) == 1, "discovery owner")
        item = matching[0]
        d = item["data"]
        receipt = source / "unseen" / case / "check.stdout"
        files[str(receipt)] = digest(receipt)
        require(
            files[str(receipt)] == r["receipt"]
            and read(receipt)["best_checked"]["TOTAL"] == int(r["search4"]),
            "discovery receipt",
        )
        price = int(p["price"])
        require(price == int(r["arrival"]) >= int(d["price"]), "discovery quote")
        links.append(
            {
                "case": case,
                "parent": d["parent"],
                "quote": price,
                "best": d["price"],
                "same_child": int(d["child_sha"] == p["child_sha"]),
            }
        )
        for m in MODELS:
            x[m].append(vector(item, price, m))
        y.append([*[price - int(r[k]) for k in STEPS[1:]], int(r["work"]) / 1e6])
    require(len(links) == 62, "discovery count")
    return {m: ridge(x[m], y) for m in MODELS}, links


def monotone(v):
    # Equal-weight isotonic projection of residual savings. At three
    # checkpoints the max-min formula is cheap and needs no search.
    return [
        max(
            0.0,
            max(
                min(float(np.mean(v[a : b + 1])) for b in range(i, len(v)))
                for a in range(i + 1)
            ),
        )
        for i in range(len(v))
    ]


def estimates(beta, entries):
    for case, family in sorted(entries.items()):
        for parent, r in family.items():
            d = r["data"]
            price = int(d["price"])
            for m in MODELS:
                v = np.array([1.0, *vector(r, price, m)]) @ np.array(beta[m])
                remaining = np.array(monotone(v[:3]))
                work = max(float(v[3]), 0.0)
                scores = [price, *(price - remaining)]
                yield {
                    "case": case,
                    "method": parent,
                    "model": m,
                    **dict(zip(STEPS, np.round(scores, 8), strict=True)),
                    "work": round(work, 8),
                    "utility": round(float(scores[-1]) + work / 5, 8),
                }


def choices(entries, forecasts):
    grouped = defaultdict(list)
    for r in forecasts:
        grouped[r["case"], r["model"]].append(r)
    for case in sorted(entries):
        for m in MODELS:
            candidates = grouped[case, m]
            yield {
                "case": case,
                "model": m,
                "parents": len(candidates),
                **{
                    k: min(candidates, key=lambda r: (r[k], r["method"]))["method"]
                    if candidates
                    else "ordinary"
                    for k in TARGETS
                },
            }


def freeze(q, check):
    root = q / "spectral"
    plan = root / "plan.json"
    registry = q / "panel/registration.json"
    require(read(registry)[str(plan)] == digest(plan), "registration")
    pins = {str(f): digest(f) for f in (plan, registry)}
    beta, links = train(q, pins)
    entries = menus(q, pins, False)
    forecasts = list(estimates(beta, entries))
    policies = list(choices(entries, forecasts))
    out = {
        "discovery.tsv": ep.tsv(links),
        "predictions.tsv": ep.tsv(forecasts),
        "decisions.tsv": ep.tsv(policies),
    }
    meta = {
        "seed": SEED,
        "inputs": pins,
        "code": ep.pins(
            ep.SOURCE,
            ["reach_spectral.py", "resume_spectral_geometry.py", "shift_utility.py"],
        ),
        "fits": beta,
        "units": "Minimize projected score. Work in millions, utility column is penalized score. Price uses historical mean future savings and bill. Ties to lexical parent ID. If no eligible parent use ordinary, excluded from predictive losses.",
        "files": {k: ep.sha(v) for k, v in out.items()},
    }
    out["freeze.json"] = ep.encode(meta)
    ep.publish(root, out, check)
    print(ep.sha(out["freeze.json"]), len(forecasts), len(policies))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    freeze(args.archive.resolve(), args.check)
