"""Audit the B31 fused credits, old meter replay and native constructions."""
import gc
import json
from pathlib import Path
import sys

from b25_enrich_report import digest, measurements, source, table, tsv
from b27_enrich_report import roles, rows, supports, witness_check
from b28_enrich_report import endpoints, pins
from b31_enrich_literal import verify as literal
from b31_enrich_replay import replay
from b30_enrich_report import SEEDS, ATTEMPTS, BLOCK, CAP, PREFIX, charges


def native(x, root, check):
    old = root / "larch3-A30-B30.H0IyfLus/enrichment/full"
    a = rows(old, "batches.tsv")[0]
    b = rows(x, "full/batches.tsv")[0]
    inv = rows(x, "inventory.tsv")[0]
    assert inv["b30_active"] + inv["b30_dormant"] == inv["prepaid"] == a["splits"]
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
    assert len(labels) == 415581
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
    assert len(draws) == len(work) == 3 * SEEDS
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
            seed, arm = (k, 1) if k < SEEDS else (SEEDS + (k-SEEDS)//2, k%2)
            assert k == d["stream"] == w["stream"] and (seed, arm) == (d["seed"], d["arm"])
            assert d["first_probe"] == first and 0 < d["draws"] < 750000
            assert w["parents"] == work[0]["parents"] == 414943
            stream, seen, prefix_offers = [], set(), {}
            pairs = novel = n = neutral = paid_before = last_end = last_comps = 0
            extra = corrections = 0
            direct, marginal = {}, {}
            hits = exposure = ordinary = two = excluded = 0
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
                        direct[p] = direct.get(p, 0) + bonus
                        ordinary += bonus
                        if k >= SEEDS:
                            # Reconstruct the full C vector from its definition.
                            # No sparse corrections enter these totals.
                            uncovered = int(l > common_end and l not in seen) + int(u > common_end and u not in seen)
                            hits += uncovered
                            exposure += uncovered*bonus
                            two += uncovered == 2
                            excluded += uncovered == 0
                            if uncovered:
                                marginal[p] = marginal.get(p, 0) + uncovered*bonus
                            if not arm and offset < PREFIX and uncovered != 1:
                                corrections += 1
                    for right in (l, u):
                        if right and right not in seen:
                            assert tuple(map(int, next(bf).split())) == (k, j, right)
                            seen.add(right)
                    stream.append((key, j, l, u))
                    n += 1
                assert n == neutral-paid_before and pairs == wave["pairs"]
                assert novel == wave["novel"] and len(seen) == wave["rights"]
                extra = 0 if arm else len(seen)+2*corrections
                actual = direct if arm or end < PREFIX else marginal
                for parent, value in sorted(actual.items()):
                    assert tuple(map(int, next(cf).split())) == (k, end, parent, value)
                snapshots.append([k, end, len(actual), sum(actual.values()), corrections])
                assert (extra, 0 if arm else hits, 0 if arm else exposure) == (
                    wave["extra"], wave["credited"], wave["reward"])
                bill = charges(wave, w["parents"])
                assert wave["units"] == sum(bill)
                if k >= SEEDS:
                    assert wave["units"] <= CAP
                    assert hits == novel - excluded + two
                    if end in (PREFIX, ATTEMPTS, d["draws"]):
                        credits.append([k, seed, arm, end, len(seen), novel, excluded, two, hits, ordinary, exposure])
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
            if k < SEEDS:
                assert d["draws"] == ATTEMPTS and w["remaining"] == 0
            else:
                assert ATTEMPTS <= end < ATTEMPTS+BLOCK
                fixed = w["parents"] + 1 if end % BLOCK == 0 else 0
                assert 0 <= CAP - w["units"] == w["remaining"] < (38 if arm else 42) + fixed
            assert all(d[key] == wave[key] for key in ("neutral", "paid", "singles", "pairs", "novel", "rights"))
            prior = len(paid)
            paid.update(seen)
            if k == SEEDS - 1:
                assert paid == set(range(1, common_end+1))
            if k >= SEEDS:
                assert hits == sum(r > common_end for r in seen)
            assert len(paid)-prior == d["new_in_union"] and len(paid) == d["cumulative"]
            streams.append(stream)
            grants.append(seen)
            ledgers.append([k, seed, arm, *bill, sum(bill), w["remaining"]])
            first += d["draws"]
        assert not cf.read(1) and not pf.read(1) and not df.read(1) and not bf.read(1) and next(waves, None) is None
    assert len(sample) == 2*len(draws)
    assert len(paid) == scope["rights"] and sum(map(len, streams)) == scope["packets"]
    tsv(x, "credits.tsv", "stream seed arm end rights novel zero_marginal two_marginal "
        "new_to_base y_credit c_credit", credits, check)
    tsv(x, "work.tsv", "stream seed arm attempts words joins builds cdf_writes search_comparisons "
        "permission_checks offers raw_slots distinct extra units remaining", ledgers, check)
    tsv(x, "snapshots.tsv", "stream end active_parents total_credit corrections", snapshots, check)
    prior = replay(x, old, claims, streams, draws, work, check)
    return (streams, doubles, sample, grants, draws, work, prefixes, matched, prefix_work, matched_work, prior)


def market(x, old, full, scope, grants, draws, work, prefixes, matched, prefix_work, matched_work,
           original, check):
    prices, = rows(x, "prices.tsv")
    counts, overlap, control = (rows(x, name) for name in ("counts.tsv", "overlap.tsv", "control.tsv"))
    previous = rows(x, "previous.tsv")
    assert prices["forward_scans"] == 2 + len(counts) + 2*(len(overlap)+len(control)) + len(previous) == 62
    previous = iter(previous)
    assert prices["products_per_scan"] == scope["products"]
    assert prices["streams"] == len(draws) and prices["probes"] == sum(r["draws"] for r in draws)
    counts, overlap, control = iter(counts), iter(overlap), iter(control)
    products = scope["products"]
    actions, returns, switches = [], [], []

    def advance(stage, panel, arm, start):
        rights, prior = start
        k = panel if stage == 0 else SEEDS + 2*panel + arm
        r = next(counts)
        assert tuple(r[field] for field in ("stage", "panel", "arm", "stream")) == (stage, panel, arm, k)
        grant = (prefixes if stage in (3, 4) else grants)[k]
        assert r["prior_rights"] == len(rights) and r["offered"] == len(grant)
        bought = grant | rights
        assert r["rights"] == len(bought) and r["added"] == len(bought) - len(rights)
        assert r["prior"] == prior and prior < r["count"] == prior+r["gain"] <= full
        units = prefix_work[k] if stage in (3, 4) else work[k]["units"]
        actions.append([stage, panel, arm, k, units, products, units+products, r["added"],
                        r["gain"], r["gain"]//units, r["gain"]//(units+products)])
        return bought, r["count"]

    base = set(), old
    for i in range(SEEDS):
        base = advance(0, i, 1, base)

    def compare(stage, panel, trunk, complement, adaptive):
        c, a = complement
        y, b = adaptive
        shared, prior = trunk
        assert base[0] < shared < c and shared < y
        o = next(overlap)
        assert (o["stage"], o["panel"]) == (stage, panel) and min(o.values()) >= 0
        assert len((c & y) - shared) == o["shared_rights"]
        assert len((c | y) - shared) == o["union_rights"]
        both = prior + o["shared_gain"]
        assert a == both + o["c_only"] and b == both + o["y_only"]
        assert a + b - both + o["recombination"] == o["union_count"] <= full
        if stage == 2 and panel == SEEDS-1:
            assert o["union_count"] == full and len(c | y) == scope["rights"]
        indices = [panel] if stage == 1 else range(panel+1)
        arms = [[SEEDS+2*i+arm for i in indices] for arm in (0, 1)]
        m = next(control)
        assert (m["stage"], m["panel"], m["prior"]) == (stage, panel, prior)
        for tag, ks, grant, count in zip(("c", "y"), arms, (c, y), (a, b)):
            paid = base[0].union(*(matched[k] for k in ks))
            assert shared <= paid <= grant and len(paid - shared) == m[f"{tag}_added"]
            assert prior <= prior + m[f"{tag}_gain"] == m[f"{tag}_count"] <= count

        former = next(previous)
        classic = base[0].union(*(original[k] for k in arms[0]))
        assert (former["stage"], former["panel"], former["prior"]) == (stage, panel, prior)
        assert shared <= classic <= c
        assert former["added"] == len(classic-shared) and former["fused_extra"] == len(c-classic)
        assert m["c_count"] <= prior+former["gain"] == former["count"] == a-former["fused_gain"] <= a

        # Give each tail the ordinary Y prefix for free. C still pays
        # for all first-appearance tests and prefix corrections.
        for mode in ("full", "tail", "matched"):
            start = base if mode == "full" else trunk
            payments = []
            for ks, tag, end in zip(arms, ("c", "y"), (complement, adaptive)):
                n = units = 0
                for k in ks:
                    n += ATTEMPTS if mode == "matched" else draws[k]["draws"]
                    units += matched_work[k] if mode == "matched" else work[k]["units"]
                    if mode != "full":
                        units -= prefix_work[k]
                        n -= PREFIX
                if mode == "matched":
                    added, gain = m[f"{tag}_added"], m[f"{tag}_gain"]
                else:
                    added, gain = len(end[0] - start[0]), end[1] - start[1]
                payments.append((n, units, added, gain))
            (cn, cu, ca, cg), (yn, yu, ya, yg) = payments
            if mode == "matched":
                assert cn == yn
            else:
                assert o["y_only"] - o["c_only"] == yg - cg
            returns.append([mode, stage, panel, start[1], products, cn, yn, cu, yu, ca, ya, cg, yg,
                            yg-cg, cg//cu, yg//yu, cg//(cu+products), yg//(yu+products),
                            int(yg > cg), int(yg*cu > cg*yu),
                            int(yg*(cu+products) > cg*(yu+products))])
            if mode != "tail":
                continue
            for arm, before, added, exclusive, units in (
                    (0, b, len(c-y), o["c_only"], cu), (1, a, len(y-c), o["y_only"], yu)):
                gain = o["union_count"] - before
                assert gain == exclusive + o["recombination"]
                switches.append([stage, panel, arm, added, before, exclusive, o["recombination"],
                                 gain, units, products, gain//(units+products)])

    for panel in range(SEEDS):
        shared = advance(3, panel, 0, base)
        c = advance(1, panel, 0, base)
        y = advance(1, panel, 1, base)
        compare(1, panel, shared, c, y)
        if panel:
            pooled = advance(4, panel, 0, pooled)
            first = advance(2, panel, 0, first)
            second = advance(2, panel, 1, second)
            compare(2, panel, pooled, first, second)
        else:
            pooled, first, second = shared, c, y
    assert next(counts, None) is next(overlap, None) is next(control, None) is next(previous, None) is None
    tsv(x, "actions.tsv", "stage panel arm stream acquisition products charged added gain "
        "per_acquisition_floor per_charged_floor", actions, check)
    tsv(x, "paired.tsv", "scope stage panel prior products c_attempts y_attempts c_work y_work c_added "
        "y_added c_gain y_gain y_minus_c c_per_acquisition_floor y_per_acquisition_floor "
        "c_per_charged_floor y_per_charged_floor y_wins y_wins_acquisition y_wins_charged", returns, check)
    tsv(x, "switches.tsv", "stage panel arm added prior exclusive recombination gain acquisition "
        "products per_charged_floor", switches, check)
    totals = []
    # Independent comparisons may overlap. Only pooled rows evaluate
    # a single portfolio and charge one final scan.
    for scope_name in ("full", "tail", "matched"):
        selected = [r for r in returns if r[0] == scope_name]
        for mode, data, scans in (("paired", [r for r in selected if r[1] == 1], SEEDS),
                                  ("pooled", [selected[-1]], 1)):
            for arm in (0, 1):
                attempts, units, added, gain = (sum(r[j+arm] for r in data) for j in (5, 7, 9, 11))
                charged = units + scans*products
                totals.append([scope_name, mode, arm, attempts, units, scans, charged, added, gain,
                               gain//scans, gain//attempts, gain//units, gain//charged])
    tsv(x, "samplers.tsv", "scope mode arm attempts acquisition scans charged added gain mean_floor "
        "per_attempt_floor per_acquisition_floor per_charged_floor", totals, check)

    # Post hoc sensitivity, keeping both matched-attempt menus fixed.
    # Limit is the largest integer overhead allowing C to match Y's rate.
    extras = {r["stream"]: r["extra"] for r in rows(x, "waves.tsv")
              if r["end"] == ATTEMPTS and r["stream"] >= SEEDS}
    ceilings = []

    def limit(mode, panel, cost, cu, yu, cg, yg, scans):
        regular = cu - cost
        assert yg > 0 and regular > 0
        fees = scans*products
        free = cg*yu//yg - regular
        charged = cg*(yu+fees)//yg - regular - fees
        assert (cost <= free) == (cg*yu >= yg*cu)
        assert (cost <= charged) == (cg*(yu+fees) >= yg*(cu+fees))
        ceilings.append([mode, panel, regular, yu, cost, fees, free, charged])

    for r in returns:
        if r[:2] == ["matched", 1]:
            limit("seed", r[2], extras[SEEDS+2*r[2]], r[7], r[8], r[11], r[12], 1)
    for mode in ("paired", "pooled"):
        c, y = [r for r in totals if r[:2] == ["matched", mode]]
        limit(mode, -1, sum(extras.values()), c[4], y[4], c[8], y[8], c[5])
    tsv(x, "thresholds.tsv", "mode panel ordinary_c y_work c_extra products "
        "max_extra_acquisition max_extra_charged", ceilings, check)


def run(x, root, check):
    assert (x/"control.sha256").read_text().split() == [digest(x/"control.txt"), "control.txt"]
    literal(x, check)
    grammar, old, full, scope, columns = native(x, root, check)
    streams, doubles, sample, *ledgers = histories(x, grammar, scope, old, check)
    market(x, old, full, scope, *ledgers, check)
    del ledgers
    # Only the linear probe order matters to the B28 endpoint audit.
    endpoints(x, {divmod(i, 3): s for i, s in enumerate(streams)}, old, full, scope, check)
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
    print("B31 d10", full, "ratio to B30", full/old)


if __name__ == "__main__":
    if not __debug__:
        sys.exit("assertions required")
    check = sys.argv[1] == "--check"
    run(*map(Path, sys.argv[2 if check else 1:]), check)
