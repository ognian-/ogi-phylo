"""Audit the B29 matched-cost extensions of one common adaptive base."""
import gc
import json
from pathlib import Path
import sys

from b25_enrich_report import digest, measurements, source, table, tsv
from b27_enrich_report import roles, rows, supports, witness_check
from b28_enrich_report import endpoints, pins
from b29_enrich_literal import verify as literal


SEEDS = 4
ATTEMPTS = 500000
BLOCK = 50000
CAP = 22000000
MAX_ATTEMPT = 38


def native(x, root, check):
    old = root / "larch3-A28-B28.6yV6R34x/enrichment/full"
    a = rows(old, "batches.tsv")[0]
    b = rows(x, "full/batches.tsv")[0]
    inv = rows(x, "inventory.tsv")[0]
    assert inv["b28_active"] + inv["b28_dormant"] == inv["prepaid"] == a["splits"]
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


def charges(wave, arm, parents):
    n = wave["end"]
    builds = (n + BLOCK - 1) // BLOCK if arm else 1
    singles, pairs = wave["singles"], wave["pairs"]
    return [n, 5*n, 6*n, builds, builds*parents, wave["comparisons"],
            2*wave["neutral"], singles+pairs, singles+2*pairs, wave["rights"]]


def histories(x, grammar, scope, check):
    # Reconstruct each named permission and each stream-local novelty bit
    # directly from old physical donor IDs and the sealed packet order.
    with (grammar / "restricted.tsv").open("rb") as f:
        next(f)
        labels = [int(line.split(b"\t", 2)[1], 16) for line in f]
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
    ledgers, streams, grants = [], [], []
    sample, doubles, paid = {}, set(), set()
    first, previous = 0, -1
    with (x / "packets.tsv").open("rb") as pf, (x / "donors.tsv").open("rb") as df, \
            (x / "buys.tsv").open("rb") as bf:
        next(pf)
        next(df)
        assert next(bf).split() == [b"stream", b"probe", b"right"]
        for k, (d, w) in enumerate(zip(draws, work)):
            seed, arm = (k, 1) if k < SEEDS else (SEEDS + (k-SEEDS)//2, k%2)
            assert k == d["stream"] == w["stream"] and (seed, arm) == (d["seed"], d["arm"])
            assert d["first_probe"] == first and 0 < d["draws"] < 750000
            assert w["parents"] == work[0]["parents"] == 414469
            stream, seen, first_block = [], set(), {}
            pairs = novel = n = neutral = paid_before = last_end = last_comps = 0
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
                    if b == 0:
                        first_block[offset] = l, u, key, p, c, a, y, z, route
                    else:
                        sample.setdefault((k, bool(l and u)), (j, p, c, a, y, z))
                    if l and u:
                        doubles.add((l, u))
                        pairs += 1
                    if (l and l not in seen) or (u and u not in seen):
                        novel += 1
                    for right in (l, u):
                        if right and right not in seen:
                            assert tuple(map(int, next(bf).split())) == (k, j, right)
                            seen.add(right)
                    stream.append((key, j, l, u))
                    n += 1
                assert n == neutral-paid_before and pairs == wave["pairs"]
                assert novel == wave["novel"] and len(seen) == wave["rights"]
                bill = charges(wave, arm, w["parents"])
                assert wave["units"] == sum(bill)
                if k >= SEEDS:
                    assert wave["units"] <= CAP
                    if b == 0:
                        control = [v for k0, v in wave.items() if k0 != "stream"]
                        if arm:
                            assert shared == first_block and base_bill == control
                        else:
                            shared, base_bill = first_block, control
                last_end, last_comps = end, wave["comparisons"]
            assert (d["cdf_builds"], w["cdf_writes"], w["comparisons"]) == tuple(bill[3:6])
            assert w["words"] == bill[1] and w["units"] == sum(bill)
            if k < SEEDS:
                assert d["draws"] == ATTEMPTS and w["remaining"] == 0
            else:
                fixed = w["parents"] + 1 if arm and end % BLOCK == 0 else 0
                assert 0 <= CAP - w["units"] == w["remaining"] < MAX_ATTEMPT + fixed
            assert all(d[key] == wave[key] for key in ("neutral", "paid", "singles", "pairs", "novel", "rights"))
            prior = len(paid)
            paid.update(seen)
            assert len(paid)-prior == d["new_in_union"] and len(paid) == d["cumulative"]
            streams.append(stream)
            grants.append(seen)
            ledgers.append([k, seed, arm, *bill, sum(bill), w["remaining"]])
            first += d["draws"]
        assert not pf.read(1) and not df.read(1) and not bf.read(1) and next(waves, None) is None
    assert len(sample) == 2*len(draws)
    assert len(paid) == scope["rights"] and sum(map(len, streams)) == scope["packets"]
    tsv(x, "work.tsv", "stream seed arm attempts words joins builds cdf_writes search_comparisons "
        "permission_checks offers raw_slots distinct units remaining", ledgers, check)
    return streams, grants, doubles, sample, draws, work


def market(x, old, full, scope, grants, draws, work, check):
    prices, = rows(x, "prices.tsv")
    counts, overlap = rows(x, "counts.tsv"), rows(x, "overlap.tsv")
    assert prices["forward_scans"] == 2 + len(counts) + 2*len(overlap)
    assert prices["products_per_scan"] == scope["products"]
    assert prices["streams"] == len(draws) and prices["probes"] == sum(r["draws"] for r in draws)
    counts, overlap = iter(counts), iter(overlap)
    products = scope["products"]
    actions, returns, switches = [], [], []

    def advance(stage, panel, arm, start):
        rights, prior = start
        k = panel if stage == 0 else SEEDS + 2*panel + arm
        r = next(counts)
        assert tuple(r[field] for field in ("stage", "panel", "arm", "stream")) == (stage, panel, arm, k)
        assert r["prior_rights"] == len(rights) and r["offered"] == len(grants[k])
        bought = grants[k] | rights
        assert r["rights"] == len(bought) and r["added"] == len(bought) - len(rights)
        assert r["prior"] == prior and prior < r["count"] == prior+r["gain"] <= full
        units = work[k]["units"]
        actions.append([stage, panel, arm, k, units, products, units+products, r["added"],
                        r["gain"], r["gain"]//units, r["gain"]//(units+products)])
        return bought, r["count"]

    base = set(), old
    for i in range(SEEDS):
        base = advance(0, i, 1, base)

    def compare(stage, panel, prop, adaptive):
        p, a = prop
        y, b = adaptive
        o = next(overlap)
        assert (o["stage"], o["panel"]) == (stage, panel) and min(o.values()) >= 0
        assert len((p & y) - base[0]) == o["shared_rights"]
        assert len((p | y) - base[0]) == o["union_rights"]
        both = base[1] + o["shared_gain"]
        assert a == both + o["p_only"] and b == both + o["y_only"]
        assert a + b - both + o["recombination"] == o["union_count"] <= full
        if stage == 2 and panel == SEEDS-1:
            assert o["union_count"] == full and len(p | y) == scope["rights"]
        indices = [panel] if stage == 1 else range(panel+1)
        p_work, y_work = [sum(work[SEEDS+2*i+arm]["units"] for i in indices) for arm in (0, 1)]
        p_gain, y_gain = a - base[1], b - base[1]
        assert o["y_only"] - o["p_only"] == y_gain - p_gain
        returns.append([stage, panel, len(indices)*CAP, p_work, y_work, products,
                        p_gain, y_gain, y_gain-p_gain, p_gain//p_work, y_gain//y_work,
                        p_gain//(p_work+products), y_gain//(y_work+products),
                        int(y_gain > p_gain), int(y_gain*p_work > p_gain*y_work),
                        int(y_gain*(p_work+products) > p_gain*(y_work+products))])
        for arm, before, added, exclusive, units in (
                (0, b, len(p-y), o["p_only"], p_work),
                (1, a, len(y-p), o["y_only"], y_work)):
            gain = o["union_count"] - before
            assert gain == exclusive + o["recombination"]
            switches.append([stage, panel, arm, added, before, exclusive, o["recombination"],
                             gain, units, products, gain//(units+products)])

    for panel in range(SEEDS):
        prop = advance(1, panel, 0, base)
        adaptive = advance(1, panel, 1, base)
        compare(1, panel, prop, adaptive)
        if panel:
            first = advance(2, panel, 0, first)
            second = advance(2, panel, 1, second)
            compare(2, panel, first, second)
        else:
            first, second = prop, adaptive
    assert next(counts, None) is None and next(overlap, None) is None
    tsv(x, "actions.tsv", "stage panel arm stream acquisition products charged added gain "
        "per_acquisition_floor per_charged_floor", actions, check)
    tsv(x, "paired.tsv", "stage panel budget p_work y_work products p_gain y_gain y_minus_p "
        "p_per_acquisition_floor y_per_acquisition_floor p_per_charged_floor y_per_charged_floor "
        "y_wins y_wins_acquisition y_wins_charged", returns, check)
    tsv(x, "switches.tsv", "stage panel arm added prior exclusive recombination gain acquisition "
        "products per_charged_floor", switches, check)
    totals = []
    # Counterfactual independent runs overlap. Only the pooled rows use
    # one purchase of the union and one recount of that whole portfolio.
    for mode, data, scans in (("paired", [r for r in returns if r[0] == 1], SEEDS),
                              ("pooled", [returns[-1]], 1)):
        for arm in (0, 1):
            streams = range(SEEDS+arm, SEEDS*3, 2)
            attempts = sum(draws[k]["draws"] for k in streams)
            units = sum(work[k]["units"] for k in streams)
            gain = sum(r[6+arm] for r in data)
            assert units == sum(r[3+arm] for r in data)
            charged = units + scans*products
            totals.append([mode, arm, attempts, units, scans, charged, gain, gain//scans,
                           gain//attempts, gain//units, gain//charged])
    tsv(x, "samplers.tsv", "mode arm attempts acquisition scans charged gain mean_floor "
        "per_attempt_floor per_acquisition_floor per_charged_floor", totals, check)


def run(x, root, check):
    literal(x, check)
    grammar, old, full, scope, columns = native(x, root, check)
    streams, grants, doubles, sample, draws, work = histories(x, grammar, scope, check)
    market(x, old, full, scope, grants, draws, work, check)
    del grants
    # The B28 endpoint checker traverses twelve streams in its original
    # storage order. Only the linear probe order matters to that audit.
    endpoints(x, {divmod(i, 3): s for i, s in enumerate(streams)}, old, full, scope, check)
    del streams
    # The incoming-arc index repeatedly replaces acyclic tuples across
    # 28.9 million products. Avoid rescanning the entire live index for
    # cycles while it is under construction.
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
    print("B29 d10", full, "ratio to B28", full/old)


if __name__ == "__main__":
    if not __debug__:
        sys.exit("assertions required")
    check = sys.argv[1] == "--check"
    run(*map(Path, sys.argv[2 if check else 1:]), check)
