"""B25 named permission histograms, subset controls and temporal transfer."""
from argparse import ArgumentParser
from collections import Counter, defaultdict
from fractions import Fraction
from hashlib import sha256
from pathlib import Path
from subprocess import run

from a15_founder import Experiment, check, parse, table
from a15_founder_native import digest, read
from b25_packet_exposure import exposure
from b25_packet_native import EMPTY, Native, bits, exhaustive
from t18_policy import packets, price
from t19_replan import literal_tree
from t20_menu import encode
from t21_menu import uncode
from t22_audit import physical
from t24_live import CASES, frames
from t24_predict import contexts, triples

HERE = Path(__file__).resolve().parent
SUBSETS = HERE.parents[1] / "publication/A24-B24/t24-subsets.tsv"
PAST = Path("larch3-A24-B24.zSsgzIxi/temporal")
STUDY = "b25-packet-"


def candidates(e, history, menu, chosen):
    """Offer generation is independent of post-opening donors and scores."""
    existing = set(e.tips) | {m for m, _ in menu}
    offers = {chosen: "chosen"}
    units = defaultdict(set)
    for i, t in enumerate(history):
        for p, m in packets(literal_tree(t), menu, existing):
            if len(p) == 4:
                offers.setdefault(p, "whole")
            elif len(p) < 4:
                units[p, m].add(i)
    for k in (1, 2):
        pairs = {a | b for (a, m), x in units.items() if len(a) == k
                 for (b, n), y in units.items()
                 if len(b) == 4-k and not m & n and len(x | y) >= 2}
        order = sorted(pairs - offers.keys(), key=lambda p: sha256(encode(p).encode()).digest())
        for p in order[:8]:
            offers[p] = f"{k}+{4-k}"
    check(all(len(p) == 4 and not p & menu for p in offers), "bad rights")
    return offers


def nni(e, t, menu):
    """Predict the next menu from the best improving NNI neighbors."""
    charge = Counter()
    _, exterior = contexts(e, t, charge)
    score = e.score(t)
    moves = []
    for p, c, s in triples(t):
        f, w = exterior(p.mask)
        for x, y in ((c.left, c.right), (c.right, c.left)):
            a, d = e.fitch.join(x.profile, s.profile)
            b, h = e.fitch.join(y.profile, f)
            _, z = e.fitch.join(a, b)
            charge["joins"] += 3
            gain = score - (w+x.cost+y.cost+s.cost+d+h+z)
            if gain > 0:
                moves.append((gain, (x.mask, s.mask)))
    additions = {}
    seen = set()
    for gain, action in sorted(moves, key=lambda a: -a[0]):
        u = e.move(t, action)
        check(e.score(u) == score-gain, "wrong NNI")
        if u.key not in seen:
            seen.add(u.key)
            additions[len(seen)] = literal_tree(u) - menu
            if len(seen) == 2:
                break
    return (additions.get(1, EMPTY), additions.get(2, EMPTY), len(moves),
            charge["joins"], charge["scans"])


def frozen(native, ref, menu, chosen, case, i):
    tasks = {"tagged": (menu, chosen, 16)}
    for mask in range(16):
        extra = {v for j, v in enumerate(sorted(chosen)) if mask >> j & 1}
        tasks[mask] = (menu | extra, EMPTY, 1)
    results = native.batch(tasks)
    full = results.pop("tagged")
    counts = []
    for j, rec in results.items():
        p, n, pairs = price(native.e, tasks[j][0])
        row = ref[case, i, j]
        check((p, n, pairs) == tuple(int(row[x]) for x in ("price", "count", "pairs"))
              == (rec.price, rec.count, rec.pairs), "archived subset mismatch")
        check(p == full.price and rec.answers == (n,) and n == full.answers[j],
              "fixed-price query mismatch")
        counts.append(n)
    for bit in (1, 2, 4, 8):
        for j in range(16):
            if j & bit:
                counts[j] -= counts[j ^ bit]
    check({j: n for j, n in enumerate(counts) if n} == full.bins, "inverse mismatch")
    return [case, i, full.price, full.coefficients, len(full.bins),
            Fraction(counts[-1], full.count-counts[0]), full.pairs,
            sum(r.pairs for r in results.values()), full.build, full.sparse, full.queries,
            full.work, sum(r.work for r in results.values()),
            full.peak, max(r.peak for r in results.values())], full


def intersection(menu, a, b, both, first, second, common):
    for sub, rec in ((a, first), (b, second), (a & b, common)):
        check(both.price <= rec.price and both.project(a | b, sub) ==
              (rec.bins if both.price == rec.price else {}), "wrong pooled projection")
    # Actual overlapping trees, not a histogram similarity. With distinct
    # individual scores (or a worse common menu) no shared winner exists.
    overlap = common.count if first.price == second.price == common.price else 0
    left = first.count if first.price == both.price else 0
    right = second.count if second.price == both.price else 0
    cross = both.count - left - right + (common.count if common.price == both.price else 0)
    check(cross >= 0 and both.bins.get(0, 0) <= both.count - cross, "negative cooperation")
    return [len(a & b), len((a & b)-menu), first.price, second.price, common.price, both.price,
            first.count, second.count, overlap, both.count, cross, both.pairs, both.work]


def vector(result):
    n = result.bins.get(0)
    return (tuple(Fraction(result.bins.get(k, 0), n) for k in range(16)) if n else None)


def evaluate(stats, phase, case, cohort, h, start, future, predicted):
    base, target = vector(start), vector(future)
    for method, guess in (("empty", (1,)+(0,)*15), ("persist", base), ("nni", vector(predicted))):
        for group in (case, "all"):
            c = stats[group, phase, cohort, h, method]
            c.update(trials=1, strict_start=int(base is None), strict_end=int(target is None),
                     strict_guess=int(guess is None), layer_match=int((target is None) == (guess is None)))
            if target is None or base is None or guess is None:
                continue
            changed, called = target != base, guess != base
            c.update(neutral=1, changed=int(changed), exact=int(target == guess),
                     exact_change=int(changed and guess == target), detected=int(changed and called),
                     false_alarm=int(not changed and called), missed=int(changed and not called))
            c["L1"] += sum(abs(u-v) for u, v in zip(guess, target, strict=True))
            c["volume"] += abs(sum(guess)-sum(target))


def replay(native, past, case, ref, ledger, stats):
    e = native.e
    folder = past / case
    records = {r["key"]: r for r in read(folder/"witnesses.tsv")}
    runs = [r for r in read(folder/"runs.tsv") if r["method"] == "once"]
    tokens = {int(r["wave"]): uncode(r["bought"]) for r in read(folder/"events.tsv")
              if r["method"] == "once"}
    (row,) = [r for r in read(folder/"bundles.tsv") if r["rights"] != "-"]
    chosen, k = uncode(row["rights"]), int(row["wave"])
    menu, _, history = frames(e, past, case)
    trajectory = {}
    stop = len(runs)-1
    for i, runrow in enumerate(runs):
        if i:
            menu |= physical(e, records[runrow["donor"]])
        menu |= tokens[i]
        check(i == int(runrow["wave"]) and len(menu) == int(runrow["rules"]), "T24 menu drift")
        if i < k:
            continue
        if i == k:
            offers = candidates(e, history, menu, chosen)
            for j, (p, label) in enumerate(offers.items()):
                ledger["offers"].append([case, j, label, encode(p)])
        if i <= k+1:
            control, tagged = frozen(native, ref, menu, chosen, case, i)
            ledger["control"].append(control)
        t = e.read(parse(records[runrow["key"]]["clades"]))
        check(literal_tree(t) <= menu and e.score(t) == int(runrow["price"]), "wrong start")
        first, second, moves, joins, scans = nni(e, t, menu)
        jobs = {}
        # Reuse an identical NNI forecast within this wave.
        views = (menu, menu | first, menu | first | second)
        for view in dict.fromkeys(views):
            for j, p in enumerate(offers):
                jobs[views.index(view), j] = view, p
        for j, p in enumerate(offers):
            if j and i in (k, stop):
                jobs["union", j] = menu, p | chosen
                jobs["common", j] = menu, p & chosen
        ordered = tuple(offers)
        for j in range(0, len(ordered), 8):
            part = ordered[j:j+8]
            jobs["pool", j] = menu, EMPTY.union(*part), 0, part
        recs = native.batch(jobs)
        raw = [recs[0, j] for j in range(len(ordered))]
        predictions = [[recs[views.index(view), j] for j in range(len(ordered))] for view in views]
        trajectory[i] = predictions
        if i <= k+1:
            check((tagged.price, tagged.bins) == (raw[0].price, raw[0].bins), "control changed")
        for j, p in enumerate(ordered):
            z = raw[j]
            check(z.price <= int(runrow["price"]) and z.bins.get(0, 0) ==
                  (int(runrow["count"]) if z.price == int(runrow["price"]) else 0),
                  "baseline ownership")
            if z.price != int(runrow["price"]):
                check(price(e, menu | p) == (z.price, z.count, z.pairs), "strict optimum")
            # Full offers grow monotonically. Distinct best prices imply
            # disjoint named winner languages even when ratios agree.
            old = trajectory[i-1][0][j] if i > k else None
            check(not old or old.price >= z.price, "lost old language")
            overlap = old.count if old and old.price == z.price else 0
            check(overlap <= z.count, "lost old winners")
            ledger["history"].append([case, j, i, len(p-menu), runrow["price"], z.price,
                                      z.count, overlap, z.coefficients, predictions[1][j].price,
                                      predictions[1][j].coefficients, predictions[2][j].price,
                                      predictions[2][j].coefficients])
            if j and i in (k, stop):
                joint = intersection(menu, chosen, p, recs["union", j], raw[0], z, recs["common", j])
                ledger["cross"].append([case, j, i, "open" if i == k else "stop", *joint])
        # Exact multi-offer dispatch. A cheaper pooled grammar needs
        # individual repricing for the members that lost all winners.
        for j in range(0, len(ordered), 8):
            pool = recs["pool", j]
            part = ordered[j:j+8]
            all_keys = EMPTY.union(*part)
            fallback = []
            for p, z, projected in zip(part, raw[j:j+8], pool.projections, strict=True):
                check(pool.price <= z.price and projected == pool.project(all_keys, p) ==
                      (z.bins if pool.price == z.price else {}), "batch projection failed")
                if not projected:
                    fallback.append(z)
            ledger["pool"].append([case, i, j, len(part), len(all_keys-menu), len(pool.bins),
                                   len(fallback), pool.pairs + sum(z.pairs for z in fallback),
                                   sum(z.pairs for z in raw[j:j+8]),
                                   pool.work + sum(z.work for z in fallback),
                                   sum(z.work for z in raw[j:j+8]), pool.peak,
                                   max(z.peak for z in raw[j:j+8])])
        ledger["meter"].append([case, i, moves, joins, scans, len(first), len(second),
                                len(recs), sum(z.pairs for z in recs.values()),
                                sum(z.work for z in recs.values()), max(z.peak for z in recs.values())])
        ledger["time"].append([case, i, sum(z.elapsed for z in recs.values())])
    for i, starts in trajectory.items():
        for h in (1, 2):
            if i+h > stop:
                continue
            for j, z in enumerate(starts[0]):
                for phase in (("opening", "rolling") if i == k else ("rolling",)):
                    evaluate(stats, phase, case, "unselected" if j else "chosen", h, z,
                             trajectory[i+h][0][j], starts[h][j])
    print(case, len(offers), "offers", len(trajectory), "waves", flush=True)

def transfer(native, folder, group, ledger, stats):
    """Fixed background prices on real T25 paths, preserving later grants."""
    from t25_paths import paths
    e = native.e
    _, methods = paths(e, folder, group)
    for method in ("combined", "no-clock", "no-local", "now"):
        path = methods[method]
        tasks, events = {}, {}
        for i, frame in enumerate(path):
            for kind in (("open",) if not i else ("local", "planned", "packet")):
                rights = frame.bought if not i else uncode(frame.event[kind])
                if not rights:
                    continue
                check(not rights & frame.before, "already available rights")
                events[kind, i] = rights
                for delay, j in (("start", i), ("grant", i+1), ("one", i+1), ("two", i+2),
                                 ("stop", len(path)-1)):
                    if j >= len(path):
                        continue
                    f = path[j]
                    observed = f.before if delay == "grant" else f.menu
                    base = observed - (rights-f.free)
                    tasks[kind, i, delay] = base, rights
                    if base & rights:
                        # Same full grammar, now track usage independently
                        # of the party who supplies each split.
                        tasks[kind, i, delay, "usage"] = base-rights, rights
        results = native.batch(tasks)
        for (kind, i), rights in events.items():
            first = results[kind, i, "start"]
            for delay in ("start", "grant", "one", "two", "stop"):
                j = {"start": i, "grant": i+1, "one": i+1, "two": i+2, "stop": len(path)-1}[delay]
                if j >= len(path):
                    continue
                key = kind, i, delay
                base, _ = tasks[key]
                z = results[key]
                use = results.get((*key, "usage"), z)
                supplied = bits(sorted(rights), base)
                collapsed = Counter()
                for mask, n in use.bins.items():
                    collapsed[mask & ~supplied] += n
                check(use.price == z.price and collapsed == z.bins, "lost supplied permission")
                f = path[j]
                active = rights <= (f.before if delay == "grant" else f.menu)
                p, n, _ = price(e, base)
                check(z.price <= p and z.bins.get(0, 0) == (n if z.price == p else 0),
                      "wrong T25 base")
                check(price(e, base | rights) == (z.price, z.count, z.pairs), "wrong T25 full")
                if base | rights == f.menu:
                    check((z.price, z.count) == (int(f.row["price"]), int(f.row["count"])),
                          "wrong T25 purchase")
                check(first.price >= z.price and tasks[kind, i, "start"][0] <= base,
                      "non-monotone background")
                overlap = first.count if first.price == z.price else 0
                check(overlap <= z.count, "missing T25 retained tree")
                def persist(rec):
                    return (first.bins.keys() == rec.bins.keys() and
                            all(v*rec.count == rec.bins[k]*first.count for k, v in first.bins.items()))
                same = persist(z)
                usage_work = use.work if supplied else 0
                full = (1 << len(rights))-1
                ledger["transfer"].append([group, method, kind, i, j, delay, len(rights),
                                           len(rights-base), int(active), p, n, z.price,
                                           z.count, z.coefficients, overlap, int(same), z.work,
                                           supplied, use.coefficients, int(persist(use)), usage_work])
                c = stats[method, kind, delay]
                c.update(events=1, active=int(active), strict=int(z.price < p),
                         larger=int(z.price == p and z.count > n),
                         all_required=int(full in z.bins), shared=int(bool(overlap)), same=int(same),
                         same_disjoint=int(same and not overlap), free=int(bool(supplied)),
                         used=int(any(use.bins)), all_used=int(full in use.bins),
                         same_usage=int(persist(use)), masked=int(any(use.bins) and not any(z.bins)),
                         work=z.work, usage_work=usage_work)
                if kind in ("planned", "packet") and z.price == p and z.count > n:
                    c["indivisible"] += int(z.bins.get(full, 0) == z.count-n)
        print("T25", group, method, len(events), "purchases or plans", flush=True)


COLUMNS = {
    "control": ("case wave price coefficients support fourth_share pairs pairs16 build sparse "
                "query work work16 peak peak16"),
    "offers": "case offer source splits",
    "history": ("case offer wave missing baseline price winners overlap bins first_price "
                "first_bins second_price second_bins"),
    "cross": ("case offer wave stage common missing selected other shared_score price left "
              "right overlap pooled cooperative pairs work"),
    "pool": ("case wave start offers rights support fallback pooled_pairs direct_pairs "
             "pooled_work direct_work pooled_peak direct_peak"),
    "meter": "case wave improving joins scans first second charts pairs work peak",
    "time": "case wave elapsed_ns",
    "transfer": ("group method event start wave delay rights missing active baseline base price "
                 "count bins overlap same work supplied usage same_usage usage_work"),
    "literal": "tips sites menu rights feasible price count bins work",
}
FORECAST = ("trials strict_start strict_end strict_guess layer_match neutral changed exact "
            "exact_change detected false_alarm missed L1 volume")
TRANSFER = ("events active strict larger all_required indivisible shared same same_disjoint free "
            "used all_used same_usage masked work usage_work")


def aggregate(mapping, fields, include=lambda key: True):
    return [[*key, *(c[f] for f in fields.split())]
            for key, c in sorted(mapping.items()) if include(key)]


def report(out, publish, ledger, stats, live):
    out.mkdir(parents=True, exist_ok=True)
    publish.mkdir(parents=True, exist_ok=True)
    for name, rows in ledger.items():
        table(out/(name+".tsv"), COLUMNS[name], rows)
    heading = "case sample cohort horizon method " + FORECAST
    table(out/"forecast.tsv", heading, aggregate(stats, FORECAST))
    def emit(name, header, rows):
        table(publish/(STUDY+name+".tsv"), header, rows)
    emit("frozen", COLUMNS["control"], ledger["control"])
    emit("forecast", heading, aggregate(stats, FORECAST, lambda k: k[0] == "all"))
    exposure(out, publish/(STUDY+"exposure.tsv"))
    if live:
        emit("transfer", "method event delay " + TRANSFER, aggregate(live, TRANSFER))
    pooled, crossed = defaultdict(Counter), defaultdict(Counter)
    for case, _, _, n, rights, bins, fb, pairs, other, work, direct, peak, single in ledger["pool"]:
        for key in ((case,), ("all",)):
            c = pooled[key]
            c.update(batches=1, offers=n, fallback=fb, pooled_pairs=pairs, direct_pairs=other,
                     pooled_work=work, direct_work=direct, checks=bins*n)
            c["peak"] = max(c["peak"], peak)
            c["single"] = max(c["single"], single)
            c["max_rights"] = max(c["max_rights"], rights)
            c["max_bins"] = max(c["max_bins"], bins)
    fields = ("batches offers fallback pooled_pairs direct_pairs pooled_work direct_work "
              "checks peak single max_rights max_bins")
    emit("pools", "case "+fields, aggregate(pooled, fields))
    for row in ledger["cross"]:
        case, _, _, stage, common, _, a, b, _, p, _, _, overlap, _, cross, _, _ = row
        for key in ((case, stage), ("all", stage)):
            crossed[key].update(comparisons=1, shared_right=int(bool(common)),
                                shared_winner=int(bool(overlap)), crossed=int(bool(cross)),
                                both=int(bool(common and cross)), cheaper=int(p < min(a, b)))
    fields = "comparisons shared_right shared_winner crossed both cheaper"
    emit("overlaps", "case stage "+fields, aggregate(crossed, fields))


def inputs(data, out, publish, live):
    a13 = Path("larch3-A13-B13.Qmik1IPg/run/broad/target-d10")
    frozen = [a13/f for f in ("RESULT.json", "disjoint.json", "hierarchy.tsv", "visits.tsv",
                              "trials.tsv", "boxes.tsv")]
    frozen.append(Path("larch3-A4-B4.VoyOAP9S/run/search/warm/original/search/source.pb"))
    frozen.append(PAST/"lineages.tsv")
    frozen.extend(PAST/name/f for name in CASES for f in ("witnesses.tsv", "runs.tsv",
                                                         "bundles.tsv", "events.tsv"))
    yield "data", data, frozen
    yield "source", HERE, [Path("b25_packet_protocol.txt"), Path("../../publication/A24-B24")/SUBSETS.name]
    if live:
        rests = [Path(f"live-{i}")/f for i in range(10)
                 for f in ("runs.tsv", "events.tsv", "witnesses.tsv")]
        installs = [Path(f"install-{i}")/f for i in range(10) for f in ("donors.tsv", "offers.tsv")]
        yield "live", live, [Path("lineages.tsv"), Path("choices.tsv"), *installs, *rests]
        yield "source", HERE, [Path("b25_packet_t25.txt")]
    yield "detail", out, [Path(f+".tsv") for f in (*COLUMNS, "forecast")
                          if f != "time" and (f != "transfer" or live)]
    yield "published", publish, [Path(STUDY+f+".tsv") for f in
                                 ("frozen", "forecast", "exposure", "pools", "overlaps", "transfer")
                                 if f != "transfer" or live]


def retired(records, live):
    """Partition outstanding seats and retain exactly the union used by winners."""
    events = defaultdict(list)
    for r in records:
        if r["delay"] == "stop" and r["event"] != "planned":
            events[int(r["group"]), r["method"]].append(r)
    totals = defaultdict(Counter)
    for (group, method), rows in sorted(events.items()):
        root = live/f"live-{group}"
        path = [r for r in read(root/"events.tsv") if r["method"] == method]
        stop = [r for r in read(root/"runs.tsv") if r["method"] == method][-1]
        held = EMPTY
        for r in path:
            held = (held-uncode(r["released"])) | uncode(r["bought"])
        accounted, used = set(), set()
        for r in rows:
            event = path[int(r["start"])]
            rights = uncode(event["bought" if r["event"] == "open" else r["event"]])
            order = sorted(rights)
            check(not accounted & rights and bits(order, rights-held) == int(r["supplied"])
                  and r["price"] == stop["price"] and r["count"] == stop["count"],
                  "overlap, grant or price mismatch at stop")
            accounted.update(rights)
            for entry in r["bins"].split(","):
                mask = int(entry.split("=")[0])
                used.update(v for i, v in enumerate(order) if mask >> i & 1)
        check(used <= held <= accounted and len(held) == int(stop["pending"]), "lost seats")
        totals[method].update(held=len(held), needed=len(used))
    for method, c in totals.items():
        print(method, c["needed"], "of", c["held"], "held splits used by a terminal winner")


def audit(out, publish, live):
    """Recheck the sparse identities and named intersections from disk."""
    def unpack(record):
        pairs = [tuple(map(int, x.split("="))) for x in record.split(",")]
        check(len(dict(pairs)) == len(pairs) and min(n for _, n in pairs) > 0, "bad sparse bins")
        return dict(pairs)

    ref = {(r["case"], int(r["wave"]), int(r["mask"])): int(r["count"]) for r in read(SUBSETS)}
    frozen_rows = read(publish/(STUDY+"frozen.tsv"))
    check(len(frozen_rows) == 20 and len(ref) == 320, "incomplete T24 panel")
    previous = {}
    strict = pairs = 0
    for r in frozen_rows:
        key = r["case"]
        z = unpack(r["coefficients"])
        normalized = {j: Fraction(v, z[0]) for j, v in z.items()}
        check(normalized == previous.setdefault(key, normalized), "changed selected coefficients")
        counts = [sum(n for j, n in z.items() if not j & ~a) for a in range(16)]
        for a, n in enumerate(counts):
            check(n == ref.pop((key, int(r["wave"]), a)), "unreproducible T24 subset")
            for b in range(a):
                # F(A intersection B) counts precisely the winners of both.
                excess = counts[a | b]+counts[a & b]-counts[a]-counts[b]
                check(0 <= excess == sum(v for j, v in z.items()
                                          if not j & ~(a | b) and j & ~a and j & ~b),
                      "inconsistent permission intersection")
                strict += int(excess > 0)
                pairs += 1
    check(not ref and len(previous) == 10, "missing T24 group")
    history = read(out/"history.tsv")
    plans = {(r["case"], r["offer"]) for r in read(out/"offers.tsv")}
    previous = {}
    for r in history:
        key = r["case"], r["offer"]
        z = unpack(r["bins"])
        p, n = int(r["price"]), int(r["winners"])
        q, m = previous.get(key, (p, 0))
        check(key in plans and p <= q and n == sum(z.values()) and
              int(r["overlap"]) == (m if p == q else 0), "incorrect temporal intersection")
        previous[key] = p, n
    check(previous.keys() == plans and len(history) ==
          sum(int(r["offers"]) for r in read(out/"pool.tsv")), "missing pooled member")
    cross = read(out/"cross.tsv")
    check(len(cross) == 2*(len(plans)-10), "missing paired offer")
    for r in cross:
        p, a, b = (int(r[k]) for k in ("price", "selected", "other"))
        represented = (int(r["left"]) if a == p else 0) + (int(r["right"]) if b == p else 0)
        if a == b == p:
            represented -= int(r["overlap"])
        check(0 <= int(r["cooperative"]) == int(r["pooled"])-represented,
              "wrong pooled union")
    if live:
        starts = {}
        records = read(out/"transfer.tsv")
        for r in records:
            key = tuple(r[k] for k in ("group", "method", "event", "start"))
            z = unpack(r["bins"])
            p, n = int(r["price"]), int(r["count"])
            q, m, base = starts.setdefault(key, (p, n, z))
            same = base.keys() == z.keys() and all(v*n == z[k]*m for k, v in base.items())
            usage = unpack(r["usage"])
            supplied = int(r["supplied"])
            collapsed = Counter()
            for mask, count in usage.items():
                collapsed[mask & ~supplied] += count
            same_usage = (base.keys() == usage.keys() and
                          all(v*n == usage[k]*m for k, v in base.items()))
            check(sum(z.values()) == n and q >= p and int(r["overlap"]) == (m if q == p else 0)
                  and same == bool(int(r["same"])) and collapsed == z and
                  same_usage == bool(int(r["same_usage"])), "wrong T25 projection")
        check(len({key[:2] for key in starts}) == 40, "missing fresh path")
        retired(records, live)
    print("B25", len(history), "historical menus,", pairs, "subset pairs,",
          strict, "positive joint gains,", len(cross), "paired offers")


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("tool", type=Path)
    parser.add_argument("data", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("publish", type=Path)
    parser.add_argument("--t25", type=Path)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    check(digest(HERE/"b25_packet_protocol.txt") ==
          "7d908135bc27a54499b617017ce1e1277ecbaa33a655509a97a24790a1120ee1", "T24 lock")
    if args.t25:
        check(digest(HERE/"b25_packet_t25.txt") ==
              "387cc8786def2ea9704fe4cb18cfa39c0a83c1ec17a345317096715e13f49fb5", "T25 lock")
    if not args.check:
        run([args.tool], check=True)
        ledger, stats, live = defaultdict(list), defaultdict(Counter), defaultdict(Counter)
        ledger["literal"] = exhaustive(args.tool)
        native = Native(args.tool, Experiment(args.data))
        ref = {(r["case"], int(r["wave"]), int(r["mask"])): r for r in read(SUBSETS)}
        check(len(ref) == 320, "historical panel changed")
        for case in CASES:
            replay(native, args.data/PAST, case, ref, ledger, stats)
        if args.t25:
            for i in range(10):
                transfer(native, args.t25, i, ledger, live)
        report(args.out, args.publish, ledger, stats, live)
    audit(args.out, args.publish, args.t25)
    seals = "".join(f"{digest(folder/path)}  {kind}/{path}\n"
                    for kind, folder, files in inputs(args.data, args.out, args.publish, args.t25)
                    for path in files)
    marker = args.out/"packets.sha256"
    if args.check:
        check(marker.read_text() == seals, "changed B25 input or output table")
    else:
        marker.write_text(seals)
    print("B25 packet records", digest(marker))


if __name__ == "__main__":
    main()
