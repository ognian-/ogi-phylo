"""Public portfolio policy replay and independently verified synthetic branches."""

import argparse
import json
import sys
import tempfile
from pathlib import Path

from grammar_joint_cli import instance
from joint_cli import REPLAY, check_literal, invoke
from repl import load_fixture, require

# With masses 3:1, the first action has the lowest mean (7). Its slot
# distinguishes the 6-point specialist. The second action as a Bellman
# pilot is already optimal 3/4 of the time and otherwise identifies the
# other specialist. The insured order prefers the last unused action.
MODEL = """portfolio1 3 2 1 1
3 1
1 2 0
1 3 0
1 1 0
1 7
0 6
0 12
2 7
0 12
0 6
"""
FEEDBACK = """0 1 7
0 0 6
0 0 12
"""


def parse(stdout):
    calls, stops = [], []
    for line in stdout.splitlines():
        if not line.startswith(("portfolio_call ", "portfolio_stop ")):
            continue
        label, *tokens = line.split()
        record = dict(token.split("=", 1) for token in tokens)
        require(len(record) == len(tokens), line)
        row = {k: int(v) if v.isdecimal() else v for k, v in record.items()}
        require(not stops, line)
        (calls if label == "portfolio_call" else stops).append(row)
    (stop,) = stops
    require(len(calls) == stop["calls"] == len({c["action"] for c in calls}), stdout)
    work = 0
    for call in calls:
        require(work < call["work"] <= stop["work"], call)
        work = call["work"]
    best = min(calls, key=lambda c: c["total"])
    require(
        (stop["best_action"], stop["best_total"]) == (best["action"], best["total"]),
        stop,
    )
    return calls, stop


def dry(binary, root):
    def run(*flags, model=MODEL, feedback=FEEDBACK, cap=3, invalid=False):
        menu = root / "menu"
        observations = root / "observations"
        menu.write_text(model, encoding="ascii")
        observations.write_text(feedback, encoding="ascii")
        result = invoke(
            [
                binary,
                "joint",
                "--portfolio-replay",
                menu,
                observations,
                str(cap),
                *flags,
            ],
            root,
            2 if invalid else 0,
        )
        if invalid:
            require("portfolio_stop " not in result, result)
            return
        calls, stop = parse(result)
        require(0 < len(calls) <= cap and stop["slot_work"] == 0, result)
        return calls, stop

    def choices(expected, *flags, **kwargs):
        calls, stop = run(*flags, **kwargs)
        require([c["action"] for c in calls] == expected, (expected, calls))
        return calls, stop

    first, _ = choices([0], "--insurance", cap=1)
    require(first[0]["mass"] == 3 and first[0]["matching"] == 1, first)
    normal, _ = choices([0, 1])
    require(normal[0] == first[0], normal)
    choices([0, 2], feedback="0 2 7\n0 0 12\n0 0 6\n")
    insured, _ = choices([0, 1, 2], "--insurance")
    require([c["insurance"] for c in insured] == [0, 0, 1], insured)
    choices([0, 1], "--insurance", cap=2)
    choices([0, 1], "--insurance", feedback=FEEDBACK.replace("0 0 6", "1 0 6"))
    choices([1], "--bellman")
    choices([1, 2], "--bellman", "--insurance")
    choices(
        [1], "--bellman", "--insurance", feedback=FEEDBACK.replace("0 0 6", "1 0 6")
    )
    # Neither a slot nor a prefix matches. The planner records the stall,
    # restores prior mass and retains an actual score of 9.
    missed, _ = choices([0], cap=1, feedback=FEEDBACK.replace("0 1 7", "0 3 9"))
    require(
        missed[0]["mass"] == 4
        and missed[0]["matching"] == 0
        and missed[0]["stalls"] == 1
        and missed[0]["score_0"] == 9,
        missed,
    )
    # A model's unused action files never need to be opened for replay.
    choices([0, 1], model=MODEL.replace("1 1 0", "1 1 1 absent.pb"))
    choices(
        [0, 1], model=MODEL.replace("\n", "\t").rstrip(), feedback=FEEDBACK.rstrip()
    )
    for bad in (
        "",
        MODEL + "\x00",
        MODEL + " " * (4 << 20),
        MODEL.replace("portfolio1", "portfolio2"),
        MODEL.replace("3 2 1 1", "65 2 1 1"),
        MODEL.replace("3 2 1 1", "3 0 1 1"),
        MODEL.replace("3 2 1 1", "3 2 10 1"),
        MODEL.replace("3 2 1 1", "3 2 1 2"),
        MODEL.replace("\n3 1\n", "\n0 1\n"),
        MODEL.replace("\n3 1\n", "\n18446744073709551615 1\n"),
        MODEL.replace("1 2 0", "0 2 0"),
        MODEL.replace("1 2 0", "1 2 9"),
        MODEL.replace("1 7", "1 -7"),
        MODEL.replace("1 7", "1 18446744073709551616"),
        MODEL.rstrip()[:-1],
        MODEL + "0",
    ):
        run(invalid=True, model=bad)
    for feedback in (
        "",
        FEEDBACK[:7],
        "2" + FEEDBACK[1:],
        FEEDBACK + "0",
        FEEDBACK.replace("0 0 12", "0 0 -12"),
    ):
        run(invalid=True, feedback=feedback, cap=1)
    for cap in (0, -1, 65):
        run(invalid=True, cap=cap)
    run("--unknown", invalid=True)

    # Tied gains are the only place where advice influences score purchases.
    joint = "portfolio2 3 1 1 1\n1\n1 1 0\n1 2 0\n1 3 0\n0 7 0 0\n0 7 10 5\n0 7 10 4\n"
    tied = "0 0 7\n0 0 7\n0 0 7\n"
    options = {"model": joint, "feedback": tied}
    choices([0], **options)
    choices([2], "--joint-steering", **options)
    chosen, _ = choices(
        [2, 1], "--bellman", "--insurance", "--joint-steering", **options
    )
    require(chosen[1]["insurance"] == 1, chosen)
    choices(
        [2],
        "--insurance",
        "--joint-steering",
        model=joint,
        feedback=tied.replace("0 0", "1 0"),
    )
    choices(
        [0],
        "--joint-steering",
        model=joint.replace("0 7 0 0", "0 6 0 0"),
        feedback="0 0 6\n0 0 7\n0 0 7\n",
    )
    run("--joint-steering", invalid=True)
    run("--joint-steering", "--joint-steering", invalid=True, **options)
    for bad in (
        joint.rstrip()[:-1],
        joint + "1",
        joint.replace("10 5", "-1 5"),
        joint.replace("10 4", "10 18446744073709551616"),
    ):
        run("--joint-steering", model=bad, feedback=tied, invalid=True)

    run("--insurance", "--insurance", invalid=True)
    run("--bellman", "--bellman", invalid=True)


def live(binary, helper, root):
    source, _, ref, leaves = instance(root, 1)

    def tree(file, region):
        return load_fixture(root / file, ref, leaves, [(region, "z")])

    prefix = tree("prefix.pb", ((("c", "d"), "a"), "b"))
    arrival = tree("arrival.pb", (("a", "d"), ("b", "c")))
    optimum = tree("best.pb", (("a", "b"), ("c", "d")))
    # Named top children are abcd and z. On the first purchase the
    # ad/bc partition is new. Its changed slot is indexed by a, bit 0.
    slot = 14695981039346656037
    for word in (5, 2, 0b01111, 0b10000, 1):
        slot = ((slot ^ word) * 1099511628211) % (1 << 64)
    standalone = invoke(
        [binary, "joint", "--slot-signal", source, prefix, arrival], root, 0
    )
    measured = dict(field.split("=", 1) for field in standalone.split())
    require(
        int(measured["slot_signal"]) == slot and int(measured["work"]) > 0, measured
    )
    model = root / "portfolio.model"
    model.write_text(f"""portfolio1 3 2 2 2
3 1
1 2 0
1 3 1 {optimum.name}
1 1 2 {source.name} {prefix.name}
{slot} 7 7
0 6 6
0 12 12
{slot + 1} 7 7
0 12 12
0 6 6
""")

    def launch(tag, cap, *, rounds=1, donor=arrival, failed=False):
        out = root / tag
        result = invoke(
            [
                binary,
                "joint",
                "--portfolio",
                model,
                donor,
                "3",
                "--insurance",
                "--shared-grammar",
                "--source",
                source,
                "--donor",
                prefix,
                "--out",
                out,
                "--rounds",
                str(rounds),
                "--slice-jobs",
                "1",
                "--unguided",
                "--proof-candidates",
                "0",
                "--seconds",
                "60",
                "--verify-total-work",
                str(cap),
                "--proof-preflight",
            ],
            root,
            2 if failed else 0,
        )
        require(not (out / "RESULT.json").exists(), "synthetic combined proof")
        if failed:
            require("portfolio_stop " not in result, result)
            return
        calls, stop = parse(result)
        require(stop["slot_work"] == int(measured["work"]), stop)
        require(
            {d.name for d in out.glob("action-*")}
            == {f"action-{c['action']}" for c in calls},
            out,
        )
        # Reconstruct the controller feedback from the branch files and
        # fresh external replays. Leave unpurchased rows deliberately wrong.
        observed = ["0 0 100 101"] * 3
        for c in calls:
            i = c["action"]
            folder = out / f"action-{i}"
            args = [sys.executable, "-B", helper, folder, "--larch3", binary]
            receipt = json.loads(invoke(args, root, 0))
            manifest = folder / "RESULT.json"
            original = manifest.read_bytes()
            summary = json.loads(original)
            wanted = [prefix, *[[], [optimum], [source, prefix]][i], arrival]
            actual = sorted(folder.glob("donor-*.pb"))
            require(
                [p.read_bytes() for p in wanted] == [p.read_bytes() for p in actual], c
            )
            events = list(
                map(json.loads, (folder / "LEDGER.jsonl").read_bytes().splitlines())
            )
            commits = [e for e in events if e["event"] == "commit"]
            initial = commits[len(wanted)]["total"]
            final, ua = check_literal(folder / "witness.pb", receipt)
            require(
                (final, ua)
                == (
                    receipt["best_checked"]["TOTAL"],
                    receipt["best_checked"]["actual_UA"],
                ),
                receipt,
            )
            proof = int(receipt["lower_bound"] is not None)
            signal = slot if i == 0 else 0
            require(
                (c["proof"], c["slot"], c["score_0"], c["score_1"], c["total"])
                == (proof, signal, initial, final, final),
                c,
            )
            observed[i] = f"{proof} {signal} {initial} {final}"
            try:
                summary["observations_sha256"] = "0" * 64
                manifest.write_text(json.dumps(summary))
                invoke(args, root, None)
            finally:
                manifest.write_bytes(original)
        feedback = root / (tag + ".feedback")
        feedback.write_text("\n".join(observed) + "\n")
        replay = invoke(
            [
                binary,
                "joint",
                "--portfolio-replay",
                model,
                feedback,
                "3",
                "--insurance",
            ],
            root,
            0,
        )
        dry_calls, dry_stop = parse(replay)
        for actual, replayed in zip(calls, dry_calls, strict=True):
            for key in (
                "action",
                "insurance",
                "mass",
                "matching",
                "stalls",
                "support",
                "work",
                "slot",
                "proof",
                "score_0",
                "score_1",
            ):
                require(actual[key] == replayed[key], (key, actual, replayed))
        require(stop["work"] == dry_stop["work"] and dry_stop["slot_work"] == 0, stop)
        return calls

    empty = launch("without-proofs", 1)
    require(
        [(r["action"], r["insurance"], r["proof"]) for r in empty]
        == [(0, 0, 0), (1, 0, 0), (2, 1, 0)],
        empty,
    )
    require([r["score_1"] for r in empty] == [7, 6, 7], empty)
    priced = launch("with-proofs", 10_000_000)
    require(
        any(c["proof"] for c in priced) and not any(c["insurance"] for c in priced),
        priced,
    )
    launch("wrong-rounds", 1, rounds=2, failed=True)
    # Same reference length and tree, but a different named leaf state.
    altered = load_fixture(
        root / "wrong.pb",
        ref,
        {**leaves, "z": b"ACAA"},
        [((("a", "d"), ("b", "c")), "z")],
    )
    launch("wrong-basis", 1, donor=altered, failed=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    binary_arg = parser.add_mutually_exclusive_group(required=True)
    binary_arg.add_argument("binary", type=Path, nargs="?")
    binary_arg.add_argument("--executable", type=Path)
    parser.add_argument("--helper", type=Path, default=REPLAY)
    args = parser.parse_args()
    binary = (args.executable or args.binary).resolve(strict=True)
    with tempfile.TemporaryDirectory(prefix="portfolio-") as directory:
        root = Path(directory).resolve()
        dry(binary, root)
        live(binary, args.helper.resolve(strict=True), root)
    print(
        "portfolio decisions, malformed inputs, live branch identity and replay passed"
    )


if __name__ == "__main__":
    main()
