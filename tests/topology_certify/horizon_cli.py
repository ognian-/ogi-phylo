"""Audit gain forecasting and optional early stopping on two physical positions."""

import json
import sys
from pathlib import Path
from tempfile import TemporaryDirectory

from joint_cli import invoke, replay
from repl import load_fixture, require
from window_cli import REGION, events, fixture

SCALE = 10**6
BINS = (2, 4, 6, 12)


def token(weights):
    return "v1," + ",".join(str(w) for row in weights for w in row)


def audit(out, weights, rounds, period, threshold):
    """Use only the last two paid jobs per position, in native job order."""
    probes = [None, None]
    local = [None, None]
    paid = [0, 0]
    commits = []
    order, votes = [], []
    choice = None
    for row in events(out):
        if row["event"] == "commit":
            commits.append(row)
        if row["event"] == "search":
            side = row["cursor"]
            require(side == (len(order) if len(order) < 2 else choice), row)
            order.append(side)
            paid[side] = len(order)
            local[side] = row["cursor_after"]
            log = events(out / row["dir"])
            cursors = [item for item in log if item["event"] == "cursor"]
            jobs = [item for item in log if item["event"] == "enrichment-job"]
            require(len(cursors) == len(jobs) == 2, "short test probe")
            probes[side] = []
            for move, job in zip(cursors, jobs, strict=True):
                probes[side].extend(
                    [
                        move["before"] - move["after"],
                        *(
                            job.get(k, 0)
                            for k in (
                                "repair_strict",
                                "repair_open",
                                "repair_quotes",
                                "debit",
                            )
                        ),
                    ]
                )
        if row["event"] != "cursor-decision":
            continue
        votes.append(row)
        n = len(order)
        require(n == 2 + period * (len(votes) - 1), "unexpected decision timing")
        jobs = 2 * (rounds - n)
        k = max(i for i, size in enumerate(BINS) if size <= jobs)
        total = commits[-1]["total"]
        require(row["complete"] and row["total"] == total and row["jobs"] == jobs, row)
        require(row["horizon"] == BINS[k] and row["searches"] == n, row)
        gains = []
        for i in range(2):
            features = [
                1,
                i,
                total,
                local[i] - total,
                local[1 - i] - total,
                n - paid[i],
                n - paid[1 - i],
                *probes[i],
                *probes[1 - i],
            ]
            clipped = [max(-SCALE, min(SCALE, x)) for x in features]
            p, size = [
                max(0, sum(x * w for x, w in zip(clipped, head, strict=True)))
                for head in weights[2 * k : 2 * k + 2]
            ]
            p = min(SCALE, p)
            gain = p * size // SCALE
            gains.append(gain)
            require(
                row[f"age{i}"] == n - paid[i]
                and row[f"probability{i}"] == p
                and row[f"size{i}"] == size
                and row[f"return{i}"] == gain,
                row,
            )
        choice = min(range(2), key=lambda i: (-gains[i], local[i], i))
        require(row["cursor"] == choice, row)
        require(row["stop"] is (threshold is not None and max(gains) <= threshold), row)
    return order, votes


def run(exe, root):
    first, leaves, ref = fixture(root, "start", REGION)
    shape = ((("a", "b"), ("c", "d")), ("e", ("f", ("g", ("h", "i")))))
    second = load_fixture(root / "second.pb", ref, leaves, [shape])

    def trial(
        tag,
        model,
        *,
        rounds=4,
        review=None,
        stop=None,
        jobs=2,
        positions=2,
        extra=(),
        valid=True,
    ):
        out = root / tag
        cmd = [
            exe,
            "joint",
            "--source",
            first,
            "--shared-grammar",
            "--donor",
            second,
            "--out",
            out,
            "--unguided",
            "--rounds",
            str(rounds),
            "--slice-jobs",
            str(jobs),
            "--paths-after",
            "0",
            "--path-work",
            "3000000",
            "--online-release",
            "--online-work",
            "160000000",
            "--final-proofs",
            "128000/1000000",
        ]
        for pos in (first, second)[:positions]:
            cmd.extend(["--cursor", pos])
        if model is not None:
            cmd.extend(["--cursor-horizon", model])
        if stop is not None:
            cmd.extend(["--cursor-stop", str(stop)])
        if review is not None:
            cmd.extend(["--cursor-review", str(review)])
        invoke([*cmd, *extra], root, 3 if valid else 2)
        if not valid:
            require(not (out / "RESULT.json").exists(), tag)
            return
        summary = json.loads((out / "RESULT.json").read_bytes())
        replay(exe, out, summary)
        settings = summary["settings"]
        require(
            settings["cursor_policy"] == "horizon"
            and settings["cursor_horizon"] == model,
            tag,
        )
        require(
            settings.get("cursor_stop") == stop
            and settings.get("cursor_review") == review,
            tag,
        )
        require(summary["online_used"] <= summary["online_work"] == 160000000, tag)
        require(summary["attempts"] == 1 and summary["fresh_proof_work"] <= 128000, tag)
        require(summary["fresh_verify_work"] <= 1000000, tag)
        rows = list(map(int, model.split(",")[1:]))
        values = [rows[i : i + 27] for i in range(0, len(rows), 27)]
        order, votes = audit(out, values, rounds, review or rounds, stop)
        require(
            summary["searches"] == len(order)
            and summary["cursor_decisions"] == len(votes),
            tag,
        )
        require(summary["cursor_stopped"] is votes[-1]["stop"], tag)
        require((summary["stop"] == "cursor_stop") is votes[-1]["stop"], tag)
        require(not (out / f"search-{len(order):06d}").exists(), "unexpected extra job")
        return out, order, votes

    # Six jobs favor position 1, four jobs favor position 0, two jobs
    # produce a tie exactly at the stop threshold. Clip both output heads.
    heads = [
        [SCALE + 7],
        [SCALE],
        [500001],
        [4000001, -SCALE],
        [SCALE],
        [3 * SCALE, SCALE],
        [-SCALE],
        [-SCALE],
    ]
    curve = token([row + [0] * (27 - len(row)) for row in heads])
    stopped, order, votes = trial("stop", curve, rounds=5, review=1, stop=SCALE)
    require(order == [0, 1, 1, 0] and len(votes) == 3, (order, votes))
    require(votes[1]["return0"] == 2000004, votes[1])
    require(votes[2]["return1"] == SCALE, votes[2])
    _, order, votes = trial("initial", curve, rounds=8, review=3, stop=0)
    require(order == [0, 1] and votes[0]["horizon"] == 12, votes)
    _, order, votes = trial("never-stop", curve, rounds=8, review=3)
    require(len(order) == 8 and [r["horizon"] for r in votes] == [12, 6], votes)
    _, order, votes = trial("one-shot", curve, rounds=6)
    require(order == [0, 1, 1, 1, 1, 1] and votes[0]["horizon"] == 6, votes)
    # Distinct signed weights exercise input ordering and integer arithmetic.
    weighted = token([[345678, *range(-12, 14)], [3000000, *range(1, 27)]] * 4)
    detail, _, _ = trial("features", weighted, review=1)
    trial("large", token([[10**9] * 27] * 8), stop=10**18)
    for i, bad in enumerate(
        (
            "v1",
            curve + ",0",
            curve[:-2],
            curve.replace("v1", "v2"),
            curve.replace("1000007", "-1000000001"),
            curve.replace("1000007", "1e6"),
            curve.replace("1000007", "0" * 2600),
        )
    ):
        trial(f"bad-{i}", bad, valid=False)
    for i, args in enumerate(
        (
            {"rounds": 2},
            {"positions": 1},
            {"jobs": 1},
            {"review": 0},
            {"review": 2},
            {"stop": 10**18 + 1},
            {"stop": -1},
            {"extra": ["--cursor-policy", "gain"]},
            {"extra": ["--cursor-horizon", curve]},
            {"extra": ["--cursor-plan", "0100"]},
            {"extra": ["--cursor-model", "v1" + ",0" * 12]},
            {"stop": 0, "extra": ["--cursor-stop", "1"]},
        )
    ):
        trial(f"invalid-{i}", curve, **args, valid=False)
    trial("no-model", None, stop=0, valid=False)

    def corrupt(out, path, change):
        original = path.read_bytes()
        rows = list(map(json.loads, original.splitlines()))
        change(rows)
        path.write_text("".join(json.dumps(r) + "\n" for r in rows))
        replay(exe, out, None)
        path.write_bytes(original)

    path = stopped / "LEDGER.jsonl"

    def decision(rows):
        return next(r for r in rows if r["event"] == "cursor-decision")

    for key in (
        "jobs",
        "horizon",
        "searches",
        "age1",
        "total",
        "probability0",
        "size1",
        "return0",
        "cursor",
    ):
        corrupt(
            stopped,
            path,
            lambda rows, k=key: decision(rows).update({k: decision(rows)[k] + 1}),
        )
    corrupt(stopped, path, lambda rows: decision(rows).update(stop=True))
    corrupt(stopped, path, lambda rows: rows.remove(decision(rows)))
    corrupt(stopped, path, lambda rows: rows.append(decision(rows)))
    corrupt(
        stopped,
        stopped / "RESULT.json",
        lambda rows: rows[0]["settings"].update(cursor_stop=0),
    )
    corrupt(
        stopped,
        stopped / "RESULT.json",
        lambda rows: rows[0].update(cursor_stopped=False),
    )
    # Omit the terminal decision and also change the summary count and
    # reason. A voluntary stop cannot masquerade as an exhausted horizon.
    original = path.read_bytes()
    path.write_text(
        "".join(
            json.dumps(row) + "\n"
            for row in events(stopped)
            if row["event"] != "cursor-decision" or not row["stop"]
        )
    )
    corrupt(
        stopped,
        stopped / "RESULT.json",
        lambda rows: rows[0].update(
            cursor_stopped=False,
            cursor_decisions=rows[0]["cursor_decisions"] - 1,
            stop="round_limit",
        ),
    )
    path.write_bytes(original)

    def change_job(rows):
        job = next(r for r in rows if r["event"] == "enrichment-job")
        job["repair_quotes"] = job.get("repair_quotes", 0) + 1

    corrupt(detail, detail / "search-000001/LEDGER.jsonl", change_job)


if __name__ == "__main__":
    with TemporaryDirectory() as tmp:
        run(Path(sys.argv[1]).resolve(), Path(tmp))
