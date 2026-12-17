"""Independently replay alternating, scheduled and adaptive positions on a chart."""

import json
import sys
from pathlib import Path
from tempfile import TemporaryDirectory

from joint_cli import check_literal, invoke, replay
from repl import load_fixture, require
from window_cli import REGION, checked, events, fixture


def run(exe, root):
    data = fixture(root, "first", REGION)
    first, leaves, ref = data
    shape = ((("a", "b"), ("c", "d")), ("e", ("f", ("g", ("h", "i")))))
    second = load_fixture(root / "second.pb", ref, leaves, [shape])
    foreign = load_fixture(root / "foreign.pb", ref, {**leaves, "a": ref}, [shape])

    def trial(
        tag,
        positions,
        *,
        donor=True,
        rounds=4,
        online=True,
        valid=True,
        policy=None,
        plan=None,
        model=None,
    ):
        out = root / tag
        cmd = [
            exe,
            "joint",
            "--source",
            first,
            "--shared-grammar",
            "--out",
            out,
            "--unguided",
            "--rounds",
            str(rounds),
            "--slice-jobs",
            "2",
            "--proof-candidates",
            "0",
            "--proof-work",
            "1000",
        ]
        if rounds:
            cmd += ["--paths-after", "0", "--path-work", "3000000"]
        if donor:
            cmd += ["--donor", second]
        if online:
            cmd += ["--online-release", "--online-work", "160000000"]
        for pos in positions:
            cmd += ["--cursor", pos]
        if policy:
            cmd += ["--cursor-policy", policy]
        if plan:
            cmd += ["--cursor-plan", plan]
        if model:
            cmd += ["--cursor-model", model]
        invoke(cmd, root, 3 if valid else 2)
        if not valid:
            require(not (out / "RESULT.json").exists(), "invalid cursor published")
            return
        summary = json.loads((out / "RESULT.json").read_bytes())
        replay(exe, out, summary)
        if online:
            require(summary["online_used"] <= 160_000_000, "cap")
        require(summary["settings"]["cursors"] == len(positions), "cursor count")
        require(
            summary["settings"]["cursor_policy"]
            == ("forecast" if model else "plan" if plan else policy or "alternate"),
            "policy",
        )
        require(summary["settings"].get("cursor_plan") == plan, "cursor plan")
        require(summary["settings"].get("cursor_model") == model, "cursor model")
        latest = [checked(data, p) for p in positions]
        gains = [0] * len(positions)
        advances = [0] * len(positions)
        searches = [e for e in events(out) if e["event"] == "search"]
        jobs = 0
        probes = []
        for index in range(rounds):
            folder = out / f"search-{index:06d}"
            i = index % len(positions)
            if plan:
                i = int(plan[index])
            elif model and index >= 2:
                a, b = probes
                weights = [int(x) for x in model.split(",")[1:]]
                margin = weights[0] + sum(
                    w * (x - y) for w, x, y in zip(weights[1:], a, b, strict=True)
                )
                i = int((margin or a[0] - b[0]) > 0)
                require(
                    searches[index]["cursor_margin"] == abs(margin)
                    and searches[index]["cursor_negative"] is (margin < 0),
                    "wrong margin",
                )
            elif index >= 2 and policy in ("race", "gain"):
                i = min(
                    range(2),
                    key=lambda j: max(
                        0, latest[j] - (gains[j] if policy == "gain" else 0)
                    ),
                )
            before = latest[i]
            steps = [e for e in events(folder) if e["event"] == "cursor"]
            require(len(steps) == 2, "wrong slice length")
            for step in steps:
                jobs += 1
                require(step["index"] == i and step["job"] == jobs, step)
                require(step["before"] == latest[i] >= step["after"], step)
                latest[i] = step["after"]
                require(
                    check_literal(Path(step["path"]), summary)[0] == latest[i], step
                )
                advances[i] += int(step["advanced"])
                require(step["revision"] == advances[i], step)
            gains[i] = before - latest[i]
            if model and index < 2:
                bids = [r for r in events(folder) if r["event"] == "enrichment-job"]
                probes.append(
                    [
                        latest[i],
                        *(s["before"] - s["after"] for s in steps),
                        *(
                            b.get(k, 0)
                            for k in (
                                "repair_strict",
                                "repair_open",
                                "repair_quotes",
                                "debit",
                            )
                            for b in bids
                        ),
                    ]
                )
            row = searches[index]
            require(
                (
                    row["cursor"],
                    row["cursor_before"],
                    row["cursor_after"],
                    row["cursor_gain"],
                )
                == (i, before, latest[i], gains[i]),
                row,
            )
            score = checked(data, folder / "witness.pb")
            require(score <= min(latest), (score, latest))
        require(all(advances), advances)

        def mutate(folder, event, field):
            log = folder / "LEDGER.jsonl"
            original = log.read_bytes()
            rows = list(events(folder))
            next(r for r in rows if r["event"] == event and field in r)[field] += 1
            log.write_text("".join(json.dumps(r) + "\n" for r in rows))
            replay(exe, out, None)
            log.write_bytes(original)

        mutate(out, "cursor-init", "candidate")
        mutate(out, "search", "cursor_gain")
        if model:
            mutate(out, "search", "cursor_margin")
            mutate(out, "search", "cursor_negative")
            if weights[4]:
                mutate(out / "search-000001", "enrichment-job", "repair_strict")
        mutate(out / "search-000001", "cursor", "before")
        mutate(out / "search-000001", "cursor", "revision")
        mutate(out / "search-000001", "plateau-snapshot", "jobs")

    trial("two", [first, second])
    trial("reverse", [second, first], online=False)
    trial("one", [first], donor=False, rounds=2)
    trial("race", [first, second], policy="race")
    trial("gain", [second, first], policy="gain")
    forecast = "v1,-1000000,1,-2,3,-4,5,6,-7,8,9,-10,11"
    trial("predict", [first, second], model=forecast)
    trial("prefer-other", [first, second], model="v1,1000000000" + ",0" * 11)
    trial("neutral", [first, second], model="v1" + ",0" * 12)
    for i, bad in enumerate(
        [
            "v1",
            forecast + ",0",
            forecast.replace("v1", "v2"),
            forecast.replace("-1000000", "1000000001"),
        ]
    ):
        trial(f"bad-model-{i}", [first, second], model=bad, valid=False)
    trial("single-model", [first], model=forecast, valid=False)
    trial("short-model", [first, second], rounds=2, model=forecast, valid=False)
    trial("conflict", [first, second], policy="gain", model=forecast, valid=False)
    trial("schedule", [second, first], plan="1100")
    trial("bad-mode", [first, second], policy="typo", valid=False)
    trial("no-position", [], policy="race", valid=False)
    trial("single", [first], policy="gain", valid=False)
    trial("short", [first, second], plan="001", valid=False)
    trial("range", [first, second], plan="0012", valid=False)
    trial("both", [first, second], plan="1100", policy="alternate", valid=False)
    trial("not-member", [second], donor=False, valid=False)
    trial("wrong-data", [foreign], valid=False)
    trial("too-many", [second, first, first], valid=False)
    trial("no-search", [first], rounds=0, valid=False)


if __name__ == "__main__":
    with TemporaryDirectory() as tmp:
        run(Path(sys.argv[1]).resolve(), Path(tmp))
