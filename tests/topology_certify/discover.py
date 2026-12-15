"""Public terminal lower-bound discovery and independent certificate replay."""

import json
import sys
import tempfile
from collections import Counter
from pathlib import Path

from access import request_fixture
from joint_cli import invoke, replay
from joint_g4 import run
from rank import BUDGET, fields
from repl import load_fixture, receipt, require
from replay import native
from root_expand import write_inputs
from root_repair import patterns

ROOM = 20_000_000
# Two small examples from a deterministic sweep of added binary characters.
# Each final witness admits a stronger ordinary proof than the starting tree.
PROJECTION = ("bcdfghilqt", "fikpqt", "cgis", "abcdfghiklqrs")
CUTOFF = ("acefglp", "afhkpqt", "bdghilpt", "ahilps")


def fixture(columns):
    trees, leaves, ref = request_fixture()
    extra = patterns(leaves, *columns)
    return (
        trees,
        {k: v + extra[k] for k, v in leaves.items()},
        ref + b"A" * len(columns),
    )


def misuse(binary, root):
    root.mkdir()
    source, _ = write_inputs(root, fixture(PROJECTION))
    options = [
        ["--shared-grammar"],
        ["--proof-refresh"],
        ["--proof-total-work", str(ROOM)],
        ["--verify-total-work", str(ROOM)],
    ]
    ready = [v for group in options for v in group]
    bad = [
        [v for j, group in enumerate(options) if i != j for v in group]
        + ["--proof-discover"]
        for i in range(len(options))
    ]
    bad.extend(
        [
            [*ready, "--proof-discover", "--proof-discover"],
            [*ready, "--proof-discover-ordinary"],
            [
                *ready,
                "--proof-discover",
                "--proof-discover-ordinary",
                "--proof-discover-ordinary",
            ],
        ]
    )
    for i, flags in enumerate(bad):
        out = root / str(i)
        invoke(
            [
                binary,
                "joint",
                "--source",
                source,
                "--out",
                out,
                "--rounds",
                "1",
                *flags,
            ],
            root,
            2,
        )
        require(not out.exists(), flags)


def numerical(folder, event, code=0):
    # A separate Python checker recomputes the original site projections
    # and conflict proofs. It has no access to the controller's decisions.
    output = invoke(
        [
            sys.executable,
            "-B",
            Path(__file__).with_name("replay.py").resolve(),
            folder / "proof.txt",
            folder / "source.pb",
            "--witness",
            folder / "witness.pb",
        ],
        folder,
        code,
    )
    if not code:
        require(
            output.strip()
            == f"VERIFIED checked_lower={event['lower_bound']} checked_upper={event['upper_bound']}",
            output,
        )


def account(out, summary, events, enabled):
    cfg = summary["settings"]
    require(cfg.get("proof_discover", False) == enabled, cfg)
    production = verification = 0
    lower = upper = None
    leader = None
    attempts = []
    accepted = []
    profiles = {e["index"]: e for e in events if e["event"] == "profile"}
    for e in events:
        if e["event"] != "proof":
            continue
        if e["reason"] != "prior":
            production += e["work"] + e["guide_work"]
            verification += e["verify_work"]
            require(
                production <= cfg["proof_total_work"]
                and verification <= cfg["verify_total_work"]
                and e["work"] <= e["proof_allowance"]
                and e["proof_allowance"] <= cfg["proof_work"]
                and e["guide_work"] <= e["guide_allowance"]
                and e["verify_work"] <= e["verify_allowance"],
                e,
            )
            fields(e, fresh_proof_work=production, fresh_verify_work=verification)
        if e["reason"] == "discovery":
            attempts.append(e)
            require(
                enabled and lower is not None and upper is not None and lower < upper, e
            )
            require(upper <= summary["best_checked"]["TOTAL"], e)
            fields(
                e,
                refresh=False,
                guided=False,
                guide_work=0,
                guide_allowance=0,
                previous_lower_proof=leader,
                snapshot=summary["grammar"]["snapshot"],
            )
            require(
                e["discovery_method"]
                in {
                    "ordinary",
                    "support_blocks",
                    "witness_blocks",
                    "cover",
                    "complement",
                }
                and e["discovery_work"] <= e["work"],
                e,
            )
            if e["verified"]:
                folder = out / e["dir"]
                literal = profiles[e["candidate"]]
                require(
                    literal["tree"]
                    and (out / literal["file"]).read_bytes()
                    == (folder / "witness.pb").read_bytes(),
                    e,
                )
                numerical(folder, e)
                fields(e, lower_gain=max(0, e["lower_bound"] - lower))
                h, _ = receipt((folder / "proof.txt").read_text())
                fields(
                    e,
                    work=h["work"] + e["discovery_work"],
                    proof_allowance=h["work_limit"] + e["discovery_work"],
                )
            else:
                fields(e, lower_gain=0, upper_gain=0)
        else:
            require(not attempts, e)
        if e["verified"]:
            accepted.append(e["dir"])
            if e["lower_bound"] is not None:
                if lower is None or e["lower_bound"] > lower:
                    leader = e["dir"]
                lower = max(lower or 0, e["lower_bound"])
            if e["upper_bound"] is not None:
                upper = (
                    e["upper_bound"] if upper is None else min(upper, e["upper_bound"])
                )
    fields(
        summary,
        proofs=accepted,
        lower_bound=lower,
        upper_bound=upper,
        fresh_proof_work=production,
        fresh_verify_work=verification,
    )
    if enabled:
        require(len(attempts) <= 2, attempts)
        fields(
            summary,
            proof_discoveries=len(attempts),
            verified_discoveries=sum(a["verified"] for a in attempts),
            discovery_gain=sum(a["lower_gain"] for a in attempts),
            discovery_work=sum(a["discovery_work"] for a in attempts),
        )
    else:
        require("proof_discoveries" not in summary, summary)
    return attempts


def exercise(
    binary,
    root,
    tag,
    *extra,
    columns=PROJECTION,
    work=500_000,
    rounds=1,
    production=ROOM,
    verification=ROOM,
    enabled=True,
    status="bounded",
):
    case = root / tag
    case.mkdir()
    source, donor = write_inputs(case, fixture(columns))
    flags = ["--proof-discover"] if enabled else []
    if rounds:
        flags.extend(
            [
                "--route",
                "exchange",
                "--route-work",
                str(BUDGET),
                "--request-work",
                "2000000",
                "--access-work",
                "5000000",
                "--access-screen",
                "--access-request-only",
                "--post-request",
                "single",
            ]
        )
    out, summary, events = run(
        binary,
        case,
        source,
        "run",
        "--donor",
        donor,
        "--proof-refresh",
        "--proof-work",
        str(work),
        "--proof-total-work",
        str(production),
        "--verify-total-work",
        str(verification),
        *flags,
        *extra,
        rounds=rounds,
        status=status,
    )
    if enabled:
        require(
            summary["settings"].get("proof_discover_ordinary", False)
            == ("--proof-discover-ordinary" in extra),
            summary["settings"],
        )
    return out, summary, account(out, summary, events, enabled)


def ordinary_profiles(out, full):
    """Recompute the control's second witness choice from literal edits."""
    events = map(json.loads, (out / "LEDGER.jsonl").read_text().splitlines())
    profiles = [e for e in events if e["event"] == "profile"]

    def counts(p):
        tree = native(out / p["file"])
        return Counter(i for _, _, _, edits in tree.edges for i, _ in edits)

    first, second = full
    reference = counts(profiles[first["candidate"]])
    widths = {}
    for p in profiles:
        if not p["tree"] or "duplicate" in p or p["index"] == first["candidate"]:
            continue
        other = counts(p)
        widths[p["index"]] = sum((reference - other).values()) + sum(
            (other - reference).values()
        )
    best = max(widths, key=widths.get)
    fields(second, candidate=best, min_site_distance=widths[best])
    require(
        1 < second["discovery_work"] <= 1 + second["proof_allowance"] // 100, second
    )


def controls(binary, root):
    for columns, work, base, upper in (
        (PROJECTION, 500_000, 52, 84),
        (CUTOFF, 1_100_000, 53, 89),
    ):
        tag = str(work)
        normal, initial, _ = exercise(
            binary, root, tag + "-refresh", columns=columns, work=work, enabled=False
        )
        fields(initial, lower_bound=base, upper_bound=upper)
        ordinary, control, full = exercise(
            binary,
            root,
            tag + "-ordinary",
            "--proof-discover-ordinary",
            columns=columns,
            work=work,
        )
        adaptive, summary, probes = exercise(
            binary, root, tag + "-adaptive", columns=columns, work=work
        )
        for folder, result, attempts in (
            (ordinary, control, full),
            (adaptive, summary, probes),
        ):
            require(attempts and all(p["verified"] for p in attempts), attempts)
            fields(
                result,
                upper_bound=upper,
                discovery_gain=result["lower_bound"] - base,
                searches=initial["searches"],
                route_work=initial["route_work"],
            )
            require(
                (normal / "witness.pb").read_bytes()
                == (folder / "witness.pb").read_bytes(),
                result,
            )
        require(all(p["discovery_method"] == "ordinary" for p in full), full)
        fields(full[0], candidate=initial["best_checked"]["candidate"])
        ordinary_profiles(ordinary, full)
        require(control["lower_bound"] > base, control)
        fields(probes[0], discovery_method="ordinary", lower_gain=1)
        fields(probes[1], discovery_method="support_blocks", block_width=8)
        require(
            probes[1]["lower_gain"] > 0
            and summary["lower_bound"] > control["lower_bound"],
            probes,
        )
        require(control["lower_proof"] in {p["dir"] for p in full}, control)
        if columns == PROJECTION:
            # The choice of producer is advisory. Its telemetry cannot
            # strengthen the interval, but a forged receipt must fail replay.
            path = ordinary / "LEDGER.jsonl"
            rows = list(map(json.loads, path.read_text().splitlines()))
            row = next(e for e in rows if e.get("reason") == "discovery")
            row.update(discovery_method="cover", lower_gain=10**6)
            path.write_text("".join(json.dumps(e) + "\n" for e in rows))
            replay(binary, ordinary, control)
            winner = next(p for p in full if p["dir"] == control["lower_proof"])
            folder = ordinary / winner["dir"]
            proof = folder / "proof.txt"
            header, body = proof.read_text().split("\n", 1)
            lower = winner["lower_bound"]
            gap = winner["upper_bound"] - lower
            header = header.replace(
                f" lower_bound={lower} ", f" lower_bound={lower + 1} "
            )
            header = header.replace(f" gap={gap} ", f" gap={gap - 1} ")
            proof.write_text(header + "\n" + body)
            numerical(folder, winner, 2)
            replay(binary, ordinary, None)


def branches(binary, root):
    # No writer runs here. With an unchanged witness, the first method
    # depends on whether the initial attempt sealed a partition. A weak
    # witness proposal then leaves the second attempt to the full cover.
    for work, methods, expected in (
        (25_000, ("witness_blocks", "cover"), (39, 0)),
        (100_000, ("witness_blocks", "support_blocks"), (52, 8)),
        (200_000, ("support_blocks", "witness_blocks"), (54, 2)),
    ):
        _, summary, probes = exercise(
            binary, root, f"frozen-{work}", work=work, rounds=0
        )
        fields(
            summary,
            lower_bound=expected[0],
            discovery_gain=expected[1],
            upper_bound=116,
            proof_refreshes=0,
        )
        require(tuple(p["discovery_method"] for p in probes) == methods, probes)
        for p in probes:
            require(bool(p["basis_blocks"]) == (work == 200_000), p)
            if p["discovery_method"] == "witness_blocks":
                fields(p, block_width=12)
        if work == 100_000:
            require(all(p["lower_gain"] > 0 for p in probes), probes)

    # The first wide-panel branch needs 4097 named tips. Keep the
    # numerical replay small with only three crossing binary sites.
    labels = [*"abcd", *(f"x{i}" for i in range(4093))]
    source = load_fixture(
        root / "many.pb", b"AAA", patterns(labels, "ab", "ac", "ad"), [tuple(labels)]
    )
    out, result, events = run(
        binary,
        root,
        source,
        "many",
        "--proof-refresh",
        "--proof-discover",
        "--proof-work",
        "2000000",
        "--proof-total-work",
        str(ROOM),
        "--verify-total-work",
        str(ROOM),
        status="bounded",
    )
    a, b = account(out, result, events, True)
    fields(a, discovery_method="complement")
    fields(b, discovery_method="witness_blocks")
    fields(result, lower_bound=5, upper_bound=6)


def limits(binary, root):
    # No proof can be manufactured after an incomplete first intake.
    _, unresolved, attempts = exercise(
        binary, root, "empty", production=1, status="unresolved"
    )
    require(not attempts and not unresolved["proofs"], unresolved)
    # An unconfirmed score improvement takes precedence over seeking
    # a stronger lower. Even a written witness cannot certify a price.
    baseline, normal, _ = exercise(binary, root, "reference", enabled=False)
    _, lag, attempts = exercise(binary, root, "lag", verification=160_000)
    require(not attempts and lag["best_checked"]["TOTAL"] < lag["upper_bound"], lag)
    # Clipping the post-refresh verifier must leave the established
    # interval intact, whether or not a proposal could still be launched.
    for name, p, v in (
        ("no-producer", normal["fresh_proof_work"], ROOM),
        ("no-replay", ROOM, normal["fresh_verify_work"] + 1_000),
    ):
        _, result, probes = exercise(binary, root, name, production=p, verification=v)
        fields(
            result,
            lower_bound=52,
            upper_bound=84,
            discovery_gain=0,
            verified_discoveries=0,
        )
        require(not any(p["verified"] for p in probes), probes)
        require(len(probes) == int(name == "no-replay"), probes)

    # Hold a single proof quantum for the final witness, then buy lower
    # discovery only from its remaining balance. The second probe cannot
    # finish. Its failure must preserve the first probe's certified gain.
    initial = next(
        e
        for e in map(json.loads, (baseline / "LEDGER.jsonl").read_text().splitlines())
        if e["event"] == "proof"
    )
    budget = normal["settings"]["proof_work"] + initial["fresh_proof_work"]
    _, reserved, (good, short) = exercise(
        binary, root, "reserved", "--proof-reserve", production=budget
    )
    fields(
        reserved,
        proof_deferrals=3,
        verified_refreshes=1,
        verified_discoveries=1,
        lower_bound=53,
        upper_bound=84,
        lower_proof=good["dir"],
    )
    fields(good, verified=True, lower_gain=1, production_reserve=0)
    fields(
        short,
        verified=False,
        lower_gain=0,
        proof_allowance=budget - good["fresh_proof_work"],
    )
    # A closed interval needs no further producer.
    src = load_fixture(root / "closed.pb", b"A", {"a": b"C", "b": b"A"}, [("a", "b")])
    out, result, events = run(
        binary,
        root,
        src,
        "closed",
        "--proof-refresh",
        "--proof-discover",
        "--proof-total-work",
        str(ROOM),
        "--verify-total-work",
        str(ROOM),
    )
    require(not account(out, result, events, True), result)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(prefix="joint-discover-") as directory:
        root, binary = Path(directory), Path(sys.argv[1]).resolve(strict=True)
        misuse(binary, root / "bad")
        controls(binary, root)
        branches(binary, root)
        limits(binary, root)
    print("terminal discovery, budget and independent replay controls passed")
