"""Public novelty gates, compact cover proofs and long shared schedules."""

import json
import sys
import tempfile
from collections import Counter
from pathlib import Path

from access import delayed, request_fixture
from grammar_joint_cli import shapes
from joint_cli import invoke, joint, replay
from joint_g4 import run
from rank import BUDGET, fields, planted
from repl import load_fixture, receipt, require
from replay import native
from root_expand import splitmix, write_inputs
from root_repair import Oracle, edges, ordered, partition, patterns
from wait import neutral

ACCESS = 5_000_000


def catalog(*paths):
    """Expand tiny snapshots before comparing the actual named productions."""
    trees = [ordered(t) for path in paths for t in shapes(path)]
    roots = {partition(tree) for tree in trees}
    history = {edge for tree in trees for edge in edges(tree)}
    rules = roots | {child for _, _, child in history}
    return roots, rules, history


def closure(rules):
    covers = {r: tuple(sorted(k for slot in r for k in slot)) for r in rules}
    return {
        (p, j, c)
        for p in rules
        for j, v in enumerate(p)
        for c in rules
        if v == covers[c]
    }


def exact_gate(out, profiles, exchange, gate):
    roots, rules, _ = catalog(
        out / exchange["snapshot"] / "source.pb",
        out / profiles[exchange["candidate"]]["file"],
        out / "donor-000000.pb",
    )
    current, productions, installed = catalog(out / gate["snapshot"] / "source.pb")
    # The unrestricted exchange has already considered every compatible
    # pair among its rules. Subtract the now installed alternatives too.
    missing = closure(rules | productions) - closure(rules) - installed
    fields(
        gate,
        new_rules=len(productions - rules),
        new_roots=len(current - roots),
        opportunities=len(missing),
        novel=bool(productions - rules),
    )


def changes(out, profile):
    graph = native(out / profile["file"])
    counts = Counter(i for _, _, _, edits in graph.edges for i, _ in edits)
    require(sum(counts.values()) == profile["total"], profile)
    return counts


def draw(result, request):
    def mix(x):
        return splitmix(x - 0x9E3779B97F4A7C15)

    return (
        mix(
            int(result["observations_sha256"][:16], 16)
            ^ result["settings"]["seed"]
            ^ mix(request + 1)
        )
        % 1_000_000
    )


def invalid(binary, root):
    root.mkdir()
    src, donor = write_inputs(root, request_fixture())
    shared = ["--shared-grammar", "--rounds", "1"]
    fixed = [*shared, "--route-work", "100000", "--route", "exchange"]
    modes = ["--access-work", "10000", "--access-screen", "--access-request-only"]
    ready = [*fixed, *modes, "--post-request", "single"]
    gate = ["--access-gate", "novelty"]
    bad = [
        ["--shared-grammar", "--rounds", "17"],
        ["--rounds", "9"],
        ["--proof-compact"],
        [*shared, "--proof-compact", "--proof-compact"],
        [*fixed, *gate],
        [*fixed, "--access-gate", "loss"],
        [*fixed, *modes, *gate],
        [*fixed, *modes, "--post-request", "pair", *gate],
        [*ready, "--access-gate", "other"],
        [*ready, "--access-explore", "1"],
        [*ready, *gate, *gate],
        *([*ready, *gate, "--access-explore", n] for n in ("0", "-1", "1000001")),
        *(
            [*(v for v in ready if v != missing), *gate]
            for missing in ("--access-screen", "--access-request-only")
        ),
        *(
            [arm if v == "exchange" else v for v in ready] + gate
            for arm in ("abstain", "wide")
        ),
    ]
    for i, flags in enumerate(bad):
        out = root / f"bad{i}"
        invoke(
            [binary, "joint", "--source", src, "--out", out, "--donor", donor, *flags],
            root,
            2,
        )
        require(not out.exists(), flags)


def exercise(
    binary,
    root,
    name,
    data,
    *,
    rounds=1,
    seed=799403361,
    explore=None,
    gate="novelty",
    work=ACCESS,
    budget=BUDGET,
    options=(),
):
    case = root / name
    case.mkdir()
    source, donor = write_inputs(case, data)
    extra = ["--access-gate", gate] if gate else []
    if explore is not None:
        extra.extend(["--access-explore", str(explore)])
    out, result, events = run(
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
        "--seed",
        str(seed),
        *extra,
        *options,
        status="bounded",
        rounds=rounds,
    )
    cfg = result["settings"]
    fields(
        cfg,
        route="exchange",
        rounds=rounds,
        access_work=work,
        access_rounds=rounds,
        access_screen=True,
        access_request_only=True,
        post_request="single",
    )
    if gate:
        fields(cfg, access_gate=gate, access_explore=explore or 0)
    else:
        require("access_gate" not in cfg, cfg)
    gates, calls, exchanges, profiles, requests = [], [], {}, {}, {}
    spent = 0
    for e in events:
        kind = e["event"]
        if kind == "profile":
            profiles[e["index"]] = e
        if kind not in (
            "route",
            "exchange",
            "request",
            "condition",
            "access_gate",
            "access",
        ):
            continue
        left = budget - spent
        spent += e["work"]
        require(spent <= budget, e)
        if kind == "route":
            fields(e, budget=left)
        if kind == "exchange":
            fields(e, allowance=left)
            exchanges[e["route"]] = e
            if gate == "loss":
                require(not e.get("novelty_work") and not e.get("novelty_valid"), e)
            elif gate:
                require(e["novelty_work"] <= e["work"], e)
        if kind == "request":
            requests[e["id"]] = e
        if kind == "access_gate":
            fields(
                e,
                id=len(gates),
                scope="advisory",
                mode=gate,
                route=e["round"],
                allowance=min(work, left),
                remaining=budget - spent,
                draw=draw(result, e["request"]),
            )
            require(e["work"] <= e["allowance"], e)
            request = requests[e["request"]]
            fields(request, route=e["route"], candidate=e["prior_candidate"])
            if gate == "loss":
                fields(
                    e,
                    new_rules=0,
                    new_roots=0,
                    opportunities=0,
                    novel=False,
                    work=min(12, e["allowance"]) + e["profile_work"],
                )
            elif e["complete"]:
                exchange = exchanges[e["route"]]
                require(
                    exchange["novelty_valid"] and exchange["novelty_work"] > 0, exchange
                )
                exact_gate(out, profiles, exchange, e)
            if e["complete"]:
                before = changes(out, profiles[request["candidate"]])
                after = changes(out, profiles[e["candidate"]])
                lost = sum((after - before).values())
                gained = sum((before - after).values())
                require(e["profile_work"] <= e["work"], e)
                structural = e["novel"] and bool(e["new_roots"] or e["opportunities"])
                qualifies = structural
                if gate == "loss":
                    fields(e, lost=lost, gained=gained, stop="complete")
                    qualifies = lost >= 4
                elif gate == "transfer":
                    fields(e, lost=lost, gained=gained)
                    qualifies &= lost >= max(1, e["opportunities"])
                else:
                    fields(e, lost=0, gained=0, profile_work=0)
                sample = (
                    e["work"] < e["allowance"]
                    and not qualifies
                    and e["draw"] < (explore or 0)
                )
                fields(
                    e,
                    explore=sample,
                    buy=e["work"] < e["allowance"] and (qualifies or sample),
                )
                if gate == "loss" and e["work"] < e["allowance"]:
                    reason = (
                        "loss" if qualifies else "explore" if sample else "low_transfer"
                    )
                    fields(e, reason=reason)
            else:
                fields(e, explore=False, buy=e["work"] < e["allowance"])
            gates.append(e)
        if kind == "access":
            fields(e, id=len(calls), stage="request", remaining=budget - spent)
            if gate:
                decision = gates[-1]
                require(decision["buy"], decision)
                fields(
                    e,
                    allowance=min(work - decision["work"], left),
                    request=decision["request"],
                    snapshot=decision["snapshot"],
                    candidate=decision["candidate"],
                    generation=decision["generation"],
                )
            require(e["work"] <= e["allowance"], e)
            path = out / f"access-{e['id']:06}.pb"
            require(path.exists() == e["verified"], e)
            if e["verified"]:
                basis = list(shapes(out / e["snapshot"] / "source.pb"))
                checked = Oracle(basis, *data[1:])
                _, marks, _ = checked.witness(
                    path, *data[1:], {"total": e["total"], "ua": e["actual_ua"]}
                )
                require(len(marks) == 1 and list(marks) == e["selected"], e)
            calls.append(e)
    fields(
        result,
        route_work=spent,
        route_remaining=budget - spent,
        access_calls=len(calls),
        access_work=sum(c["work"] for c in calls),
        exchange_work=sum(c["work"] for c in exchanges.values()),
    )
    if gate:
        fields(
            result,
            access_gates=len(gates),
            access_gate_work=sum(g["work"] for g in gates),
            access_buys=sum(g["buy"] for g in gates),
            access_explorations=sum(g["explore"] for g in gates),
            novelty_work=sum(v.get("novelty_work", 0) for v in exchanges.values()),
        )
    return out, result, gates, calls


def controls(binary, root):
    data = request_fixture()
    raw, original, _, _ = exercise(binary, root, "ungated", data, gate=None)
    out, summary, (decision,), (call,) = exercise(binary, root, "novel", data)
    fields(
        decision,
        complete=True,
        novel=True,
        new_rules=3,
        new_roots=1,
        opportunities=3,
        reason="novelty",
        buy=True,
        explore=False,
    )
    fields(call, verified=True, incumbent=67, total=65)
    fields(summary, post_repairs=1, upper_bound=original["upper_bound"])
    require(
        (out / "access-000000.pb").read_bytes()
        == (raw / "access-000000.pb").read_bytes(),
        decision,
    )

    # This request improved 22 changes with no original-site losses. A
    # transfer-only policy misses the profitable 67 to 65 repair. Verify
    # the exact strict sampling boundary that recovers this missed offer.
    threshold = decision["draw"]
    require(0 < threshold < 999999, decision)
    _, skipped, (loss,), calls = exercise(binary, root, "loss", data, gate="loss")
    fields(loss, draw=threshold, reason="low_transfer", lost=0, gained=22, buy=False)
    fields(skipped, novelty_work=0, exchange_work=original["exchange_work"])
    require(not calls, calls)
    for ppm, buy in (
        (1, False),
        (threshold, False),
        (threshold + 1, True),
        (1000000, True),
    ):
        folder, result, (gate,), quotes = exercise(
            binary, root, "sample-" + str(ppm), data, gate="transfer", explore=ppm
        )
        fields(
            gate,
            complete=True,
            novel=True,
            draw=threshold,
            explore=buy,
            buy=buy,
            lost=0,
            gained=22,
            reason="explore" if buy else "low_transfer",
        )
        fields(result, access_calls=int(buy), post_repairs=int(buy))
        if buy:
            (offer,) = quotes
            fields(offer, total=65, verified=True)
        else:
            fields(result, access_work=0)
            require(not list(folder.glob("access-*.pb")), folder)

    # Buying the chart can still return no improving singleton.
    _, _, (gate,), (call,) = exercise(binary, root, "no-gain", planted(bonus=2))
    fields(gate, novel=True, buy=True)
    fields(call, eligible=False, complete=True)
    for data, tag in ((neutral(), "idle"), (delayed(), "flat")):
        _, result, (gate,), quotes = exercise(binary, root, tag, data)
        fields(
            gate, complete=True, new_roots=0, new_rules=0, opportunities=0, buy=False
        )
        require(not quotes and not result["access_work"], result)


def caps(binary, root):
    data = request_fixture()
    sample = {"gate": "transfer", "explore": 1_000_000}
    _, _, (decision,), (call,) = exercise(binary, root, "size", data, **sample)
    used = decision["work"] + call["work"]
    # Leave enough work to decide, then cut off the checked publication.
    out, result, (gate,), (attempt,) = exercise(
        binary, root, "short", data, work=used - 1, **sample
    )
    fields(gate, buy=True, complete=True)
    fields(attempt, eligible=False, verified=False, complete=False)
    require(not list(out.glob("access-*.pb")) and result["post_repairs"] == 0, result)
    _, _, (early,), remaining = exercise(binary, root, "tiny", data, work=1)
    fields(
        early,
        complete=False,
        stop="decision_limit",
        reason="work_cap",
        work=1,
        buy=False,
    )
    require(all(not e["verified"] for e in remaining), remaining)
    # A structural comparison can stop before spending all its allowance.
    # Honor the residual quote without counting it as random exploration.
    _, _, (fallback,), (quote,) = exercise(
        binary, root, "fallback", data, work=1300, **sample
    )
    fields(fallback, complete=False, reason="unavailable", buy=True, explore=False)
    fields(quote, complete=False, verified=False)
    _, _, (loss,), calls = exercise(
        binary, root, "loss-cap", data, gate="loss", work=14, explore=1_000_000
    )
    fields(loss, complete=False, stop="profile_limit", profile_work=2, buy=False)
    require(not calls, calls)
    # Truncate just the final profile entry, then allow the exact comparison
    # with zero remaining work. Neither case can pay for a sampled quote.
    for gap in (1, 0):
        _, summary, (check,), calls = exercise(
            binary, root, f"profile-{gap}", data, work=decision["work"] - gap, **sample
        )
        fields(
            check,
            complete=not gap,
            stop="profile_limit" if gap else "complete",
            reason="work_cap",
            buy=False,
            explore=False,
            profile_work=decision["profile_work"] - gap,
        )
        fields(summary, access_explorations=0, access_work=0)
        require(not calls, calls)
    # The lifetime route budget limits gate work even with a large local
    # stage cap. No following producer can exceed that remaining allowance.
    prefix = BUDGET - decision["remaining"] - decision["work"]
    _, limited, (late,), _ = exercise(binary, root, "lifetime", data, budget=prefix + 1)
    fields(
        late,
        allowance=1,
        complete=False,
        stop="decision_limit",
        reason="work_cap",
        work=1,
        buy=False,
    )
    require(limited["route_work"] <= prefix + 1, limited)


def compact_cover(binary, root):
    # Sixteen frequent, mutually compatible singleton columns occupy the
    # block screen. The final three columns conflict pairwise, so at most
    # one costs one change. The ab cherry attains the exact 131 + 2 floor.
    names = "abcdefghijklmnop"
    columns = [*names * 8, "ab", "ac", "ad"]
    reference = b"A" * len(columns)
    all_names = [*names, *(f"z{i}" for i in range(49))]

    def tree(file, labels, shape):
        return load_fixture(root / file, reference, patterns(labels, *columns), [shape])

    source = tree("star.pb", all_names, tuple(all_names))
    resolved = tree("cherry.pb", all_names, (("a", "b"), *all_names[2:]))
    small = tree("small.pb", names, tuple(names))

    def produce(tag, *extra, src=source, work=1_000_000, status="bounded"):
        out, result, events = run(
            binary, root, src, tag, "--proof-work", str(work), *extra, status=status
        )
        proofs = [e for e in events if e["event"] == "proof"]
        if "--proof-compact" in extra:
            fields(result["settings"], proof_compact=True)
        else:
            require("proof_compact" not in result["settings"], result)
            require(all("compact_cover" not in p for p in proofs), proofs)
        if status != "unresolved":
            fields(result, lower_bound=133, upper_bound=133 if src == resolved else 134)
        return out, proofs

    def header(folder, proof):
        return receipt((folder / proof["dir"] / "proof.txt").read_text())[0]

    base, (normal,) = produce("normal")
    short, (compact,) = produce("compact", "--proof-compact")
    original = header(base, normal)
    reduced = header(short, compact)
    fields(original, distinct_floor=131, cover_floor=0)
    fields(
        compact,
        compact_cover=True,
        cover_credit=2,
        work=normal["work"],
        omitted_cutoffs=original["reprice_rows"],
        omitted_clauses=original["structural_clause_rows"],
        omitted_weights=original["weight_rows"],
    )
    fields(
        reduced,
        distinct_floor=131,
        cover_floor=2,
        lower_bound=133,
        reprice_rows=0,
        structural_clause_rows=0,
        weight_rows=0,
    )
    for label in ("omitted_cutoffs", "omitted_clauses", "omitted_weights"):
        require(compact[label] > 0, compact)
    require(compact["verify_work"] < normal["verify_work"], compact)
    # At equal replay work only the reduced proof now fits.
    cap = str((compact["verify_work"] + normal["verify_work"]) // 2)
    _, (failed,) = produce(
        "full-short", "--verify-total-work", cap, status="unresolved"
    )
    fields(failed, verified=False)
    _, (verified,) = produce("fit", "--proof-compact", "--verify-total-work", cap)
    fields(verified, compact_cover=True, verified=True)

    # Preserve the unmodified prior even when a new proof on the same
    # basis qualifies for compaction. Check the original bytes as well.
    prior = base / normal["dir"]
    imported, (saved, fresh) = produce("import", "--proof-compact", "--prior", prior)
    fields(saved, reason="prior", verified=True)
    require("compact_cover" not in saved, saved)
    require(
        (prior / "proof.txt").read_bytes()
        == (imported / saved["dir"] / "proof.txt").read_bytes(),
        saved,
    )
    fields(fresh, compact_cover=True, cover_credit=2)
    _, (closed,) = produce("closed", "--proof-compact", src=resolved, status="optimal")
    fields(closed, compact_cover=True, cover_credit=2)
    # With refinement evidence, or when the cheap cover was already
    # complete, the normal proof still goes to replay intact.
    for name, src, work in (("refined", small, 1_000_000), ("paid", source, 8_000_000)):
        out, (event,) = produce(name, "--proof-compact", src=src, work=work)
        fields(
            event,
            compact_cover=False,
            cover_credit=0,
            omitted_cutoffs=0,
            omitted_weights=0,
            omitted_clauses=0,
        )
        h = header(out, event)
        require(h["refinement_rows"] if src == small else h["cover_floor"] == 2, h)

    # Pretend all three incompatible columns pay an extra change. An
    # independently checked proof cannot close the remaining gap this way.
    folder = short / compact["dir"]
    file = folder / "proof.txt"
    first, body = file.read_text().split("\n", 1)
    first = (
        first.replace("cover_floor=2", "cover_floor=3")
        .replace("lower_bound=133", "lower_bound=134")
        .replace("gap=1", "gap=0")
        .replace("globally_optimal=0", "globally_optimal=1")
        .replace("status=bounded", "status=optimal")
    )
    file.write_text(first + "\n" + body)
    joint(
        binary,
        source,
        root / "forged",
        "--shared-grammar",
        "--proof-compact",
        "--prior",
        folder,
        status="invalid",
    )


def long_run(binary, root):
    # Include real requests beyond the original eight-round capacity and
    # compare the final checked tree and proof against unrestricted pricing.
    data = request_fixture()
    opts = (
        "--proof-reserve",
        "--proof-total-work",
        "3500000",
        "--verify-total-work",
        "1000000",
    )
    first, baseline, _, _ = exercise(
        binary, root, "before", data, gate=None, rounds=16, options=opts
    )
    out, summary, gates, quotes = exercise(
        binary,
        root,
        "after",
        data,
        rounds=16,
        options=opts,
        gate="transfer",
        explore=110000,
    )
    fields(
        summary,
        searches=16,
        routes=16,
        upper_bound=baseline["upper_bound"],
        lower_bound=baseline["lower_bound"],
    )
    require(any(e["round"] >= 8 for e in gates) and len(gates) > len(quotes) > 0, gates)
    require(
        {"explore", "transfer", "no_opportunity"} <= {e["reason"] for e in gates}, gates
    )
    require(
        (first / "witness.pb").read_bytes() == (out / "witness.pb").read_bytes(),
        summary,
    )
    # Pay for a missed repair in the first round, then trigger on actual
    # original-site losses without constructing the structural index.
    _, measured, loss, offers = exercise(
        binary,
        root,
        "loss-audit",
        data,
        rounds=4,
        options=opts,
        gate="loss",
        explore=110000,
    )
    fields(measured, novelty_work=0)
    require({"explore", "loss", "low_transfer"} <= {g["reason"] for g in loss}, loss)
    fields(offers[0], verified=True, total=65)
    # A producer's gate report is advisory. It must not strengthen replay.
    path = out / "LEDGER.jsonl"
    rows = list(map(json.loads, path.read_bytes().splitlines()))
    gate = next(e for e in rows if e["event"] == "access_gate")
    gate.update(new_roots=10**9, lost=10**9)
    path.write_text("".join(json.dumps(e) + "\n" for e in rows))
    replay(binary, out, summary)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(prefix="joint-frontier-") as directory:
        root, binary = Path(directory), Path(sys.argv[1]).resolve(strict=True)
        invalid(binary, root / "bad")
        compact_cover(binary, root)
        controls(binary, root)
        caps(binary, root)
        long_run(binary, root)
    print("novelty gates, paid exploration, compact covers and long replay passed")
