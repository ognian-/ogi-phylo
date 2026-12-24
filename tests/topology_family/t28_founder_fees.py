"""Recompute the admission offers and the two distinct T28 cost ledgers."""

from collections import Counter
from fractions import Fraction

from a15_founder import check, parse, table
from a15_founder_native import read
from t18_founder_addresses import Shape, decode, encode
from t25_install import A18, dictionary
from t28_founders import GROUPS, POLICY, SEEDS, T27

OFFERS = ("cohort seed group donor construction lineage source action scanned m d x moved destination "
          "joins quote gain installed immediate price key")
BILL = ("seed group reward policy threshold first_index offered first_read reject_first second_read "
        "reject_second admitted joins quotes reads gain net oracle regret")
TOTAL = ("reward policy offered first_read reject_first second_read reject_second admitted joins "
         "quotes reads gain net oracle regret above_frozen wins ties losses")
NATIVE = ("reward policy first_score next_score next_vs_native_wins ties losses direct_work "
          "tbr profile scan_screen quote_screen")


def ranking(root):
    """Check that the A18 dictionary is exactly the aggregated ordered event ledger."""
    history = Counter()
    for r in read(root/A18/"training.tsv"):
        history[decode(r)] += int(r["gain"])
    expected = sorted((-history[a], i, a) for i, a in enumerate(sorted(history)))
    check(expected == dictionary(root), "A18 dictionary or historical tie order")
    return expected


def observation(e, row, rank):
    """Derive both observations as original proper-clade ancestor counts."""
    clades = parse(row["clades"])
    tree = Shape(e, clades)
    for scan, (_, idx, action) in enumerate(rank, 1):
        if tree.legal(action):
            def bound(m):
                if not m or m not in tree.all:
                    return 0
                return sum(m != parent and m & parent == m for parent in clades)
            return idx, scan, action, [bound(m) for m in action[:2]]
    return -1, len(rank), (0, 0, 0), [0, 0]


def verify_training(root, e, rank):
    """Rebuild the deployment constants only from T27 and the A18 ordering."""
    data = []
    for g in range(GROUPS):
        path = root/T27/"temporal"/f"prefix-{g}"
        seq = [r for r in read(path/"native.tsv") if r["step"] == "0"]
        for r, a in zip(seq, read(path/"actions.tsv"), strict=True):
            idx, _, _, low = observation(e, r, rank)
            check(r["seed"] == a["seed"] and idx == int(a["id"]) >= 0, "training action")
            gain = int(r["score"]) - int(a["score"])
            data.append((gain, int(a["joins"])+1, low))
    check(len(data) == 40, "training size")
    for reward, h, k, free in POLICY:
        full = sum(g*reward-c for g,c,_ in data)
        def val(cut, first):
            return sum((g*reward-c)*int(max(low) <= cut)-1-int(low[first] <= cut)
                       for g,c,low in data)
        optimum = max((val(c,i), c, i) for c in range(97) for i in (0, 1))
        check((h,k) == optimum[1:] and free == int(full > 0), "unfrozen threshold or free decision")


def offers(src, pledge, a, e, rank):
    """Audit the prospective decisions without using the observed gain or work."""
    idx, scan, action, low = observation(e, src, rank)
    check(int(a["id"]) == idx and int(a["scanned"]) == scan, "first legal action")
    check(int(a["fee"]) == (int(a["joins"])+int(idx >= 0))*len(e.columns)
          + scan*((e.n+63)//64), "native screen")
    for lock, (reward,h,k,free) in zip(pledge, POLICY, strict=True):
        first = int(idx >= 0)
        second = first * int(low[k] <= h)
        both = first * int(max(low) <= h)
        expected = [src["seed"], src["group"], src["donor"], src["key"], idx, scan,
                    *encode(action), *low, reward, h, k, first*free, first, second, second, both]
        check(list(lock.values()) == list(map(str, expected)), "admission changed after measurement")
    gain = int(src["score"]) - int(a["score"])
    check(gain == int(a["chosen"])*int(a["gain"]) and gain >= 0, "installed quote gain")
    check(max(low) <= int(a["joins"]), "invalid depth bound")
    # Post hoc structural control, outside the two charged observations.
    # For an original destination and no reroot, suppressing the cut parent
    # saves the one join made at the graft. Rebuild the ancestor union once.
    m,d,x = action
    path = parse(src["clades"]) | {e.full}
    if d and not x and (d.bit_count() == 1 or d in path):
        parents = [{p for p in path if p != t and p & t == t} for t in (m,d)]
        check(len(parents[0] | parents[1]) == int(a["joins"]), "regraft path accounting")
    return ["T28", src["seed"], src["group"], src["donor"], "de-novo", src["seed"]+"-de-novo",
            src["key"], idx, scan, *encode(action), *low, a["joins"], int(idx >= 0), a["gain"],
            a["chosen"], gain, a["score"], a["key"]]


def named(header, rows):
    return [dict(zip(header.split(), r, strict=True)) for r in rows]


def fallback(e, data, dest):
    """Retrospective only. On rejection pay for both native calls instead of abstaining."""
    rows = []
    for h in range(97):
        counts = Counter()
        for a, locks, _, step, end, nxt in data:
            admit = a["quote"] and a["destination"] <= h
            counts["scans"] += a["scanned"]*((e.n+63)//64)
            counts["reads"] += a["quote"]
            if admit:
                counts["admitted"] += 1
                counts["quotes"] += (int(a["joins"])+1)*len(e.columns)
                counts["tbr"] += int(step["tbr"])+int(end["tbr"])-int(nxt["tbr"])
                counts["profile"] += int(step["work"])+int(end["work"])-int(nxt["profile"])
                counts["first"] += a["key"] != step["key"]
                counts["next"] += nxt["key"] != end["key"]
                counts["gap"] += int(nxt["after"])-int(end["score"])
            for reward, cut, k, _ in POLICY:
                if cut == h:
                    check(k == 1 and int(locks[reward]["one"]) == admit, "gate differs from lock")
        rows.append([h, *(counts[k] for k in ("reads","admitted","first","next","gap","tbr",
                                               "profile","scans","quotes"))])
    table(dest/"t28-founder-fallback.tsv",
          "threshold reads admitted first_key_changes next_key_changes next_score_gap "
          "saved_tbr saved_profile scan_screen quote_screen", rows)


def fees(e, data, dest):
    """Point rewards are independent of native profile, screen, chart and TBR work."""
    check([int(d[0]["seed"]) for d in data] == list(SEEDS), "missing or reordered source")
    actions = [d[0] for d in data]
    costs = [int(a["joins"])+a["quote"] for a in actions]
    gains = [a["immediate"] for a in actions]
    offered = sum(a["quote"] for a in actions)
    def ceiling(r):
        margins = [r*g-c for g,c in zip(gains,costs,strict=True)]
        full = sum(margins)
        oracle = sum(max(0,x) for x in margins)
        value = oracle-max(0,full)
        return [r, full, max(0,full), oracle, value, Fraction(value, offered) if offered else 0]
    # Below this crossover the best fixed choice abstains. Above it the
    # advantage is sum(max(0,c-r*g)). These functions are monotone in
    # opposite directions for arbitrary nonnegative gains, including zero.
    pivot = Fraction(sum(costs), sum(gains)) if sum(gains) else 0
    check(all(ceiling(r)[4] <= ceiling(pivot)[4] for r in (0,6,10,12)), "information envelope")
    table(dest/"t28-founder-value.tsv", "reward full fixed oracle value break_even_read",
          [ceiling(r) for r in (6,10,12,pivot)])
    # Retrospective only. Any two-read admission must pay the second read
    # on every admitted row, even if an oracle tells it which ones to try.
    knots = {Fraction(0), pivot}
    for gain, cost in zip(gains, costs, strict=True):
        if gain:
            knots.update((Fraction(cost, gain), Fraction(cost+1, gain)))
    envelope = []
    for r in sorted(knots):
        _, _, fixed, _, value, _ = ceiling(r)
        two = sum(max(0, r*g-c-1) for g,c in zip(gains, costs, strict=True))
        envelope.append([r, fixed, value, value-offered, two-fixed-offered])
    table(dest/"t28-founder-envelope.tsv", "reward fixed value one_upper two_upper", envelope)

    records, totals, groups, native = [], [], [], []
    for reward, h, k, free_policy in POLICY:
        policies = ("skip", "all", "free", "one", "two")
        by_group = {m:Counter() for m in policies}
        sums = {}
        for mode in (*policies, "native"):
            scores = Counter()
            current = []
            for a, locks, start, step, end, next_tree in data:
                l = locks[reward]
                supported = a["quote"]
                yes = {"skip":0, "all":supported, "native":0}.get(mode)
                if yes is None:
                    yes = int(l[mode])
                first = int(l["first"]) if mode in ("one", "two") else 0
                second = int(l["second"]) if mode == "two" else 0
                joins = int(a["joins"]) * yes
                gain = a["immediate"] * yes
                margin = reward*a["immediate"] - supported - int(a["joins"])
                oracle = max(0, margin)
                net = reward*gain - joins - yes - first - second
                if mode != "native":
                    current.append([a["seed"], a["group"], reward, mode, h if first else "-",
                                    k if first else "-", supported, first, first*(1-int(l["one"])),
                                    second, second*(1-yes), yes, joins, yes, first+second, gain,
                                    net, oracle, oracle-net])
                    by_group[mode][int(a["group"])] += net
                scores["direct"] += int(start["work"])
                if mode == "native":
                    before, after = int(step["score"]), int(end["score"])
                    scores["profile"] += int(step["work"])+int(end["work"])
                    scores["tbr"] += int(step["tbr"])+int(end["tbr"])
                else:
                    before = int(start["score"])-gain
                    after = int(next_tree["after"]) if yes else int(step["score"])
                    scores["profile"] += int(next_tree["profile"]) if yes else int(step["work"])
                    scores["tbr"] += int(next_tree["tbr"]) if yes else int(step["tbr"])
                    if mode != "skip" and (mode != "free" or free_policy):
                        scores["scan"] += a["scanned"]*((e.n+63)//64)
                    scores["quote"] += (joins+yes)*len(e.columns)
                scores["first"] += before
                scores["next"] += after
                gap = int(end["score"]) - after
                scores[(gap > 0)-(gap < 0)] += 1
            native.append([reward, mode, *(scores[j] for j in
                           ("first","next",1,0,-1,"direct","tbr","profile","scan","quote"))])
            if mode != "native":
                records += current
                sums[mode] = [sum(v) for v in list(zip(*current, strict=True))[6:]]
        for g in range(GROUPS):
            groups.append([reward,g,*(by_group[m][g] for m in policies)])
        for m in policies:
            diffs = [by_group[m][g]-by_group["free"][g] for g in range(GROUPS)]
            signs = Counter((x > 0)-(x < 0) for x in diffs)
            totals.append([reward,m,*sums[m],sum(diffs),signs[1],signs[0],signs[-1]])
            check(sum(diffs) == sums[m][-3]-sums["free"][-3], "group reconciliation")
        check(sums["all"][-3] == ceiling(reward)[1] and sums["all"][-2] == ceiling(reward)[3],
              "clairvoyant reconciliation")
    for name, header, rows in (("fees", BILL, records), ("summary", TOTAL, totals),
                                ("groups", "reward group skip all free one two", groups),
                                ("native", NATIVE, native)):
        check(all(len(x) == len(header.split()) for x in rows), "malformed " + name)
        table(dest/f"t28-founder-{name}.tsv", header, rows)
