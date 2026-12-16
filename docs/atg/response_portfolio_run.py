"""Submit only actions requested in a locked menu and audit native bills."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import response_work
from frontier_actions import digest, read, require, table, write
from geo_actions import affinity
from response_portfolio import CAP, CASES, RESERVE, tariff


def execute(root, cpus, check):
    base = root / "portfolio"
    signed = base / "freeze.json"
    frozen = read(signed)
    for k, pin in frozen["source"].items():
        require(
            digest(Path(__file__).with_name(k + ".py")) == pin,
            "forecast source changed",
        )
    for k, pin in frozen["inputs"].items():
        require(digest(base / k) == pin, "changed inputs")
    forecasts = read(base / "choices.json")
    plan = read(base / "actions/held/PLAN.json")
    requests = {}
    require([f["case"] for f in forecasts] == CASES, "invalid roster")
    for rec in forecasts:
        for policy, actions in rec["policy"].items():
            require(
                1 <= len(actions) == len(set(actions)) <= 2, "bad number of choices"
            )
            require(
                tariff(rec["cpu_ns"][policy]) + len(actions) * RESERVE <= CAP, "reserve"
            )
            for action in actions:
                key = rec["case"] + "/" + action
                requests.setdefault(key, []).append(policy)
    order = {
        "freeze": digest(signed),
        "runner": digest(Path(__file__)),
        "requests": requests,
    }
    dispatch = base / "dispatch.json"
    if not check and not dispatch.exists():
        write(dispatch, order)
    require(read(dispatch) == order, "changed requests")
    print("locked launches", len(requests), digest(dispatch), flush=True)

    def lane(i):
        done = {}
        for key in list(requests)[i :: len(cpus)]:
            folder = base / "runs" / key
            if check or folder.exists():
                r = response_work.readback(folder, plan, key)
            else:
                r = response_work.run(folder, plan, key, cpus[i])
            done[key] = r
        return done

    with ThreadPoolExecutor(len(cpus)) as pool:
        results = {
            k: v for batch in pool.map(lane, range(len(cpus))) for k, v in batch.items()
        }
    require(set(results) == set(requests), "changed launch set")
    actual = {str(p.relative_to(base / "runs")) for p in (base / "runs").glob("*/*")}
    require(actual == set(requests), "unexpected branch")
    rows = []
    for rec in forecasts:
        case = rec["case"]
        prefix = set()
        for policy, actions in rec["policy"].items():
            runs = [results[case + "/" + name] for name in actions]
            prefix.update(r["prefix_sha"] for r in runs)
            forecast = tariff(rec["cpu_ns"][policy])
            native = sum(r["work"] for r in runs)
            replay = sum(tariff(round(r["check_cpu"] * 1e9)) for r in runs)
            bill = forecast + native + replay
            require(bill <= CAP and all(r["check_cpu"] <= 4 for r in runs), "overrun")
            rows.append(
                {
                    "case": case,
                    "policy": policy,
                    "choices": ",".join(actions),
                    "count": len(actions),
                    "score": min(r["score"] for r in runs),
                    "forecast": forecast,
                    "native": native,
                    "replay": replay,
                    "bill": bill,
                    "expected_gap": rec["expected_gap"],
                }
            )
        require(len(prefix) == 1, "unequal prefixes")
    for path, batch in (
        ("results.tsv", rows),
        ("branches.tsv", [dict(key=k, **results[k]) for k in sorted(requests)]),
    ):
        table(base / path, batch, check or (base / path).exists())
        print(path, digest(base / path))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpus", required=True)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    execute(args.archive.resolve(), affinity(args.cpus), args.check)
