"""Reconcile branch evidence before reconstructing acquired feedback."""

import subprocess
from pathlib import Path
from unittest.mock import patch

import numpy as np

import next_policy
from adapt_grade_branch import inspect
from frontier_actions import read, require, table
from frontier_trials import data
from next_policy_feedback import lookup, payload, verified
from next_policy_prefix import key
from phase_policy import ALL, CASES, SEED
from phase_policy_choice import command
from realize_geometry import literal


def write_once(path, text, check):
    if not check and not path.exists():
        with path.open("x") as f:
            f.write(text)
    require(path.read_text() == text, "changed observations")


def feedback(q, check):
    root = q / "policy"
    plan = verified(q)
    base = q / "schedule/producer/actions"
    by = lookup(base / "held.tsv")
    raw = lookup(q / "slots/native.tsv")
    prefix = read(root / "prefix.json")["rows"]
    with np.load(q / "temporal/prices.npz") as predictions:
        paths = predictions["depth_path"]
    obs = []
    cases = []
    seen = set()
    dest = root / "feedback"
    dest.mkdir(exist_ok=True)
    for i, case in enumerate(CASES):
        rows = [by[case, a] for a in ALL]
        item = prefix[i]
        proofs = np.array([bool(r["floor"]) for r in rows])
        scores = np.array(
            [
                [
                    int(r[k])
                    for k in ("arrival", "search1", "search2", "search3", "search4")
                ]
                for r in rows
            ]
        )
        order = []
        arrivals = set()
        for a, row, paths_to_add in zip(ALL, rows, item["paths"], strict=True):
            job = plan["jobs"][case + "/" + a]
            require(job["actions"] == paths_to_add, "different action")
            order.append(inspect(base / "held/runs" / case / a, row, plan, 2)[0])
            arrivals.add(job["next"])
        require(
            len(set(order)) == len(arrivals) == 1 and order[0] not in seen,
            "inconsistent input basis",
        )
        seen.add(order[0])
        x = data(f"literal-{SEED}/{case}")
        donor = literal(Path(arrivals.pop()).read_bytes(), x)
        signature = key(donor.r, donor.bits, donor.genome)
        ids = [j for j, r in enumerate(item["rows"]) if r["key"] == signature]
        require(ids, "arrival outside donor law")
        slots = np.array(
            [int(raw[case, a]["slot_signal"]) for a in ALL], dtype=np.uint64
        )
        work = np.array([int(raw[case, a]["work"]) for a in ALL])
        with patch.object(next_policy, "SEED", SEED):
            predicted = next_policy.fingerprints(item)
        require(
            np.all(predicted[ids] == slots)
            and np.all(paths[i, ids] == paths[i, ids[0]]),
            "donor alias mismatch",
        )
        for j, a in enumerate(ALL):
            obs.append(
                {
                    "case": case,
                    "candidate_id": a,
                    "slot": int(slots[j]),
                    "donor": ids[0],
                    "duplicates": len(ids) - 1,
                    "match": int(
                        np.array_equal(scores[j, :3], paths[i, ids[0], j, :3])
                    ),
                    "terminal": int(scores[j, -1] == paths[i, ids[0], j, -1]),
                }
            )
        file = dest / (case + ".feedback")
        write_once(file, payload(proofs, slots, scores), check)
        cases.append(
            (
                case,
                item,
                rows,
                scores,
                proofs,
                slots,
                work,
                ids[0],
                len(x["reference"]),
                file,
            )
        )
    path = root / "observations.tsv"
    table(path, obs, check=check or path.exists())
    print(
        "verified",
        len(obs),
        "prefix",
        sum(r["match"] for r in obs),
        "terminal",
        sum(r["terminal"] for r in obs),
        flush=True,
    )
    return cases


def reject_old(exe, model, observed):
    raw = subprocess.run(
        command(exe, model, observed, "bellman2", True),
        check=False,
        capture_output=True,
        text=True,
        timeout=10,
    )
    require(raw.returncode == 2 and not raw.stdout, "accepted v1 joint request")
