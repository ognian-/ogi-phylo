"""Price precommitted T29 choices and compare literal trees at both checkpoints."""

from collections import Counter
from types import SimpleNamespace

from a15_founder import check, parse, proper, tags
from a15_founder_native import read
from t25_audit import same
from t28_founder_fees import observation
from t29_founders import CUTOFF, GATE, START, gate as decision, prefix


FLAG = ("seed group donor source action destination cutoff route first_key first_native_key second_key "
        "second_native_key")
FIELDS = ("reads admitted joins gain net6 net10 net12 first_price second_price first_same second_same "
          "both_same first_gap second_gap direct tbr profile scan_screen quote_screen "
          "saved_tbr saved_profile saved_after_screen")
COMPARISON = FLAG + " " + FIELDS
SUMMARY = "group policy founders " + FIELDS
PAIR = ("group same_bank gated_states native_states matching_states identical_path "
        "first_difference gated_stall native_stall saved_tbr saved_profile added_screen")
POLICIES = ("native", "all", "cutoff")
PRICES = (6, 10, 12)


def pledge(e, r, rank):
    """Count proper ancestors on the unmodified source, independent of depth()."""
    idx, scanned, _, (_, level) = observation(e, r, rank)
    check(CUTOFF == 14, "unfrozen cutoff")
    return [r["seed"], r["group"], r["donor"], r["key"], idx, scanned, level,
            int(idx >= 0), 14, int(idx >= 0 and level <= 14)]


def compare(first, other):
    named = parse(first["clades"]) == parse(other["clades"])
    check(named == (first["key"] == other["key"]), "digest or named clade drift")
    return int(named)


def controls():
    """Include both sides of the threshold even if the cohort lacks a boundary case."""
    e = SimpleNamespace(n=18, full=(1 << 18)-1, tips={1 << i:None for i in range(18)})
    src = dict(seed="1", group="0", donor="0", key="test",
               clades=tags((1 << i)-1 for i in range(2, 18)))
    for bit, expected in ((3, [14, 1, 14, 1]), (2, [15, 1, 14, 0])):
        rank = [(0, 7, (1 << 17, 1 << bit, 0))]
        actual = decision(e, src, rank)
        check(actual == pledge(e, src, rank) and actual[-4:] == expected, "cutoff boundary")
    check(decision(e, src, [])[-4:] == [0, 0, 14, 0], "no-offer gate")
    try:
        compare(src, dict(src, clades="-"))
    except AssertionError:
        return
    raise AssertionError("equal keys concealed unequal clades")


def measure(e, policy, choice, action, original, step, end, quote, follow):
    """Controls are complete physical paths. The rejected route uses both native calls."""
    have = choice[-3]
    accepted = {"native": 0, "all": have, "cutoff": choice[-1]}[policy]
    first, second = (quote, follow) if accepted else (step, end)
    reads = have if policy == "cutoff" else 0
    scan = 0 if policy == "native" else choice[5] * ((e.n+63)//64)
    joins = accepted * int(action["joins"])
    pay = (accepted + joins)*len(e.columns)
    gain = accepted * int(action["immediate"])
    fees = [r*gain - accepted - joins - reads for r in PRICES]
    p, q = int(first["score"]), int(second["after" if accepted else "score"])
    tbr = int(step["tbr"]) + int(end["tbr"])
    prof = int(step["work"]) + int(end["work"])
    actual_tbr = int(follow["tbr"]) if accepted else tbr
    actual_prof = int(follow["profile"]) if accepted else prof
    before, after = compare(first, step), compare(second, end)
    gap1, gap2 = p - int(step["score"]), q - int(end["score"])
    check(not (before and gap1 or after and gap2), "same topology with unequal score")
    metrics = [reads, accepted, joins, gain, *fees, p, q, before, after, before*after, gap1, gap2,
               int(original["work"]), actual_tbr, actual_prof, scan, pay,
               tbr-actual_tbr, prof-actual_prof, tbr+prof-actual_tbr-actual_prof-scan-pay]
    return first, second, dict(zip(FIELDS.split(), metrics, strict=True))


def quartet(e, out, group, rank, data, costs, results, totals):
    """Rebuild the live prefix independently and reconcile each charged work component."""
    base = out/f"prefix-{group}"
    choices = [pledge(e, original, rank) for _,_,original,_,_,_ in data]
    same(base/"gate.tsv", GATE, choices)
    routes = {mode:prefix(e, out, group, mode) for mode in ("native", "shortcut")}
    totals_g = {policy:Counter() for policy in POLICIES}
    records = read(base/"actions.tsv")
    check(len(records) == len(data) == 4, "incomplete T29 group")
    for j, (row, gate, quote) in enumerate(zip(data, choices, records, strict=True)):
        a, _, original, step, end, follow = row
        check(int(gate[0]) == START+4*group+j and gate[0] == quote["seed"] and
              gate[3] == a["source"] and gate[6] == a["destination"], "wrong gated source")
        for policy in POLICIES:
            first, second, metric = measure(e, policy, gate, a, original, step, end, quote, follow)
            totals_g[policy].update(metric)
            if policy == "all":
                continue
            mode = "native" if policy == "native" else "shortcut"
            _, history = routes[mode]
            for i, record in enumerate((original, first, second)):
                tree = history[4*i+j]
                check(proper(tree) == parse(record["clades"]) and tree.key.hex() == record["key"],
                      "selected route or bank changed")
            if policy == "cutoff":
                results["fallback"].append([*gate[:5], gate[6], gate[8],
                                            "quote" if gate[-1] else "native",
                                            first["key"], step["key"], second["key"], end["key"],
                                            *metric.values()])
    for policy, values in totals_g.items():
        results["charges"].append([group, policy, 4, *[values[k] for k in FIELDS.split()]])
        totals[policy].update(values)
        screen = values["scan_screen"]+values["quote_screen"]
        bill = Counter(tbr=values["tbr"], profile=values["profile"], screen=screen)
        if policy == "cutoff":
            costs["shortcut"] = bill
        else:
            check(costs["shortcut" if policy == "all" else "native"] == bill, "wrong control work")
        if policy != "all":
            route, _ = routes["shortcut" if policy == "cutoff" else "native"]
            check((route.tbr, route.profile, route.screen) == (bill["tbr"], bill["profile"], screen),
                  "wrong work carried into opening")


def paired(group, paths, banks):
    """Compare every canonical wave, including the actual rights and physical source."""
    left, right = paths["shortcut"], paths["native"]
    matches = 0
    unequal = []
    for i, (x, y) in enumerate(zip(left, right)):
        same_menu = all(x[k] == y[k] for k in ("free", "held", "bought", "released"))
        same_job = all(x["row"][k] == y["row"][k] for k in
                       ("wave", "source", "donor", "physical", "price", "count", "stall", "clades"))
        if same_menu and same_job:
            matches += 1
        else:
            unequal.append(i)
    if len(left) != len(right):
        unequal.append(min(len(left), len(right)))
    bank = banks["shortcut"] == banks["native"]
    if bank and not unequal:
        # With identical controls the only differences in cumulative work
        # must be the charges carried in from the two founder paths.
        for field in ("tbr", "profile", "screen", "quotes", "chart"):
            delta = {int(x["row"][field])-int(y["row"][field])
                     for x, y in zip(left, right, strict=True)}
            check(len(delta) == 1, "post-opening work drift on equal menus")
    a, b = left[-1]["row"], right[-1]["row"]
    return [group, int(bank), len(left), len(right), matches, int(not unequal),
            unequal[0] if unequal else "-", a["price"], b["price"],
            int(b["tbr"])-int(a["tbr"]), int(b["profile"])-int(a["profile"]),
            int(a["screen"])-int(b["screen"])]
