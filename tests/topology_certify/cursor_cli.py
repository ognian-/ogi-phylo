"""Two independent physical positions alternate on one metered chart."""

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

    def trial(tag, positions, *, donor=True, rounds=4, online=True, valid=True):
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
        invoke(cmd, root, 3 if valid else 2)
        if not valid:
            require(not (out / "RESULT.json").exists(), "invalid cursor published")
            return
        summary = json.loads((out / "RESULT.json").read_bytes())
        replay(exe, out, summary)
        if online:
            require(summary["online_used"] <= 160_000_000, "cap")
        require(summary["settings"]["cursors"] == len(positions), "cursor count")
        latest = [checked(data, p) for p in positions]
        advances = [0] * len(positions)
        jobs = 0
        for index in range(rounds):
            folder = out / f"search-{index:06d}"
            i = index % len(positions)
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
            score = checked(data, folder / "witness.pb")
            require(score <= min(latest), (score, latest))
        require(all(advances), advances)

        def mutate(folder, event, field):
            log = folder / "LEDGER.jsonl"
            original = log.read_bytes()
            rows = list(events(folder))
            next(r for r in rows if r["event"] == event)[field] += 1
            log.write_text("".join(json.dumps(r) + "\n" for r in rows))
            replay(exe, out, None)
            log.write_bytes(original)

        mutate(out, "cursor-init", "candidate")
        mutate(out / "search-000001", "cursor", "before")
        mutate(out / "search-000001", "cursor", "revision")
        mutate(out / "search-000001", "plateau-snapshot", "jobs")

    trial("two", [first, second])
    trial("reverse", [second, first], online=False)
    trial("one", [first], donor=False, rounds=2)
    trial("not-member", [second], donor=False, valid=False)
    trial("wrong-data", [foreign], valid=False)
    trial("too-many", [second, first, first], valid=False)
    trial("no-search", [first], rounds=0, valid=False)


if __name__ == "__main__":
    with TemporaryDirectory() as tmp:
        run(Path(sys.argv[1]).resolve(), Path(tmp))
