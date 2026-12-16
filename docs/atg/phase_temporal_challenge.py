"""Target every changed forecast. Keep these interventions outside the held grade."""

import argparse
import json
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import numpy as np

import frontier_trials as ft
import geo_panel as ep
import phase_temporal as phase
import realize_trials as rt
import response_work
from directed_geometry import check
from frontier_actions import digest, read
from geo_actions import affinity
from geo_hull import Messages
from realize_geometry import literal
from response_schedule import panel_plan
from survive_predict import ALL


def encode(x, probe):
    if str(ft.TESTS) not in sys.path:
        sys.path.insert(0, str(ft.TESTS))
    from repl import encode_source

    r, bits, genome, graft, _ = probe
    state = np.log2(np.frombuffer(genome, np.uint8)).astype(np.int64)
    shape, states, _, _ = rt.assignment(x, r, bits, state if graft else None)
    with tempfile.TemporaryDirectory() as tmp:
        path = Path(tmp) / "forced.pb"
        encode_source(
            path,
            x["reference"].encode(),
            [(shape, {n: s.tolist() for n, s in states.items()})],
        )
        payload = path.read_bytes()
    obj = literal(payload, x)
    check(
        (obj.r, obj.bits, obj.genome) == (r, bits, genome), "wrong hypothetical donor"
    )
    return payload


def select(out):
    changed = out["depth_gain"] > 0
    stalled = (out["quartet_path"][..., 2] == out["quartet_path"][..., 3]) & ~out[
        "nonbinary"
    ]
    check(np.all(stalled | ~changed), "unexpected escalation")
    seen = set()
    for i, r, a in np.argwhere(stalled):
        key = (int(i), int(out["codes"][i, r, a]))
        if changed[i, r, a] or key not in seen:
            yield int(i), int(r), int(a)
        seen.add(key)


def setup(q, base, verify):
    lock = read(q / "temporal/freeze.json")
    ep.require_pins(q / "temporal", lock["files"])
    out = phase.f.base.read(q / "temporal/prices.npz")
    items = (q / "fresh/physical/test.jsonl").read_bytes()
    check(ep.sha(items) == lock["manifest"], "roster mismatch")
    sources = {}
    files = {}
    shots = []
    for i, r, a in select(out):
        case = f"test-{i:03}"
        if i not in sources:
            raw = ep.capture(
                (q / "fresh/physical", phase.TEST[0], json.loads(items.splitlines()[i]))
            )
            _, x, prefix, _ = ep.decode(raw)
            sources[i] = x, phase.data.ties.scenarios(prefix, Messages(x))
        donor = f"inputs/{case}/{r}.pb"
        if donor not in files:
            x, probes = sources[i]
            files[donor] = encode(x, probes[r])
        shots.append(
            {
                "case": case,
                "row": r,
                "action": ALL[a],
                "code": int(out["codes"][i, r, a]),
                "donor": donor,
                "quartet": int(out["quartet"][i, r, a]),
                "path": out["depth_path"][i, r, a].astype(int).tolist(),
            }
        )
    plan = panel_plan(q, "producer")
    for path in ["exe", "helper"]:
        f = (
            q
            / "final/install"
            / ("bin/larch3" if path == "exe" else "share/larch3/larch3_joint_replay.py")
        )
        plan[path] = str(f)
        plan["pins"][str(f)] = digest(f)
    files["plan.json"] = ep.encode(
        {
            "selection": "Every binary donor-action forecast changed by escalation, plus the first occurrence of every unchanged stalled word.",
            "inputs": ep.pins(
                q,
                [
                    "fresh/actions/held/PLAN.json",
                    "temporal/freeze.json",
                    "final/install/bin/larch3",
                    "final/install/share/larch3/larch3_joint_replay.py",
                ],
            ),
            "source": ep.pins(
                ep.SOURCE, ["phase_temporal_challenge.py", "response_work.py"]
            ),
            "shots": shots,
            "donors": {k: ep.sha(v) for k, v in files.items()},
        }
    )
    ep.publish(base, files, verify or (base / "plan.json").exists())
    return plan, shots


def run(q, cpus, verify):
    base = q / "temporal/forced"
    plan, shots = setup(q, base, verify)
    print("fixed sample", len(shots), digest(base / "plan.json"), flush=True)

    def lane(i):
        result = {}
        for j in range(i, len(shots), len(cpus)):
            item = shots[j]
            key = item["case"] + "/" + item["action"]
            path = str(base / item["donor"])
            job = {**plan["jobs"][key], "next": path}
            spec = {
                **plan,
                "pins": {**plan["pins"], path: digest(Path(path))},
                "jobs": {key: job},
            }
            run = base / "runs" / f"{j:03}"
            row = (
                response_work.readback(run, spec, key)
                if verify or run.exists()
                else response_work.run(run, spec, key, cpus[i])
            )
            result[j] = {**item, "path": ",".join(map(str, item["path"])), **row}
            if len(result) % 15 == 0:
                print(i, len(result), flush=True)
        return result

    with ThreadPoolExecutor(max_workers=len(cpus)) as pool:
        by = {
            j: r for rows in pool.map(lane, range(len(cpus))) for j, r in rows.items()
        }
    tab = ep.tsv([by[j] for j in range(len(shots))])
    ep.publish(base, {"checked.tsv": tab}, verify or (base / "checked.tsv").exists())
    print("verified", len(by), ep.sha(tab))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpus", default="4,5")
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), affinity(args.cpus), args.check)
