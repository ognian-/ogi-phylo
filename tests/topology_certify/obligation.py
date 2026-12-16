"""Public lifetime proof accounting and paired scheduling of remaining obligations."""

import json
import sys
import tempfile
from fractions import Fraction
from pathlib import Path

from access import request_fixture
from grammar_joint_cli import instance
from joint_cli import invoke, joint, replay
from joint_g4 import run
from rank import BUDGET, fields, planted
from repl import require
from replay import native
from root_expand import splitmix, write_inputs

MAX = 2**64 - 1
ROOM = 20_000_000


def account(summary, events):
    """Reconstruct both pools, counting attempted work even on failed proof calls."""
    cfg = summary["settings"]
    production = cfg.get("proof_total_work", MAX)
    verification = cfg.get("verify_total_work", MAX)
    used = checked = skipped = 0
    reserve = cfg.get("proof_reserve", False)
    deferred = max_verified = finals = 0
    calls = []
    for e in events:
        if e["event"] == "proof_skip":
            skipped += 1
            if used == production or checked == verification:
                stop = "proof_total_work" if used == production else "verify_total_work"
            else:
                stop = "verify_preflight"
                allowance = min(verification - checked, cfg["verify_work"])
                require(
                    cfg["proof_preflight"] and 0 < allowance < e["minimum_verify_work"],
                    e,
                )
                fields(e, verify_allowance=allowance)
            fields(
                e,
                stop=stop,
                fresh_proof_work=used,
                fresh_verify_work=checked,
            )
            require("dir" not in e and e["candidate"] is not None, e)
            continue
        if e["event"] not in ("proof", "proof_defer"):
            continue
        if e.get("format") == "g4-v1" or e["reason"] == "prior":
            require("fresh_proof_work" not in e and "fresh_verify_work" not in e, e)
            continue
        require(used < production and checked < verification, e)
        spend = production - used
        replay_left = verification - checked
        require(not finals, e)
        if reserve:
            final = e["reason"] == "final"
            hold = verify_hold = 0
            if calls and not final:
                hold = cfg["proof_work"]
                verify_hold = min(
                    cfg["verify_work"], max(1, (5 * max_verified + 3) // 4)
                )
            fields(e, production_reserve=hold, verification_reserve=verify_hold)
            floor = e.get("minimum_verify_work", 0)
            if floor:
                require(
                    cfg["proof_preflight"] and 0 < replay_left - verify_hold < floor, e
                )
                fields(e, verify_allowance=replay_left - verify_hold)
            if spend < 2 * hold or replay_left < 2 * verify_hold or floor:
                deferred += 1
                fields(
                    e,
                    event="proof_defer",
                    stop="production_reserve"
                    if spend < 2 * hold
                    else "verification_reserve",
                    fresh_proof_work=used,
                    fresh_verify_work=checked,
                )
                require(e["candidate"] is not None and "dir" not in e, e)
                continue
            if final:
                require(
                    deferred and e["candidate"] == summary["best_checked"]["candidate"],
                    e,
                )
                fields(e, guide_work=0)
                finals += 1
            spend -= hold
            replay_left -= verify_hold
        fields(
            e,
            event="proof",
            proof_allowance=min(spend, cfg["proof_work"]),
            verify_allowance=min(replay_left, cfg["verify_work"]),
            guide_allowance=min(spend - e["work"], 2_000_000_000),
        )
        max_verified = max(max_verified, e["verify_work"])
        for charge in ("work", "guide_work", "verify_work"):
            allowance = (
                "proof_allowance"
                if charge == "work"
                else charge.replace("work", "allowance")
            )
            require(e[charge] <= e[allowance], (charge, e))
        used += e["work"] + e["guide_work"]
        checked += e["verify_work"]
        fields(e, fresh_proof_work=used, fresh_verify_work=checked)
        calls.append(e)
    fields(
        summary, fresh_proof_work=used, fresh_verify_work=checked, proof_skips=skipped
    )
    if reserve:
        fields(summary, proof_deferrals=deferred)
        require(finals == int(bool(deferred)), summary)
    require(used <= production and checked <= verification, summary)
    certified = [e["dir"] for e in events if e["event"] == "proof" and e["verified"]]
    require(certified == summary["proofs"], summary)
    return calls


def trajectory(binary, root):
    root.mkdir()
    source, donor = write_inputs(root, request_fixture())

    def exercise(
        name,
        *,
        production=None,
        verification=None,
        status="bounded",
        reserve=False,
        preflight=False,
    ):
        args = ["--proof-reserve"] if reserve else []
        if preflight:
            args.append("--proof-preflight")
        if production is not None:
            args.extend(["--proof-total-work", str(production)])
        if verification is not None:
            args.extend(["--verify-total-work", str(verification)])
        out, summary, events = run(
            binary,
            root,
            source,
            name,
            "--donor",
            donor,
            "--proof-work",
            "1000000",
            "--verify-work",
            "2000000",
            "--route",
            "exchange",
            "--route-work",
            str(BUDGET),
            "--request-work",
            "2000000",
            "--access-work",
            "5000000",
            "--access-request-only",
            "--post-request",
            "single",
            *args,
            status=status,
            rounds=2,
        )
        cfg = summary["settings"]
        require(
            cfg.get("proof_total_work") == production
            and cfg.get("verify_total_work") == verification
            and cfg.get("proof_reserve", False) == reserve
            and cfg.get("proof_preflight", False) == preflight,
            cfg,
        )
        if args:
            proofs = account(summary, events)
        else:
            require(
                "fresh_proof_work" not in summary
                and "fresh_verify_work" not in summary,
                summary,
            )
            proofs = [e for e in events if e["event"] == "proof"]
        return out, summary, proofs

    raw, original, before = exercise("raw")
    out, summary, calls = exercise("ample", production=ROOM, verification=ROOM)
    require(
        (out / "witness.pb").read_bytes() == (raw / "witness.pb").read_bytes(), summary
    )
    fields(
        summary,
        proof_skips=0,
        post_repairs=1,
        lower_bound=original["lower_bound"],
        upper_bound=64,
    )
    require(
        [e["reason"] for e in calls]
        == ["incumbent", "exchange", "request", "post_request", "exchange"],
        calls,
    )
    require([e["upper_bound"] for e in calls] == [95, 89, 67, 65, 64], calls)
    for probe, reference in zip(calls, before, strict=True):
        fields(
            probe,
            verified=True,
            work=reference["work"],
            guide_work=reference["guide_work"],
        )
    first = calls[0]
    require(first["guide_work"] > 0 and first["verify_work"] > 1, first)
    # The work floor is necessary only. Equality permits a real attempt,
    # while one unit less prevents even the first receipt from being written.
    floor = 257 + 6 * len(native(source).reference)
    for budget in (floor - 1, floor):
        run_dir, unresolved, probes = exercise(
            f"preflight-{budget}",
            verification=budget,
            preflight=True,
            status="unresolved",
        )
        fields(unresolved, proofs=[], lower_bound=None, upper_bound=None, searches=2)
        require(unresolved["proof_skips"] > 0, unresolved)
        require(len(probes) == int(budget == floor), probes)
        require(len(list(run_dir.glob("proof-*"))) == len(probes), unresolved)
        for event in map(
            json.loads, (run_dir / "LEDGER.jsonl").read_bytes().splitlines()
        ):
            if event["event"] == "proof_skip":
                fields(event, stop="verify_preflight", minimum_verify_work=floor)
    # This first failed replay pays one unit to open the file. At the
    # exact threshold only the final call can use the reserved balance.
    _, held, attempts = exercise(
        "preflight-reserved",
        production=ROOM,
        verification=floor + 1,
        reserve=True,
        preflight=True,
        status="unresolved",
    )
    require(held["proof_deferrals"] > 0 and not held["proofs"], held)
    require([p["reason"] for p in attempts] == ["incumbent", "final"], attempts)
    fields(attempts[0], verify_work=1)
    fields(attempts[1], verify_allowance=floor)
    # A full budget must preserve verified prices, search and guidance.
    fresh, result, probes = exercise("preflight-ample", preflight=True)
    require(
        (fresh / "witness.pb").read_bytes() == (out / "witness.pb").read_bytes(), result
    )
    fields(
        result,
        proof_skips=0,
        proofs=summary["proofs"],
        lower_bound=summary["lower_bound"],
        upper_bound=64,
    )
    for probe, reference in zip(probes, calls, strict=True):
        fields(
            probe,
            verified=True,
            work=reference["work"],
            guide_work=reference["guide_work"],
        )
        require(probe["verify_work"] >= floor, probe)
    # Reserve leaves the first proof untouched. Test the strict production
    # threshold one unit apart, then constrain verification independently.
    edge = first["fresh_proof_work"] + 2 * summary["settings"]["proof_work"]
    for tag, production, verification, reasons in (
        ("room", ROOM, ROOM, [c["reason"] for c in calls]),
        ("equal", edge, ROOM, ["incumbent", "exchange", "final"]),
        ("one-less", edge - 1, ROOM, ["incumbent", "final"]),
        ("verify", ROOM, 420000, ["incumbent", "final"]),
    ):
        _, result, probes = exercise(
            "reserve-" + tag,
            production=production,
            verification=verification,
            reserve=True,
        )
        require([c["reason"] for c in probes] == reasons, probes)
        fields(
            probes[0], verified=True, work=first["work"], guide_work=first["guide_work"]
        )
        require(
            probes[-1]["verified"]
            and probes[-1]["upper_bound"] == result["best_checked"]["TOTAL"],
            result,
        )
    # Exhaustion takes precedence over deferral. No final call is possible
    # after spending the last unit of the verification pool.
    _, stopped, (initial,) = exercise(
        "reserve-empty",
        production=ROOM,
        verification=1,
        reserve=True,
        status="unresolved",
    )
    fields(stopped, proof_deferrals=0, fresh_verify_work=1)
    require(stopped["proof_skips"] > 0 and not initial["verified"], stopped)
    # Receipt lengths include runtime telemetry. Leave a small cushion to
    # finish one replay. The clipped production run instead runs out
    # during the next few attempts, including the first guidance cost.
    _, capped, paid = exercise("one-replay", verification=first["verify_work"] + 1000)
    require(
        paid[0]["verified"]
        and len(paid) > 1
        and not any(p["verified"] for p in paid[1:]),
        capped,
    )
    _, short, attempts = exercise("debit", production=first["fresh_proof_work"] + 1)
    require(len(attempts) >= 2 and short["proof_skips"] > 0, short)
    fields(attempts[-1], verified=False, guide_allowance=0)
    # A proof that uses the entire pool can still be verified without
    # running guidance or granting another producer a fresh allowance.
    _, exhausted, (last,) = exercise("no-guide", production=16384)
    fields(
        last, verified=True, guided=False, work=16384, guide_allowance=0, guide_work=0
    )
    require(exhausted["proof_skips"] > 0, exhausted)
    for result in (capped, short, exhausted):
        fields(result, upper_bound=95, proofs=[first["dir"]])
        require(result["best_checked"]["TOTAL"] < result["upper_bound"], result)
    # An unverified price never establishes an endpoint, including when
    # a budget runs out during verification of a fully written receipt.
    for name, limits in (
        ("tiny", {"production": 1}),
        ("spent", {"verification": 1}),
        ("early", {"verification": first["verify_work"] // 2}),
    ):
        _, unresolved, probes = exercise(name, status="unresolved", **limits)
        fields(unresolved, proofs=[], lower_bound=None, upper_bound=None)
        require(not any(p["verified"] for p in probes), probes)
        if name == "spent":
            require(unresolved["proof_skips"] > 0, unresolved)
        if name == "early":
            require(probes[0]["verify_work"] > 0, probes)
    # Imported receipts do their own replay outside the two fresh pools.
    for suffix, opts in (("", []), ("-preflight", ["--proof-preflight"])):
        _, prior, events = run(
            binary,
            root,
            source,
            "prior" + suffix,
            *opts,
            "--prior",
            out / first["dir"],
            "--proof-total-work",
            "1",
            "--verify-total-work",
            "1",
            status="bounded",
        )
        account(prior, events)
        (imported,) = [
            e for e in events if e.get("reason") == "prior" and e["event"] == "proof"
        ]
        require(imported["verified"] and imported["verify_work"] > 1, imported)
        fields(prior, proofs=[imported["dir"]])


def other_paths(binary, root):
    root.mkdir()
    source, donor, _, _ = instance(root, 1)
    for suffix, opts in (("", []), ("-preflight", ["--proof-preflight"])):
        _, optimal, events = run(
            binary,
            root,
            donor,
            "shape" + suffix,
            *opts,
            "--proof-total-work",
            "1",
            "--verify-total-work",
            "1",
            "--shape-work",
            "100000000",
            "--coverage-work",
            "100000000",
        )
        account(optimal, events)
        fields(optimal, lower_bound=6, upper_bound=6)
        require(
            len([e for e in events if e.get("format") == "g4-v1" and e["verified"]])
            == 2,
            events,
        )
    normal, entries = joint(
        binary,
        source,
        root / "normal",
        "--proof-total-work",
        str(ROOM),
        "--verify-total-work",
        str(ROOM),
        status="optimal",
    )
    account(normal, entries)
    # Non-shared mode, per-call cap only.
    floor = 257 + 6 * len(native(source).reference)
    blocked, entries = joint(
        binary,
        source,
        root / "preflight",
        "--proof-preflight",
        "--verify-work",
        str(floor - 1),
        status="unresolved",
    )
    fields(blocked, attempts=0, fresh_proof_work=0, fresh_verify_work=0, proof_skips=1)
    require(not account(blocked, entries), blocked)
    fields(
        next(e for e in entries if e["event"] == "proof_skip"),
        minimum_verify_work=floor,
    )


def invalid(binary, root):
    root.mkdir()
    source, donor = write_inputs(root, planted())
    caps = ["--proof-total-work", "100", "--verify-total-work", "100"]
    reserve = ["--shared-grammar", "--proof-reserve"]
    bad = [
        ["--proof-preflight", "--proof-preflight"],
        ["--root-repair", "--proof-preflight"],
        ["--proof-reserve", *caps],
        [*reserve, "--rounds", "0", *caps],
        [*reserve, *caps[:2]],
        [*reserve, *caps[2:]],
        [*reserve, *caps, "--proof-reserve"],
    ]
    for name in ("--proof-total-work", "--verify-total-work"):
        for bad_value in ("0", "-1", str(MAX), str(MAX + 1)):
            bad.append(["--shared-grammar", name, bad_value])
        bad.append(["--root-repair", name, "10"])
    for mode in ("obligation", "obligation-shuffle"):
        bad.extend(
            [
                ["--proof-priority", mode],
                ["--shared-grammar", "--unguided", "--proof-priority", mode],
            ]
        )
    for i, flags in enumerate(bad):
        out = root / f"bad{i}"
        invoke(
            [
                binary,
                "joint",
                "--source",
                source,
                "--out",
                out,
                "--donor",
                donor,
                *flags,
            ],
            root,
            2,
        )
        require(not out.exists(), flags)


def schedule(binary, root):
    root.mkdir()
    source, donor = write_inputs(root, planted(bonus=2))

    def exercise(name, policy, seed=31, budget=2_000_000):
        out, summary, events = run(
            binary,
            root,
            source,
            name,
            "--donor",
            donor,
            "--proof-work",
            str(budget),
            "--seed",
            str(seed),
            "--proof-priority",
            policy,
            "--proof-total-work",
            str(ROOM),
            "--verify-total-work",
            str(ROOM),
            status="bounded",
        )
        (event,) = account(summary, events)
        fields(summary["settings"], proof_priority=policy)
        fields(event, verified=True)
        priority = event["proof_priority"]
        stats = priority["obligation"]
        fields(priority, mode=policy, seed=seed, work=0)
        if budget == 100000:
            fields(priority, status="no_cutoff")
            fields(stats, rounds=0, ranked=0, first_before=[], first_order=[])
            return
        fields(priority, status="complete")
        ledger = out / event["dir"] / "grammar.jsonl"
        header, *entries = map(json.loads, ledger.read_bytes().splitlines())
        fields(
            header,
            authority="advisory",
            proof_priority=policy,
            production_work=event["work"],
        )
        cases = [e for e in entries if e["event"] == "case"]
        probe = {e["cut"]: e for e in cases if e["channel"] == "probe"}
        receipts = [e for e in cases if e["channel"] == "receipt"]
        fields(stats, probe_updates=len(probe), receipt_updates=len(receipts))
        require(0 < stats["work"] <= header["cutoff_work"], stats)
        require(stats["feedback"] and stats["rounds"] > 1 and stats["reordered"], stats)

        # Reconstruct the two ranking keys from the common U-1 probe.
        # Only the later cutoff traversal may permute the measured cuts.
        before, order = stats["first_before"], stats["first_order"]
        require(before == list(probe) and sorted(order) == sorted(before), stats)
        count = len(order)
        require([e["cut"] for e in receipts[:count]] == order, receipts[:count])
        target = receipts[0]["target"]
        fields(stats, first_target=target)
        scores, costs = {}, {}
        for i, cut in enumerate(order):
            present, omitted = (
                probe[cut][key] for key in ("present_lower", "omitted_lower")
            )
            require(
                (present, omitted)
                == (stats["first_present"][i], stats["first_omitted"][i]),
                stats,
            )
            p = max(0, target + 1 - present)
            q = max(0, target + 1 - omitted)
            scores[cut] = (4 << 20) // (1 + p + q) + (1 << 20) // (1 + min(p, q))
            costs[cut] = stats["first_costs"][i]
            require(scores[cut] == stats["first_scores"][i] and costs[cut] > 0, stats)
        tiers = dict(zip(before, stats["first_tiers"], strict=True))

        def key(cut):
            if policy == "obligation":
                return tiers[cut], -Fraction(scores[cut], costs[cut])
            return tiers[cut], splitmix((seed ^ cut) - 0x9E3779B97F4A7C15)

        require(sorted(before, key=key) == order and before != order, stats)
        return out, summary, stats, probe, costs

    a, summary, ranked, initial, cost = exercise("price", "obligation")
    _, _, shuffle, blind, matched = exercise("blind", "obligation-shuffle")
    _, _, repeat, _, _ = exercise("repeat", "obligation-shuffle")
    _, _, other, _, _ = exercise("other", "obligation-shuffle", seed=19)
    exercise("small", "obligation", budget=100000)
    require(
        blind == initial and matched == cost and ranked["work"] == shuffle["work"],
        ranked,
    )
    require(
        repeat == shuffle
        and ranked["first_order"] != shuffle["first_order"] != other["first_order"],
        shuffle,
    )
    # Replay trusts only the verified proof receipts. Neither the sampled
    # scores nor the producer's provisional ranking certifies an endpoint.
    ledger = a / "LEDGER.jsonl"
    rows = list(map(json.loads, ledger.read_bytes().splitlines()))
    proof = next(e for e in rows if e["event"] == "proof")
    proof["proof_priority"]["obligation"] = {"first_target": 0, "first_scores": [1]}
    ledger.write_text("".join(json.dumps(e) + "\n" for e in rows))
    replay(binary, a, summary)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(prefix="joint-obligation-") as directory:
        root, binary = Path(directory), Path(sys.argv[1]).resolve(strict=True)
        invalid(binary, root / "bad")
        trajectory(binary, root / "trajectory")
        other_paths(binary, root / "extra")
        schedule(binary, root / "schedule")
    print("lifetime proof caps, obligation order, matched shuffle and replay passed")
