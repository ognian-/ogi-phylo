"""Audit the B33 crossed first-menu filtering and award multiplicity."""
import gc
from fractions import Fraction
from itertools import chain
import json
from pathlib import Path
import sys

from b25_enrich_report import digest, measurements, source, table, tsv
from b27_enrich_report import roles, rows, supports, witness_check
from b28_enrich_report import endpoints, pins
from b33_enrich_literal import verify as literal
from b30_enrich_report import SEEDS, ATTEMPTS, BLOCK, CAP, charges

PREFIX = BLOCK
ARMS = range(4)


def native(x, root, check):
    old = root / "larch3-A32-B32.KvjqtxmH/enrichment/full"
    a = rows(old, "batches.tsv")[0]
    b = rows(x, "full/batches.tsv")[0]
    inv = rows(x, "inventory.tsv")[0]
    assert inv["b32_active"] + inv["b32_dormant"] == inv["prepaid"] == a["splits"]
    scope = rows(x, "scope.tsv")[0]
    assert (scope["count"], scope["states"], scope["products"]) == (
        b["optimum"], b["live_states"], b["live_rules"])
    assert b["splits"] == a["splits"] + scope["rights"] and scope["placements"] >= scope["rights"]
    assert a["best"] == b["best"] == 629 and a["optimum"] < b["optimum"]
    here = x / "full"
    result = json.loads((here / "RESULT.json").read_bytes())
    assert result["complete"] and not result["global_coverage"]
    assert result["score"] == 629 and int(result["named_count"]) == b["optimum"]
    ranks, key, columns = source(root, result)
    assert digest(here / "restricted.pb") == result["witness_sha256"]
    assert measurements(here / "restricted.pb", ranks, key, columns)[0] == 629
    manifest = table(here / "menu-inputs.tsv")
    files = [x / "packed.tsv"]
    growth = [b["splits"]]
    assert [int(r["added"]) for r in manifest] == growth
    assert [r["sha256"] for r in manifest] == [digest(path) for path in files]
    packed = rows(x, "packing.tsv")[0]
    assert packed["splits"] == b["splits"]
    assert packed["clades"] == b["parents"] + 297
    assert packed["descending_comparisons"] == b["splits"] - b["parents"]
    audit = rows(x, "audit.tsv")[0]
    assert audit["offers"] == scope["packets"] >= audit["old_middle"]
    assert audit["packed"] == packed["splits"] and audit["new_rights"] == scope["rights"]
    assert audit["route_sum"] > 0
    meters = []
    for op, name in (("produce", "symbolic-topologies"), ("verify", "verify-symbolic")):
        m = json.loads((x / f"full.{op}.json").read_bytes())
        assert m["complete"] and m["operation"] == name
        meters.append(["full", op, m["work"], m["peak_bytes"], m["elapsed_ns"]])
    p = list(map(int, (x / "product.tsv").read_text().split()))
    assert len(p) == 22 and p[:2] == [a["live_states"], b["live_states"]]
    assert p[2] == sum(p[11:15])
    assert p[15:18] == [a["optimum"], 0, b["optimum"] - a["optimum"]]
    assert p[18] == p[19] == 0 and p[20] + p[21] == 295 * p[17]
    result = ["direct", 629, *p[15:18], b["optimum"], b["splits"], b["joins"],
              b["live_states"], b["live_rules"], meters[0][2], meters[1][2]]
    tsv(x, "meters.tsv", "phase op work bytes elapsed_ns", meters, check)
    tsv(x, "result.tsv", "phase score common lost new total paid joins states products build_work verify_work",
        [result], check)
    return old, a["optimum"], b["optimum"], scope, columns


def histories(x, grammar, scope, old, check):
    # Reconstruct each named permission and each stream-local novelty bit
    # directly from old physical donor IDs and the sealed packet order.
    with (grammar / "restricted.tsv").open("rb") as f:
        next(f)
        labels = [int(line.split(b"\t", 2)[1], 16) for line in f]
    assert len(labels) == 415859
    claims = [None]
    with (x / "claims.tsv").open("rb") as f:
        next(f)
        for line in f:
            m, a, b = [int(y, 16) for y in line.split()]
            assert 0 < a < b and not a & b and m == a | b
            claims.append((a, b))
    assert len(claims) == 1 + scope["rights"]
    draws, work = rows(x, "draws.tsv"), rows(x, "drawing.tsv")
    waves = iter(rows(x, "waves.tsv"))
    assert len(draws) == len(work) == 5 * SEEDS
    common_end = draws[SEEDS-1]["cumulative"]
    ledgers, streams, grants, credits = [], [], [], []
    prefixes, matched, prefix_work, matched_work = {}, {}, {}, {}
    sample, doubles, paid = {}, set(), set()
    snapshots = []
    first, previous = 0, -1
    with (x / "packets.tsv").open("rb") as pf, (x / "donors.tsv").open("rb") as df, \
            (x / "parent-credit.tsv").open("rb") as cf, \
            (x / "buys.tsv").open("rb") as bf:
        assert next(cf).split() == [b"stream", b"end", b"parent", b"credit"]
        next(pf)
        next(df)
        assert next(bf).split() == [b"stream", b"probe", b"right"]
        for k, (d, w) in enumerate(zip(draws, work)):
            seed, arm = (k, 1) if k < SEEDS else (SEEDS + (k-SEEDS)//4, k%4)
            assert k == d["stream"] == w["stream"] and (seed, arm) == (d["seed"], d["arm"])
            assert d["first_probe"] == first and 0 < d["draws"] < 750000
            assert w["parents"] == work[0]["parents"] == 415221
            stream, seen, prefix_offers = [], set(), {}
            pairs = novel = n = neutral = paid_before = last_end = last_comps = 0
            first_menu = grants[seed-SEEDS] if k >= SEEDS else set()
            actual = {}
            totals, exposure = [0]*4, [0]*4
            two = excluded = 0
            for b in range((d["draws"] + BLOCK - 1) // BLOCK):
                wave = next(waves)
                end = wave["end"]
                assert wave["stream"] == k and end == min((b+1)*BLOCK, d["draws"])
                assert 18*(end-last_end) <= wave["comparisons"]-last_comps <= 19*(end-last_end)
                assert 0 <= wave["paid"]-paid_before <= wave["neutral"]-neutral <= end-last_end
                neutral, paid_before = wave["neutral"], wave["paid"]
                assert neutral == paid_before + wave["singles"] + wave["pairs"]
                while n < neutral-paid_before:
                    source_id, j, l, u, key = map(int, next(pf).split())
                    assert source_id == 0 and j > previous and l != u and min(l, u) >= 0
                    previous = j
                    offset = j - first
                    assert last_end <= offset < end
                    probe, p, c, a, y, z, route = map(int, next(df).split())
                    assert probe == j and 0 < route <= key
                    m, sub, aa, yy, zz = (labels[i] for i in (p, c, a, y, z))
                    assert aa | yy == sub and sub | zz == m and not (aa & yy or sub & zz)
                    if l:
                        assert claims[l] == (min(aa, zz), max(aa, zz))
                    if u:
                        assert claims[u] == (min(aa | zz, yy), max(aa | zz, yy))
                    if offset < PREFIX:
                        prefix_offers[offset] = l, u, key, p, c, a, y, z, route
                    else:
                        sample.setdefault((k, bool(l and u)), (j, p, c, a, y, z))
                    if l and u:
                        doubles.add((l, u))
                        pairs += 1
                    if (l and l not in seen) or (u and u not in seen):
                        novel += 1
                        bonus = 1 << max(0, min(6, 23-old.bit_length()+(key >> 52)))
                        # All four counterfactual awards on the observed packet.
                        firsts = [r for r in (l, u) if r and r not in seen]
                        marginal = sum(r not in first_menu for r in firsts)
                        offered = marginal, 1, len(firsts), int(marginal > 0)
                        two += marginal == 2
                        excluded += marginal == 0
                        for z0, value in enumerate(offered):
                            totals[z0] += value
                            exposure[z0] += value*bonus
                        if offered[arm]:
                            actual[p] = actual.get(p, 0) + offered[arm]*bonus
                    for right in (l, u):
                        if right and right not in seen:
                            assert tuple(map(int, next(bf).split())) == (k, j, right)
                            seen.add(right)
                    stream.append((key, j, l, u))
                    n += 1
                assert n == neutral-paid_before and pairs == wave["pairs"]
                assert novel == wave["novel"] and len(seen) == wave["rights"]
                extra = len(seen) if arm in (0, 3) else 0
                assert totals == [novel-excluded+two, novel, len(seen), novel-excluded]
                for parent, value in sorted(actual.items()):
                    assert tuple(map(int, next(cf).split())) == (k, end, parent, value)
                snapshots.append([k, end, len(actual), sum(actual.values())])
                assert (extra, totals[arm], exposure[arm]) == (
                    wave["extra"], wave["credited"], wave["reward"])
                bill = charges(wave, w["parents"])
                assert wave["units"] == sum(bill)
                if k >= SEEDS:
                    assert wave["units"] <= CAP
                    if end in (PREFIX, ATTEMPTS, d["draws"]):
                        credits.append([k, seed, arm, end, len(seen), novel, excluded, two, totals[0], *exposure])
                    if end == ATTEMPTS:
                        matched[k] = seen.copy()
                        matched_work[k] = wave["units"]
                    if end == PREFIX:
                        prefixes[k] = seen.copy()
                        prefix_work[k] = wave["units"]-extra
                        control = {field: value for field, value in wave.items()
                                   if field not in ("stream", "units", "extra", "credited", "reward")}
                        if arm:
                            assert shared == prefix_offers and base_bill == control
                            assert prefix_work[k] == prefix_work[k-1] and prefixes[k] == prefixes[k-1]
                        else:
                            shared, base_bill = prefix_offers, control
                last_end, last_comps = end, wave["comparisons"]
            assert (d["cdf_builds"], w["cdf_writes"], w["comparisons"]) == tuple(bill[3:6])
            assert w["words"] == bill[1] and w["units"] == sum(bill)
            assert ATTEMPTS <= end < ATTEMPTS+BLOCK
            fixed = w["parents"] + 1 if end % BLOCK == 0 else 0
            assert 0 <= CAP - w["units"] == w["remaining"] < (40 if arm in (0, 3) else 38) + fixed
            assert all(d[key] == wave[key] for key in ("neutral", "paid", "singles", "pairs", "novel", "rights"))
            prior = len(paid)
            paid.update(seen)
            if k == SEEDS - 1:
                assert paid == set(range(1, common_end+1))
            if k >= SEEDS:
                assert totals[0] == len(seen-first_menu)
            assert len(paid)-prior == d["new_in_union"] and len(paid) == d["cumulative"]
            streams.append(stream)
            grants.append(seen)
            ledgers.append([k, seed, arm, *bill, sum(bill), w["remaining"]])
            first += d["draws"]
        assert not cf.read(1) and not pf.read(1) and not df.read(1) and not bf.read(1) and next(waves, None) is None
    assert len(sample) == 2*len(draws)
    assert len(paid) == scope["rights"] and sum(map(len, streams)) == scope["packets"]
    tsv(x, "credits.tsv", "stream seed arm end rights novel zero_marginal two_marginal "
        "new_to_base c_credit y_credit r_credit f_credit", credits, check)
    tsv(x, "work.tsv", "stream seed arm attempts words joins builds cdf_writes search_comparisons "
        "permission_checks offers raw_slots distinct extra units remaining", ledgers, check)
    tsv(x, "snapshots.tsv", "stream end active_parents total_credit", snapshots, check)
    # Verify exact membership, including rights shared by several panels.
    frozen = []
    with (x / "first.tsv").open("rb") as f:
        assert next(f).split() == [b"panel", b"right"]
        for i, first_menu in enumerate(grants[:SEEDS]):
            for r in sorted(first_menu):
                assert tuple(map(int, next(f).split())) == (i, r)
            for k in range(SEEDS+4*i, SEEDS+4*i+4):
                rights = grants[k]
                same = len(rights & first_menu)
                other = sum(r <= common_end and r not in first_menu for r in rights)
                frozen.append([i, k, k%4, len(first_menu), len(rights), same, other, len(rights)-same])
        assert not f.read(1)
    tsv(x, "frozen.tsv", "panel stream arm first second same_menu other_menus_only marginal",
        frozen, check)
    return streams, doubles, sample, grants, draws, work, prefixes, matched, prefix_work, matched_work


def replay(x, check):
    names = ("inventory", "dormant", "claims", "packets", "donors", "draws", "drawing", "waves")
    same = []
    for stem in names:
        name = stem + ".tsv"
        original, duplicate = x / name, x / "previous" / name
        assert not duplicate.samefile(original)
        before, after = digest(original), digest(duplicate)
        assert before == after
        same.append([name, original.stat().st_size, before, after])
    tsv(x, "replay.tsv", "file bytes fused_sha256 dense_sha256", same, check)


# Arm order C, Y, R, F. These apply to integers and to exact rates.
CONTRASTS = (
    ("two_unfiltered", (0, -1, 1, 0)),
    ("two_filtered", (1, 0, 0, -1)),
    ("filter_one", (0, -1, 0, 1)),
    ("filter_two", (1, 0, -1, 0)),
    ("interaction", (1, 1, -1, -1)),
)


def contrasts(values):
    out = [sum(a*b for a, b in zip(row, values, strict=True)) for _, row in CONTRASTS]
    assert out[4] == out[1]-out[0] == out[3]-out[2]
    return out


def market(x, old, full, scope, grants, draws, work, prefixes, matched, prefix_work, matched_work, check):
    prices, = rows(x, "prices.tsv")
    counts, overlap, control, pickups, removed = (rows(x, name) for name in (
        "counts.tsv", "overlap.tsv", "control.tsv", "cross.tsv", "removed.tsv"))
    assert prices["forward_scans"] == (2 + len(counts) + 2*len(overlap) + len(control)
                                        + len(pickups) + len(removed)) == 146
    assert prices["products_per_scan"] == scope["products"]
    assert prices["streams"] == len(draws) and prices["probes"] == sum(r["draws"] for r in draws)
    counts, overlap, control, pickups, removed = map(iter, (counts, overlap, control, pickups, removed))
    products = scope["products"]
    actions, returns, effects, decomposition = [], [], [], []
    results = {}

    def advance(stage, panel, arm, start, grant, units):
        rights, prior = start
        k = panel if stage in (0, 6) else SEEDS + 4*panel + arm
        r = next(counts)
        assert tuple(r[field] for field in ("stage", "panel", "arm", "stream")) == (stage, panel, arm, k)
        assert r["prior_rights"] == len(rights) and r["offered"] == len(grant)
        bought = grant | rights
        assert r["rights"] == len(bought) and r["added"] == len(bought) - len(rights)
        assert r["prior"] == prior and prior < r["count"] == prior+r["gain"] <= full
        actions.append([stage, panel, arm, k, units, products, units+products, r["added"],
                        r["gain"], r["gain"]//units, r["gain"]//(units+products)])
        return bought, r["count"]

    origin = set(), old

    def compare(stage, panel, first, trunk, pair, solo, fixed):
        rights, prior = first
        assert rights < trunk[0] and prior < trunk[1]
        parts, short = [], []
        for arm in ARMS:
            q, m = next(pickups), next(control)
            for item in (q, m):
                assert (item["stage"], item["panel"], item["arm"]) == (stage, panel, arm)
                assert min(item.values()) >= 0
            assert pair[arm][0] == rights | solo[arm][0]
            assert q["shared_rights"] == len(rights & solo[arm][0])
            assert prior == old + q["shared_gain"] + q["first_only"]
            assert solo[arm][1] == old + q["shared_gain"] + q["second_only"]
            assert pair[arm][1] == prior + q["gain"]
            assert q["gain"] == q["second_only"] + q["recombination"]
            parts.append([solo[arm][1]-old, q["shared_gain"], q["recombination"], q["gain"]])
            assert m["prior"] == prior and trunk[0] <= fixed[arm] <= pair[arm][0]
            assert len(fixed[arm] - rights) == m["added"]
            assert trunk[1] <= prior+m["gain"] == m["count"] <= pair[arm][1]
            short.append((m["added"], m["gain"]))
        for (name, _), delta in zip(CONTRASTS, zip(*(contrasts(a) for a in zip(*parts))), strict=True):
            assert delta[0]-delta[1]+delta[2] == delta[3]
            decomposition.append([stage, panel, name, *delta])

        # Reproduce the diagonal comparison used in B32 for reference.
        (c, a), (y, b) = pair[:2]
        o = next(overlap)
        assert (o["stage"], o["panel"]) == (stage, panel) and min(o.values()) >= 0
        assert len((c & y) - rights) == o["shared_rights"]
        assert len((c | y) - rights) == o["union_rights"]
        both = prior + o["shared_gain"]
        assert both >= trunk[1] and a == both + o["c_only"] and b == both + o["y_only"]
        assert a + b - both + o["recombination"] == o["union_count"] <= full

        indices = [panel] if stage == 1 else range(panel+1)
        for mode, start in (("double", origin), ("second", first), ("matched", first), ("tail", trunk)):
            data = []
            for arm in ARMS:
                n = units = 0
                for i in indices:
                    k = SEEDS+4*i+arm
                    n += ATTEMPTS if mode == "matched" else draws[k]["draws"]
                    units += matched_work[k] if mode == "matched" else work[k]["units"]
                    if mode == "tail":
                        units -= prefix_work[k]
                        n -= PREFIX
                    if mode == "double":
                        units += work[i]["units"]
                        n += draws[i]["draws"]
                if mode == "matched":
                    added, gain = short[arm]
                else:
                    added, gain = len(pair[arm][0]-start[0]), pair[arm][1]-start[1]
                data.append((n, units, added, gain))
                returns.append([mode, stage, panel, arm, start[1], products, n, units, added, gain,
                                gain//n, gain//units, gain//(units+products)])
            results[mode, stage, panel] = data
            if mode == "matched":
                assert len({r[0] for r in data}) == 1

    for i in range(SEEDS):
        k = SEEDS+4*i
        fee = work[i]["units"]
        first = advance(0, i, 1, origin, grants[i], fee)
        trunk = advance(3, i, 0, first, prefixes[k], prefix_work[k])
        pair, solo, fixed = [], [], []
        for arm in ARMS:
            j = k+arm
            pair.append(advance(1, i, arm, first, grants[j], work[j]["units"]))
            solo.append(advance(5, i, arm, origin, grants[j], work[j]["units"]))
            fixed.append(first[0] | matched[j])
        compare(1, i, first, trunk, pair, solo, fixed)
        if not i:
            paid, shared, combo, singles, cuts = first, trunk, pair, solo, fixed
            continue
        paid = advance(6, i, 1, paid, first[0], fee)
        shared = advance(4, i, 0, shared, trunk[0], fee+prefix_work[k])
        for arm in ARMS:
            units = work[k+arm]["units"]
            combo[arm] = advance(2, i, arm, combo[arm], pair[arm][0], fee+units)
            singles[arm] = advance(7, i, arm, singles[arm], solo[arm][0], units)
            cuts[arm] |= fixed[arm]
        compare(2, i, paid, shared, combo, singles, cuts)
    assert len(set.union(*(a for a, _ in combo))) == scope["rights"]
    for arm in ARMS:
        r = next(removed)
        rest = set.union(*(a for j, (a, _) in enumerate(combo) if arm != j))
        assert r["arm"] == arm and len(rest) == r["rights"] == scope["rights"]-r["removed_rights"]
        assert max(b for j, (_, b) in enumerate(combo) if arm != j) <= r["count"] == full-r["lost"] <= full
    assert all(next(it, None) is None for it in (counts, overlap, control, pickups, removed))
    tsv(x, "actions.tsv", "stage panel arm stream acquisition products charged added gain "
        "per_acquisition_floor per_charged_floor", actions, check)
    tsv(x, "paired.tsv", "scope stage panel arm prior products attempts acquisition added gain "
        "per_attempt_floor per_acquisition_floor per_charged_floor", returns, check)
    tsv(x, "decomposition.tsv", "stage panel contrast second_delta shared_delta recombination_delta gain_delta",
        decomposition, check)
    totals = []

    def compare_rates(mode, series, panel, values, scans):
        gain = contrasts([g for _, _, _, g in values])
        rights = contrasts([a for _, _, a, _ in values])
        per = contrasts([Fraction(g, w) for _, w, _, g in values])
        billed = contrasts([Fraction(g, w+scans*products) for _, w, _, g in values])
        for (tag, _), n, d, p, q in zip(CONTRASTS, rights, gain, per, billed, strict=True):
            effects.append([mode, series, panel, tag, n, d, p.numerator, p.denominator,
                            q.numerator, q.denominator])

    for mode in ("double", "second", "matched", "tail"):
        panels = [results[mode, 1, i] for i in range(SEEDS)]
        for i, data in enumerate(panels):
            compare_rates(mode, "panel", i, data, 1)
        summed = [tuple(map(sum, zip(*column))) for column in zip(*panels)]
        for series, data, scans in (("paired", summed, SEEDS), ("pooled", results[mode, 2, SEEDS-1], 1)):
            compare_rates(mode, series, -1, data, scans)
            for arm, (attempts, units, added, gain) in enumerate(data):
                charged = units + scans*products
                totals.append([mode, series, arm, attempts, units, scans, charged, added, gain,
                               gain//scans, gain//attempts, gain//units, gain//charged])
    tsv(x, "samplers.tsv", "scope mode arm attempts acquisition scans charged added gain mean_floor "
        "per_attempt_floor per_acquisition_floor per_charged_floor", totals, check)
    tsv(x, "effects.tsv", "scope mode panel contrast added_delta gain_delta per_acquisition_num "
        "per_acquisition_den per_charged_num per_charged_den", effects, check)


def run(x, root, check):
    assert (x/"control.sha256").read_text().split() == [digest(x/"control.txt"), "control.txt"]
    literal(x, check)
    replay(x, check)
    grammar, old, full, scope, columns = native(x, root, check)
    streams, doubles, sample, *ledgers = histories(x, grammar, scope, old, check)
    market(x, old, full, scope, *ledgers, check)
    del ledgers
    # Only the linear probe order matters to the B28 endpoint audit.
    # Partition twenty contiguous streams into the twelve chunks used
    # by the independent endpoint reader without reordering a probe.
    groups = {divmod(i, 3): chain.from_iterable(streams[i*len(streams)//12:(i+1)*len(streams)//12])
              for i in range(12)}
    endpoints(x, groups, old, full, scope, check)
    del groups
    del streams
    # The incoming arc index repeatedly replaces acyclic tuples across
    # 30 million products. Avoid repeated whole index GC scans.
    enabled = gc.isenabled()
    gc.disable()
    try:
        witness_check(x, grammar, sample, columns, check)
    finally:
        if enabled:
            gc.enable()
    roles(x, old, full, doubles, check)
    supports(x, check)
    pins(x, check)
    print("B33 d10", full, "ratio to B32", full/old)


if __name__ == "__main__":
    if not __debug__:
        sys.exit("assertions required")
    check = sys.argv[1] == "--check"
    run(*map(Path, sys.argv[2 if check else 1:]), check)
