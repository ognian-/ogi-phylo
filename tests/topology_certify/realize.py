"""Public proof refresh, advisory guide retention and cached singleton checks."""

import json
import sys
import tempfile
from collections import Counter
from pathlib import Path

from access import request_fixture
from grammar_joint_cli import shapes
from joint_cli import check_literal, invoke, joint
from joint_g4 import run
from rank import BUDGET, fields
from repl import load_fixture, receipt, require
from replay import native
from root_expand import write_inputs
from root_repair import Oracle, patterns

STAGE = 5_000_000


def invalid(binary, root):
    root.mkdir()
    source, donor = write_inputs(root, request_fixture())
    shared = ["--shared-grammar", "--rounds", "1"]
    setup = [*shared, "--route", "exchange", "--route-work", str(BUDGET)]
    modes = ["--access-screen", "--access-request-only"]
    ready = [*setup, "--access-work", str(STAGE), *modes, "--post-request", "single"]
    guide = ["--proof-compact", "--proof-keep-guide"]
    bad = [
        ["--proof-refresh"],
        [*shared, "--proof-refresh", "--proof-refresh"],
        [*shared, "--proof-refresh-guide"],
        [*shared, "--proof-refresh", "--proof-refresh-guide", "--unguided"],
        [*shared, "--proof-refresh", "--proof-refresh-guide", "--proof-refresh-guide"],
        [*shared, "--proof-keep-guide"],
        [*shared, *guide, "--unguided"],
        [*shared, *guide, "--proof-keep-guide"],
        [*ready, "--access-singleton", "--access-incremental"],
    ]
    for flag in ("--access-singleton", "--access-incremental"):
        bad.extend(
            [
                [*shared, flag],
                [*ready, flag, flag],
                [*ready, flag, "--access-gate", "loss"],
                [*ready[:-2], flag],
                [*ready[:-1], "pair", flag],
                *([*(v for v in ready if v != option), flag] for option in modes),
            ]
        )
    for index, flags in enumerate(bad):
        out = root / str(index)
        invoke(
            [
                binary,
                "joint",
                "--source",
                source,
                "--donor",
                donor,
                "--out",
                out,
                *flags,
            ],
            root,
            2,
        )
        require(not out.exists(), flags)


def compact_guidance(binary, root):
    # The 65-tip triangle in frontier.py has three incompatible binary
    # characters after the singleton block menu. All three are needed by
    # the structural guide even when the proof needs only cover credit 2.
    root.mkdir()
    names = "abcdefghijklmnop"
    columns = [*names * 8, "ab", "ac", "ad"]
    labels = [*names, *(f"z{i}" for i in range(49))]
    source = load_fixture(
        root / "star.pb",
        b"A" * len(columns),
        patterns(labels, *columns),
        [tuple(labels)],
    )

    def trial(tag, *flags):
        out, result, events = run(
            binary, root, source, tag, "--proof-work", "1000000", *flags, rounds=1
        )
        fields(result, lower_bound=133, upper_bound=133)
        require(
            result["settings"].get("proof_keep_guide", False)
            == ("--proof-keep-guide" in flags),
            result,
        )
        initial, final = [e for e in events if e["event"] == "proof"]
        fields(initial, reason="incumbent", verified=True, guided=True, upper_bound=134)
        fields(final, reason="request", verified=True, upper_bound=133)
        if "--proof-keep-guide" in flags:
            fields(result, kept_guides=1)
            fields(final, kept_guide=False)
        h = receipt((out / initial["dir"] / "proof.txt").read_text())[0]
        return initial, h

    full, original = trial("full")
    plain, compact = trial("plain", "--proof-compact")
    keep, frozen = trial("keep", "--proof-compact", "--proof-keep-guide")
    fields(full, guide_method="structure", positive_sites=3)
    fields(plain, guide_method="multiblock", compact_cover=True)
    fields(keep, kept_guide=True, compact_cover=True, cover_credit=2)
    for k in ("guide_method", "guide_work", "positive_sites", "groups", "work"):
        require(keep[k] == full[k], (k, keep, full))
    require(original["structural_rows"] and original["weight_rows"], original)
    for h in (compact, frozen):
        fields(h, cover_floor=2, structural_rows=0, weight_rows=0, reprice_rows=0)
    require(keep["verify_work"] < full["verify_work"], keep)
    # Even though the producer spent its guidance work, the search cannot
    # consume a provisional guide after a capped verification.
    _, limited, events = run(
        binary,
        root,
        source,
        "short",
        "--proof-work",
        "1000000",
        "--proof-compact",
        "--proof-keep-guide",
        "--verify-total-work",
        "1",
        rounds=1,
        status="unresolved",
    )
    fields(limited, kept_guides=0, proofs=[])
    trial = next(e for e in events if e["event"] == "proof")
    fields(
        trial,
        compact_cover=True,
        verified=False,
        guide_work=keep["guide_work"],
        guided=False,
        kept_guide=False,
    )
    fields(next(e for e in events if e["event"] == "search"), guided=False)


def trajectory(binary, root, tag, data, *flags, rounds=2, work=STAGE, budget=BUDGET):
    case = root / tag
    case.mkdir()
    source, donor = write_inputs(case, data)
    return run(
        binary,
        case,
        source,
        "run",
        "--donor",
        donor,
        "--proof-work",
        "1000000",
        "--request-work",
        "2000000",
        "--route",
        "exchange",
        "--route-work",
        str(budget),
        "--access-work",
        str(work),
        "--access-request-only",
        "--access-screen",
        "--post-request",
        "single",
        *flags,
        status="bounded",
        rounds=rounds,
    )


def refresh(binary, root):
    root.mkdir()
    data = request_fixture()
    raw, reference, events = trajectory(binary, root, "ordinary", data)
    original = [e for e in events if e["event"] == "proof"]
    require("proof_refresh" not in reference["settings"], reference)

    def trial(tag, *flags, rounds=2):
        out, result, events = trajectory(
            binary, root, tag, data, "--proof-refresh", *flags, rounds=rounds
        )
        fields(result["settings"], proof_refresh=True)
        proofs = [e for e in events if e["event"] == "proof"]
        replacements = [e for e in proofs if e["reason"] != "prior" and e["refresh"]]
        fields(
            result,
            proof_refreshes=len(replacements),
            verified_refreshes=sum(p["verified"] for p in replacements),
        )
        for p in replacements:
            fields(
                p,
                guide_work=0,
                guided=False,
                grammar_work=0,
                grammar_cases=0,
                previous_lower_proof=result["lower_proof"],
            )
            if not p["verified"]:
                require(p["dir"] not in result["proofs"], p)
                continue
            folder = out / p["dir"]
            require(not (folder / "grammar.jsonl").exists(), p)
            header = receipt((folder / "proof.txt").read_text())[0]
            total, ua = check_literal(folder / "witness.pb", result)
            fields(
                header,
                proof_version=2,
                witness_pin_available=1,
                incumbent="witness",
                distinct_floor=23,
                lower_bound=23,
                upper_bound=total,
                actual_ua=ua,
                cover_floor=0,
                structural_rows=0,
                multiblock_rows=0,
                reprice_rows=0,
            )
            fields(p, lower_bound=23, upper_bound=total)
        if "fresh_proof_work" in result:
            billed = [p for p in proofs if p["reason"] != "prior"]
            fields(
                result,
                fresh_proof_work=sum(p["work"] + p["guide_work"] for p in billed),
                fresh_verify_work=sum(p["verify_work"] for p in billed),
            )
        return out, result, proofs

    out, summary, paid = trial("refresh")
    first = paid[0]
    fields(
        first,
        refresh=False,
        work=original[0]["work"],
        guide_work=original[0]["guide_work"],
    )
    fields(
        summary,
        lower_bound=43,
        upper_bound=64,
        lower_proof=first["dir"],
        upper_proof=paid[-1]["dir"],
    )
    require([p["upper_bound"] for p in paid] == [95, 89, 67, 65, 64], paid)
    require(
        all(
            p["refresh"] and p["verified"] and p["work"] < first["work"]
            for p in paid[1:]
        ),
        paid,
    )
    require(
        (out / "witness.pb").read_bytes() == (raw / "witness.pb").read_bytes(), summary
    )
    # Tying a prior upper bound still asks for ordinary lower discovery.
    _, _, (prior, tied, *later) = trial("prior", "--prior", out / first["dir"])
    fields(prior, reason="prior", work=0, verified=True)
    require("refresh" not in prior, prior)
    fields(tied, reason="incumbent", refresh=False, upper_bound=prior["upper_bound"])
    require(all(p["refresh"] for p in later), later)

    # At exactly the reserved production quantum, wait for the final
    # incumbent. One extra work unit begins a refresh but cannot finish it.
    edge = first["work"] + first["guide_work"] + 1_000_000
    for tag, production, verification, deferred in (
        ("room", edge + 100_000, 1_000_000, 0),
        ("reserve", edge, 1_000_000, 4),
        ("one", edge + 1, 1_000_000, 3),
        ("replay", edge + 100_000, 250_000, 4),
    ):
        _, result, attempts = trial(
            tag,
            "--proof-reserve",
            "--proof-total-work",
            str(production),
            "--verify-total-work",
            str(verification),
        )
        fields(result, proof_deferrals=deferred, lower_bound=43, upper_bound=64)
        require(
            result["fresh_proof_work"] <= production
            and result["fresh_verify_work"] <= verification,
            result,
        )
        if deferred:
            fields(
                attempts[-1],
                reason="final",
                refresh=True,
                verified=True,
                production_reserve=0,
                verification_reserve=0,
            )
        else:
            fields(
                attempts[1],
                refresh=True,
                proof_allowance=100_000,
                production_reserve=1_000_000,
            )
        if tag == "one":
            fields(attempts[1], refresh=True, verified=False, proof_allowance=1, work=1)
            fields(result, proof_refreshes=2, verified_refreshes=1)

    # Once one refresh succeeds, its measured cost is the minimum
    # allowance for another. Exercise production and replay separately.
    replay_edge = (5 * first["verify_work"] + 3) // 4 + first["verify_work"]
    for tag, production, verification in (
        ("paid-work", edge + 2 * paid[1]["work"] - 1, 1_000_000),
        ("paid-verify", edge + 100_000, replay_edge + paid[1]["verify_work"] + 1000),
    ):
        _, result, (_, initial, final) = trial(
            tag,
            "--proof-reserve",
            "--proof-total-work",
            str(production),
            "--verify-total-work",
            str(verification),
        )
        fields(initial, refresh=True, verified=True, upper_bound=89)
        fields(result, proof_deferrals=3, upper_bound=64)
        fields(final, reason="final", refresh=True, verified=True, upper_bound=64)

    # The last witness is slightly larger than its predecessor. Let the
    # predicted refresh start, then clip one unit off the actual cost.
    # The final retry must use the reserve even without a deferral.
    require(paid[-1]["work"] > paid[-2]["work"], paid)
    budget = edge + sum(p["work"] for p in paid[1:]) - 1
    _, result, retries = trial(
        "retry",
        "--proof-reserve",
        "--proof-total-work",
        str(budget),
        "--verify-total-work",
        "1000000",
    )
    fields(
        result,
        proof_deferrals=0,
        proof_refreshes=5,
        verified_refreshes=4,
        upper_bound=64,
    )
    fields(
        retries[-2], proof_allowance=paid[-1]["work"] - 1, refresh=True, verified=False
    )
    fields(
        retries[-1],
        reason="final",
        refresh=True,
        verified=True,
        candidate=retries[-2]["candidate"],
        production_reserve=0,
    )

    # Running out of verifier work leaves all improved literals outside
    # the proof interval even after the producer wrote fresh receipts.
    _, stopped, attempts = trial(
        "short", "--verify-total-work", str(first["verify_work"] + 1000)
    )
    fields(stopped, verified_refreshes=0, upper_bound=95, proofs=[first["dir"]])
    fields(stopped["best_checked"], TOTAL=64)
    require(all(p["refresh"] and not p["verified"] for p in attempts[1:]), attempts)

    # A refresh is an ordinary proof pinned to a particular witness.
    # Substituting another legal TREE on this basis invalidates the proof.
    folder = out / paid[-1]["dir"]
    (folder / "witness.pb").write_bytes(
        (out / first["dir"] / "witness.pb").read_bytes()
    )
    joint(
        binary,
        root / "refresh" / "0.pb",
        root / "forged",
        "--shared-grammar",
        "--proof-refresh",
        "--prior",
        folder,
        status="invalid",
    )


def refresh_guide(binary, root):
    root.mkdir()
    data = request_fixture()

    def trial(tag, replay_limit, production=2_000_000):
        out, result, events = trajectory(
            binary,
            root,
            tag,
            data,
            "--proof-refresh",
            "--proof-refresh-guide",
            "--proof-total-work",
            str(production),
            "--verify-total-work",
            str(replay_limit),
        )
        fields(result["settings"], proof_refresh=True, proof_refresh_guide=True)
        proofs = [e for e in events if e["event"] == "proof"]
        fields(
            result,
            fresh_proof_work=sum(p["work"] + p["guide_work"] for p in proofs),
            fresh_verify_work=sum(p["verify_work"] for p in proofs),
            refreshed_guides=sum(p["refreshed_guide"] for p in proofs),
        )
        require(
            result["fresh_proof_work"] <= production
            and result["fresh_verify_work"] <= replay_limit,
            result,
        )
        for p in proofs:
            require(p["guide_cache_work"] <= p["guide_work"] <= p["guide_allowance"], p)
            if not p["refreshed_guide"]:
                require("guide_origin" not in p, p)
        return out, result, proofs

    out, summary, proofs = trial("reprice", 1_000_000)
    first, *later = proofs
    fields(first, guide_cached=True, refresh=False, guide_method="structure")
    require(first["guide_cache_work"] and first["guide_cache_bytes"], first)
    fields(summary, lower_bound=43, upper_bound=64, refreshed_guides=4)
    # Replay the disjoint blocks from the original full proof on every
    # improved witness. All sites here are binary. A site has positive
    # priority iff both its singleton and its block have positive slack.
    _, rows = receipt((out / first["dir"] / "proof.txt").read_text())
    blocks = rows["topology_certify_structural_block"]
    sites = rows["topology_certify_structural_site"]
    require(sorted(s["site"] for s in sites) == list(range(1, 24)), sites)
    for p in proofs:
        tree = native(out / p["dir"] / "witness.pb")
        costs = Counter(i for _, _, _, edits in tree.edges for i, _ in edits)
        require(sum(costs.values()) == p["upper_bound"], p)
        active = 0
        for block in blocks:
            values = [costs[s["site"]] for s in sites if s["block"] == block["ordinal"]]
            if sum(values) > block["lower"]:
                active += sum(x > 1 for x in values)
        fields(
            p,
            verified=True,
            guided=True,
            guide_method="structure",
            groups=len(blocks),
            positive_sites=active,
        )
        if p["refresh"]:
            fields(
                p,
                guide_cached=False,
                refreshed_guide=True,
                guide_origin=first["dir"],
                lower_bound=23,
                grammar_work=0,
            )
    require(later[-1]["positive_sites"] != first["positive_sites"], proofs)

    # Even a complete cache is advisory. Exhausted replay cannot authorize
    # the proposed guide or improve the independently certified upper bound.
    _, capped, (source, *stopped) = trial("capped", first["verify_work"] + 1000)
    fields(source, guide_cached=True)
    fields(capped, refreshed_guides=0, verified_refreshes=0, upper_bound=95)
    require(stopped and all(not p["guided"] for p in stopped), stopped)

    # Give the next refresh enough work for its witness but none for
    # repricing. The previous priorities must not follow the new owner.
    budget = first["work"] + first["guide_work"] + later[0]["work"]
    _, bare, (_, changed) = trial("no-priority", 1_000_000, production=budget)
    fields(bare, fresh_proof_work=budget, refreshed_guides=0, upper_bound=89)
    fields(
        changed,
        verified=True,
        refresh=True,
        guide_allowance=0,
        guide_work=0,
        guided=False,
        refreshed_guide=False,
    )


def repeated_fixture():
    # Two more binary characters make a second singleton profitable
    # after a full intervening quote with no useful contact.
    trees, leaves, reference = request_fixture()
    extra = patterns(leaves, "abdgijs", "fh")
    return trees, {k: v + extra[k] for k, v in leaves.items()}, reference + b"AA"


def singleton_oracle(out, event, data):
    """Expand the committed grammar independently at each request barrier."""
    trace = json.loads((out / event["trace"]).read_bytes())
    trees = shapes(out / event["snapshot"] / "source.pb")
    oracle = Oracle(trees, *data[1:])
    rows = [
        (cost, len(m), m, root)
        for root, m, cost, _ in oracle.prices.values()
        if len(m) <= 1
    ]
    winners = [min(t for t in rows if t[1] <= d) for d in (0, 1)]
    curve = [v for v, _, _, _ in winners]
    fields(event, roots=len(oracle.roots), marks=oracle.counts[1], curve=curve)
    fields(trace, singleton=True, screened=True, mode="single")
    envelope = trace["envelope"]
    fields(
        envelope,
        curve=curve,
        supports=[list(m) for _, _, m, _ in winners],
        winners=[r for _, _, _, r in winners],
        pairs=[],
        priced=0,
    )
    require(len(envelope["ties"]) == 2, envelope)
    for contact, cost in zip(trace["contacts"], envelope["single"], strict=True):
        if contact["status"] == "missing":
            ids = (contact["mark"],)
            expected = min(value for value, _, m, _ in rows if not m or m == ids)
            require(expected == cost, (contact, cost, expected))
    for root in trace["roots"]:
        conditional = [
            min(c for c, n, _, r in rows if r == root["root"] and n <= d)
            for d in (0, 1)
        ]
        if root["censored"]:
            conditional[1] = None
        fields(root, curve=conditional, priced=0, pairs=[])
        require(len(root["margin"]) == len(root["supports"]) == 2, root)
    winner = trace["selected"]
    path = out / f"access-{event['id']:06}.pb"
    expected = curve[1] < min(curve[0], event["incumbent"])
    fields(event, verified=expected, eligible=expected)
    require(bool(winner) == path.exists() == expected, event)
    if expected:
        _, marks, _ = oracle.witness(path, *data[1:], winner)
        fields(event, total=curve[1], actual_ua=winner["ua"], selected=list(marks))
    if event["incremental"]:
        stats = trace["incremental"]
        for key in (
            "reused_nodes",
            "reused_rows",
            "reused_roots",
            "invalidated",
            "cache_bytes",
            "cache_work",
        ):
            require(stats[key] == event[key], (key, stats, event))
        require(
            stats["reused_nodes"] + stats["invalidated"] == oracle.counts[0]
            and stats["reused_nodes"] <= stats["reused_rows"] <= event["rows"]
            and stats["reused_roots"] <= event["roots"]
            and 0 < stats["cache_work"] <= event["chart_work"] + event["screen_work"],
            event,
        )
    else:
        require("incremental" not in trace and "cache_work" not in event, event)
    return trace


def singles(binary, root):
    root.mkdir()
    data = repeated_fixture()

    def compare(tag, *, incremental, rounds=4, work=STAGE, panel=32, budget=BUDGET):
        mode = "--access-incremental" if incremental else "--access-singleton"
        out, result, events = trajectory(
            binary,
            root,
            tag,
            data,
            mode,
            "--access-panel",
            str(panel),
            rounds=rounds,
            work=work,
            budget=budget,
        )
        fields(
            result["settings"], access_singleton=True, access_incremental=incremental
        )
        spent = 0
        calls = []
        receipts = []
        prior = False
        for e in events:
            if e["event"] not in (
                "route",
                "exchange",
                "request",
                "condition",
                "access",
            ):
                continue
            left = budget - spent
            spent += e["work"]
            require(spent <= budget, e)
            if e["event"] != "access":
                continue
            fields(
                e,
                id=len(calls),
                stage="request",
                mode="single",
                screened=True,
                singleton=True,
                incremental=incremental,
                prior=prior,
                allowance=min(left, work),
                remaining=budget - spent,
            )
            require(e["work"] <= e["allowance"], e)
            calls.append(e)
            prior = e["complete"]
            if e["complete"]:
                receipts.append(singleton_oracle(out, e, data))
            else:
                fields(e, verified=False, eligible=False, total=None, actual_ua=None)
                require(
                    "trace" not in e and not list(out.glob(f"access-{e['id']:06}.*")), e
                )
        fields(
            result,
            route_work=spent,
            access_calls=len(calls),
            access_work=sum(e["work"] for e in calls),
            post_repairs=sum(e["verified"] for e in calls),
        )
        return out, result, calls, receipts

    base, normal, baseline, cold = compare("cold", incremental=False)
    out, summary, calls, cached = compare("cache", incremental=True)
    fields(summary, post_repairs=2, lower_bound=normal["lower_bound"], upper_bound=62)
    require([e["total"] for e in calls] == [73, None, 62, None], calls)
    require(
        (base / "witness.pb").read_bytes() == (out / "witness.pb").read_bytes(), summary
    )
    for a, b, raw, hit in zip(cold, cached, baseline, calls, strict=True):
        for key in ("catalog", "contacts", "envelope", "roots", "selected"):
            require(a[key] == b[key], (key, a[key], b[key]))
        if hit["verified"]:
            file = f"access-{raw['id']:06}.pb"
            require((base / file).read_bytes() == (out / file).read_bytes(), hit)
    fields(calls[0], reused_rows=0, reused_nodes=0, reused_roots=0)
    require(all(e["cache_bytes"] > 0 for e in calls), calls)
    require(any(e["reused_nodes"] and e["invalidated"] for e in calls[1:]), calls)
    require(any(e["reused_roots"] for e in calls[1:]), calls)
    require(summary["access_work"] < normal["access_work"], (summary, normal))
    # Leave one unit less than the cost of the full third observation.
    # The optional copy yields to publication of the improving witness.
    budget = BUDGET - calls[2]["remaining"] - 1
    tight, saved, charged, _ = compare(
        "skip-copy", incremental=True, rounds=3, budget=budget
    )
    released = charged[-1]
    fields(
        released,
        round=2,
        allowance=calls[2]["work"] - 1,
        total=62,
        cache_bytes=0,
        verified=True,
        prior=True,
    )
    fields(saved, post_repairs=2)
    require(released["reused_nodes"] and released["work"] < calls[2]["work"], released)
    require(
        (tight / "access-000002.pb").read_bytes()
        == (out / "access-000002.pb").read_bytes(),
        released,
    )
    # Cut into actual publication even after skipping the next copy.
    budget = BUDGET - calls[2]["remaining"] - calls[2]["work"] + released["work"] - 1
    _, limited, capped, _ = compare(
        "reuse-limit", incremental=True, rounds=3, budget=budget
    )
    last = capped[-1]
    fields(
        last,
        round=2,
        allowance=released["work"] - 1,
        complete=False,
        verified=False,
        prior=True,
    )
    require(last["reused_nodes"] and last["publication_work"], last)
    fields(limited, post_repairs=1)
    # The panel controls diagnostics only. Price and admit mark 6 even
    # when only marks 0 and 1 appear in the visible panel.
    _, _, (outside,), _ = compare("small", incremental=True, rounds=1, panel=2)
    fields(outside, selected=[6], total=73)
    # Skipping the first copy preserves panel history but leaves no chart
    # to reuse on the next request.
    _, _, (initial, second), _ = compare(
        "no-bank", incremental=True, rounds=2, work=calls[0]["work"] - 1
    )
    fields(initial, cache_bytes=0, verified=True, total=73)
    fields(second, prior=True, reused_nodes=0, reused_rows=0, reused_roots=0)
    for cap in (1, initial["work"] - 1):
        _, _, stopped, _ = compare(
            f"limited-{cap}", incremental=True, rounds=2, work=cap
        )
        fields(stopped[0], complete=False)
        require(all(not e["prior"] and not e["reused_rows"] for e in stopped), stopped)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(prefix="joint-realize-") as directory:
        root, binary = Path(directory), Path(sys.argv[1]).resolve(strict=True)
        invalid(binary, root / "bad")
        compact_guidance(binary, root / "guide")
        refresh(binary, root / "refresh")
        refresh_guide(binary, root / "cached-guide")
        singles(binary, root / "single")
    print("verified refresh, retained guide and incremental singleton tests passed")
