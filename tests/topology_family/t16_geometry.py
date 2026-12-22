"""Ordered ABC paths. Freeze on A15 plus paid A16 offers before grading."""

import argparse
from collections import Counter, defaultdict
from hashlib import sha256
from pathlib import Path
from random import Random
from statistics import fmean

import a15_temporal as base
from a15_temporal_actions import features
from a15_founder import parse
from campaign import table
from optimal import check

FILTERS = ("oriented", "unsigned", "shuffle")
MODES = ("direct", "rights", "transport", *FILTERS, *("transport+" + m for m in FILTERS))
TIPS = {1 << i for i in range(297)}


def digest(path):
    return sha256(path.read_bytes()).hexdigest()


def smooth(faces, signal, unsigned=False):
    """Apply B' D^{-1} B / 3. Shared formal edges need no third prices."""
    sums = defaultdict(float)
    degree = Counter()
    for face, value in zip(faces, signal, strict=True):
        for edge, sign in face:
            sums[edge] += value if unsigned else sign * value
            degree[edge] += 1
    means = {k: v / (3 * degree[k]) for k, v in sums.items()}
    return [sum(means[e] if unsigned else s * means[e] for e, s in face) for face in faces]


def face(a, b, c):
    return tuple(((x, y), 1) if x < y else ((y, x), -1) for x, y in ((a, b), (b, c), (c, a)))


def summary(z, gap):
    if not z:
        return [0.] * 5
    return [max(z) - gap, fmean(z), fmean(t*t for t in z), sum(t > gap for t in z),
            max(0, max(z) - gap) if gap <= 1 else 0]


def construct(start, acts, pairs):
    # Disable all A15 spectral columns for the direct comparator.
    modes, base.MODES = base.MODES, []
    try:
        menu, floor = features(start, acts, list(pairs.values()), "pair")
    finally:
        base.MODES = modes
    s = int(start["score"])
    first = {i: int(r["value"]) for i, r in enumerate(acts) if r["value"]}
    names = [(int(r["cut"], 16), int(r["graft"], 16)) for r in acts]
    check(len(set(names)) == 24 and all(not x & y for x, y in names), "bad names")
    root = parse(start["clades"]) | TIPS
    check({c for c, (x, y) in enumerate(names) if x in root and y in root and (x | y) not in root}
          == set(first), "root legality")
    faces, signal, shuffled = [], [], []
    ranges = {}
    stats = Counter()
    for (a, b), r in sorted(pairs.items()):
        row = menu[a, b]
        now = (root - parse(r["removed"])) | parse(r["added"])
        check(len(now) == 592, "AB endpoint")
        history = [0] * 8
        legal, gains, full = [], [], []
        for c, (x, y) in enumerate(names):
            if c in (a, b):
                continue
            live = x in now and y in now and (x | y) not in now
            ac, bc = (a, c) in pairs, (b, c) in pairs
            history[4 * (c in first) + 2 * ac + live] += 1
            if not live:
                continue
            legal.append(c)
            z = s - first[c] if c in first else 0
            left = first[a] - menu[a, c]["quote"] if ac else None
            right = first[b] - menu[b, c]["quote"] if bc else None
            if ac and bc and c in first:
                gain = left + right - z
                full.append(gain)
            else:
                gain = left if ac else right if bc else z
            gains.append(gain)
            faces.append(face(a, b, c))
        gap = row["quote"] - floor
        row.update(legal=legal, rights=history + [len(full)], key=r["key"],
                   transport=summary(gains, gap) + summary(full, gap) + [len(full)])
        ranges[a, b] = len(signal), len(faces), gap
        signal.extend(gains)
        Random(f'{start["key"]}-{names[a]}-{names[b]}').shuffle(gains)
        shuffled.extend(gains)
        stats.update({f"{k:03b}": n for k, n in enumerate(history)})
        stats["complete"] += len(full)
    for name in FILTERS:
        z = shuffled if name == "shuffle" else signal
        h = smooth(faces, z, name == "unsigned")
        h2 = smooth(faces, h, name == "unsigned")
        contrast = [a-b for a, b in zip(z, h, strict=True)]
        for p, (i, j, gap) in ranges.items():
            row = menu[p]
            row[name] = sum((summary(x[i:j], gap) for x in (h, h2, contrast)), [])
            row["transport+" + name] = row["transport"] + row[name]
    return floor, menu, stats


def inputs(root, training):
    paid = root if training else root / "paid"
    starts = {s["start"]: s for s in base.rows(root / "starts.tsv")}
    acts, orders, truth = defaultdict(list), defaultdict(dict), {}
    for r in base.rows(paid / "actions.tsv"):
        acts[r["start"]].append({k: r[k] for k in ("id", "cut", "graft", "value")})
    tested = set()
    for r in base.rows(paid / "orders.tsv"):
        n, a, b = r["start"], int(r["a"]), int(r["b"])
        check((n, a, b) not in tested and 0 <= a < 18 and 0 <= b < 24 and a != b, "bad pair")
        tested.add((n, a, b))
        check(training or "best_ab" not in r and "prices" not in r, "unsealed input")
        if r["after_ab"]:
            orders[n][a, b] = {k: r[k] for k in (
                "a b cut_b graft_b after_ab disjoint profiles splits removed added key".split())}
            if training:
                truth[n, a, b] = int(r["best_ab"])
    check(len(tested) == 414 * len(starts) and starts.keys() == orders.keys(), "panel")
    for n, s in sorted(starts.items()):
        check([int(t["id"]) for t in acts[n]] == list(range(24)), "action table")
        floor, menu, stats = construct(s, acts[n], orders[n])
        for (a, b), row in menu.items():
            if training:
                row["gain"] = max(0, floor - truth[n, a, b])
        yield n, s, floor, menu, stats


def freeze(prior, held, out):
    out.mkdir(exist_ok=True, parents=True)
    train, groups, keys = [], [], set()
    for n, s, _, menu, _ in inputs(prior, True):
        keys.add(s["key"])
        train.extend(menu.values())
        groups.extend([n]*len(menu))
    check(len(keys) == 105, "wrong prior")
    y = [r["gain"] for r in train]
    direct = base.ridge([r["direct"] for r in train], y, groups)
    residual = [v - base.dot(r["direct"], direct) for v, r in zip(y, train, strict=True)]
    coefs = {m: base.ridge([r[m] for r in train], residual, groups) for m in MODES[1:]}
    table(out / "weights.tsv", "arm index weight", (
        (m, i, w) for m, ws in dict(direct=direct, **coefs).items() for i, w in enumerate(ws)))
    rights, offers, fresh = [], [], set()
    for n, s, floor, menu, stats in inputs(held, False):
        check(s["key"] not in keys | fresh, "founder overlap")
        fresh.add(s["key"])
        rights.append([n, len(menu), *(stats[f"{k:03b}"] for k in range(8)), stats["complete"]])
        for (a, b), row in menu.items():
            d = base.dot(row["direct"], direct)
            estimates = [round(d, 8)] + [round(d + base.dot(row[m], w), 8) for m, w in coefs.items()]
            offers.append([n, a, b, row["key"], floor, row["quote"], ",".join(map(str, row["legal"])),
                           *estimates])
    table(out / "history.tsv", "start pairs 000 001 010 011 100 101 110 111 complete", rights)
    table(out / "forecasts.tsv", "start a b key floor quote legal " + " ".join(MODES), offers)
    files = [Path(__file__), prior/"orders.tsv", held/"starts.tsv",
             held/"paid/actions.tsv", held/"paid/orders.tsv", out/"weights.tsv", out/"forecasts.tsv"]
    table(out / "lock.tsv", "file hash", ((f.name, digest(f)) for f in files))
    print("sealed", len(fresh), len(offers), digest(out / "forecasts.tsv"))


def grade(held, out):
    lock = {r["file"]: r["hash"] for r in base.rows(out / "lock.tsv")}
    check(lock["forecasts.tsv"] == digest(out/"forecasts.tsv"), "changed forecasts")
    scored = {}
    for r in base.rows(held/"orders.tsv"):
        if r["after_ab"]:
            k = r["start"], int(r["a"]), int(r["b"])
            check(k not in scored, "duplicate outcome")
            scored[k] = r
    menus = defaultdict(dict)
    for r in base.rows(out/"forecasts.tsv"):
        n, a, b = r["start"], int(r["a"]), int(r["b"])
        label = scored.pop((n, a, b))
        prices = {i: int(v) for i, v in enumerate(label["prices"].split(",")) if v.isdigit()}
        check(r["legal"] == ",".join(map(str, prices)) and r["key"] == label["key"] and
              r["quote"] == label["after_ab"] and
              int(label["best_ab"]) == min([int(r["quote"]), *prices.values()]), "illegal continuation")
        menus[n][a, b] = dict(r, gain=max(0, int(r["floor"]) - int(label["best_ab"])))
    check(not scored, "missing offers")
    decisions, stats = [], defaultdict(Counter)
    for n, menu in menus.items():
        best = max(t["gain"] for t in menu.values())
        for m in MODES:
            rank = sorted(menu, key=lambda p: (-float(menu[p][m]), int(menu[p]["quote"]), p))
            p = rank[0]
            if m == "direct":
                control = p
            r = menu[p]
            changed, endpoint = p != control, r["key"] != menu[control]["key"]
            gains = [menu[k]["gain"] for k in rank]
            first = next((i + 1 for i, g in enumerate(gains) if g), 0)
            win = [float(t[m]) for t in menu.values() if t["gain"]]
            lose = [float(t[m]) for t in menu.values() if not t["gain"]]
            auc = (fmean((x > y) + 0.5 * (x == y) for x in win for y in lose) if win and lose else None)
            varying = len({round(float(t[m])-float(t["direct"]), 8) for t in menu.values()}) > 1
            decisions.append([n, m, *p, r["floor"], r["gain"], best, best-r["gain"], int(changed),
                              int(endpoint), first, sum(g > 0 for g in gains), int(varying),
                              "-" if auc is None else round(auc, 6)])
            for group in ("all", n.split("-")[1]):
                s = stats[group, m]
                s.update(cases=1, informative=best > 0, changed=changed, endpoint=endpoint,
                         varied=varying, gain=r["gain"], regret=best-r["gain"],
                         changed_live=changed and best > 0, varied_live=varying and best > 0,
                         win=r["gain"] > menu[control]["gain"], loss=r["gain"] < menu[control]["gain"],
                         auc=auc or 0, n=auc is not None)
                for k in (1, 2, 4, 8):
                    s[f"hit{k}"] += int(any(gains[:k]))
    table(out/"decisions.tsv", "start arm a b floor gain best regret changed endpoint first winners varying auc",
          decisions)
    keys = ("cases informative varied varied_live changed endpoint changed_live win loss "
            "hit1 hit2 hit4 hit8 gain regret")
    table(out/"summary.tsv", "group arm " + keys + " macro_auc", (
        [group, m, *(s[k] for k in keys.split()), round(s["auc"]/s["n"], 6) if s["n"] else "-"]
        for (group, m), s in stats.items()))
    print("verified third-action legality on", sum(map(len, menus.values())), "ordered offers")


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("phase", choices=["freeze", "grade"])
    for name in ("prior", "held", "out"):
        cli.add_argument(name, type=Path)
    args = cli.parse_args()
    if args.phase == "freeze":
        freeze(args.prior, args.held, args.out)
    else:
        grade(args.held, args.out)
