"""Reconcile the archived credit rule against the new draw-by-draw receipts."""
from b25_enrich_report import digest, tsv
from b27_enrich_report import rows
from b30_enrich_report import ATTEMPTS, BLOCK, CAP, PREFIX, SEEDS, charges


def replay(x, old, claims, streams, draws, work, check):
    z = x / "previous"
    hashes = [(p.name, digest(p)) for p in sorted(z.glob("*.tsv"))]
    tsv(x, "previous-pins.tsv", "file sha256", hashes, check)
    for name in ("inventory.tsv", "dormant.tsv"):
        assert digest(z / name) == digest(x / name)

    # A shorter history changes the global order of first appearances,
    # hence claim IDs must be translated using the actual named splits.
    named = [None]
    with (z / "claims.tsv").open("rb") as f:
        next(f)
        for line in f:
            m, a, b = [int(y, 16) for y in line.split()]
            assert 0 < a < b and not a & b and m == a | b
            named.append((a, b))
    translation = [0] * len(named)
    current = {(r["stream"], r["end"]): r for r in rows(x, "waves.tsv")}
    previous = rows(z, "draws.tsv")
    prior_work = rows(z, "drawing.tsv")
    waves = iter(rows(z, "waves.tsv"))
    assert len(previous) == len(draws) == len(prior_work)
    common = draws[SEEDS-1]["cumulative"]
    global_seen, grants, rollup = set(), [], []
    head = 0
    with (z / "packets.tsv").open("rb") as pf, (z / "donors.tsv").open("rb") as df, \
            (x / "donors.tsv").open("rb") as observed:
        assert next(df) == next(observed)
        next(pf)
        for k, (p, r, w) in enumerate(zip(previous, draws, prior_work)):
            arm, limit = p["arm"], p["draws"]
            assert p["stream"] == w["stream"] == k and p["first_probe"] == head
            assert r["arm"] == arm and r["seed"] == p["seed"]
            assert limit == r["draws"] if arm else ATTEMPTS <= limit < r["draws"]
            assert w["parents"] == work[k]["parents"]
            seen = set()
            j = pairs = novel = hits = reward = corrections = 0
            extra = 0 if arm else 415581
            for b in range((limit + BLOCK - 1) // BLOCK):
                wave = next(waves)
                end = wave["end"]
                assert k == wave["stream"] and end == min((b+1)*BLOCK, limit)
                while j < len(streams[k]):
                    key, probe, l, u = streams[k][j]
                    offset = probe - r["first_probe"]
                    if offset >= end:
                        break
                    source, position, lower, upper, proxy = map(int, next(pf).split())
                    assert source == 0 and position == head+offset and key == proxy
                    jp, *previous_donor = map(int, next(df).split())
                    jo, *current_donor = map(int, next(observed).split())
                    assert jp == position and jo == probe and previous_donor == current_donor
                    for a, actual in ((lower, l), (upper, u)):
                        if translation[a] == 0:
                            assert named[a] == claims[actual]
                            translation[a] = actual
                        assert translation[a] == actual
                    pair = bool(l and u)
                    pairs += pair
                    first = [a for a in (l, u) if a and a not in seen]
                    if first:
                        novel += 1
                        if not arm:
                            marginal = sum(a > common for a in first)
                            bonus = 1 << max(0, min(6, 23-old.bit_length()+(key >> 52)))
                            hits += marginal
                            reward += marginal*bonus
                            extra += 4 + pair + marginal
                            corrections += offset < PREFIX and marginal != 1
                        seen.update(first)
                    j += 1
                assert (j, pairs, novel, len(seen), extra, hits, reward) == (
                    wave["neutral"]-wave["paid"], wave["pairs"], wave["novel"],
                    wave["rights"], wave["extra"], wave["credited"], wave["reward"])
                assert j == wave["pairs"] + wave["singles"]
                bill = charges(wave, w["parents"])
                assert wave["units"] == sum(bill)
                if (k, end) in current:
                    new = current[k, end]
                    assert all(v == new[t] for t, v in wave.items() if t not in ("units", "extra"))
                    assert new["extra"] == (0 if arm else len(seen)+2*corrections)
            assert all(p[t] == wave[t] for t in ("neutral", "paid", "singles", "pairs", "novel", "rights"))
            assert (p["cdf_builds"], w["cdf_writes"], w["comparisons"]) == tuple(bill[3:6])
            assert w["words"] == bill[1] and w["units"] == sum(bill)
            if k < SEEDS:
                assert p == r and w == work[k]
            else:
                fixed = w["parents"]+1 if end % BLOCK == 0 else 0
                assert 0 <= CAP-w["units"] == w["remaining"] < (38 if arm else 45)+fixed
            before = len(global_seen)
            global_seen.update(seen)
            assert len(global_seen) == p["cumulative"] == before + p["new_in_union"]
            grants.append(seen)
            head += limit
            # Only the new implementation has these additional offers.
            for _ in range(j, len(streams[k])):
                next(observed)
            fused = 0 if arm else len(seen)+2*corrections
            rollup.append([k, p["seed"], arm, limit, r["draws"], j, len(seen), w["units"],
                           w["units"]-extra+fused, extra, fused, corrections, extra-fused])
        assert not pf.read(1) and not df.read(1) and not observed.read(1) and next(waves, None) is None
    assert len(global_seen) == len(named)-1 and set(translation[1:]) == global_seen
    tsv(x, "replay.tsv", "stream seed arm previous_draws current_draws equal_offers previous_rights "
        "previous_units fused_units_at_cut previous_extra fused_extra corrections saved", rollup, check)
    return grants
