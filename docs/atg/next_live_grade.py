"""Cross-check the live choices against independent complete-menu trials."""

import numpy as np

from frontier_actions import digest, read, require, table, write
from next_live import ORIGINAL, ROSTER, execute, parity, records
from next_live_branch import KEYS, TRACK
from next_policy_choice import decide, parse, pilot
from next_policy_feedback import lookup, payload
from response_work import readback
from survive_predict import ALL


def grade(q, install, plan, results, check, cpu, study):
    base = q / "schedule/producer/actions"
    root = q / "live"
    # All twelve controls are mandatory for every purchased founder.
    # The confirmation can be checked while later founders are running.
    held = (
        lookup(base / "held.tsv")
        if study == ORIGINAL or (base / "held.tsv").is_file()
        else None
    )
    slots = lookup(q / "slots/native.tsv")
    control = {}
    for case in ROSTER:
        for name in ALL:
            key = case + "/" + name
            original = readback(base / "held/runs" / key, plan, key)
            if held is not None:
                row = held[case, name]
                require(
                    all(
                        row[k] == ("" if v is None else str(v))
                        for k, v in original.items()
                    ),
                    ("pinned result", key),
                )
            control[case, name] = original
    reference = base / "held.tsv"
    if study != ORIGINAL:
        reference = root / "controls.tsv"
        table(
            reference,
            [
                {"case": case, "candidate_id": name, **r}
                for (case, name), r in control.items()
            ],
            check,
        )
    report, differences = [], []
    for case in ROSTER:
        prices = [control[case, name] for name in ALL]
        actual = np.asarray([[r[k] for k in TRACK] for r in prices], dtype=np.int64)
        proof = np.asarray([r["floor"] is not None for r in prices])
        for tag in study.tags:
            bought, stop = results[tag, case]
            folder = root / tag / case
            model = q / "policy" / tag / (case + ".model")
            panel = parse(model)
            signal = np.asarray(
                [
                    int(slots[case, name]["slot_signal"])
                    if tag.endswith("-slot")
                    else 0
                    for name in ALL
                ],
                dtype=np.uint64,
            )
            full = folder / "control.feedback"
            text = payload(proof, signal, actual)
            feedback = model.with_suffix(".feedback")
            if study == ORIGINAL or feedback.is_file():
                require(
                    feedback.read_text() == text,
                    ("independent menu feedback", case, tag),
                )
            if not check:
                with full.open("x") as stream:
                    stream.write(text)
            require(full.read_text() == text, ("control feedback", case, tag))
            # Compare a complete feedback stream to the unpurchased-row
            # placeholders, then reconstruct each decision independently.
            cmd = [
                install / "bin/larch3",
                "joint",
                "--portfolio-replay",
                model,
                full,
                *study.flags,
            ]
            calls, _ = records(folder / "portfolio.stdout")
            dry_calls, dry_stop = records(
                execute(folder, cmd, cpu, "control", not check)
            )
            parity(calls, stop, dry_calls, dry_stop)
            expected = decide(
                panel, actual, signal, proof, pilot(panel)[2], study.policy
            )
            for r, call, want in zip(bought, calls, expected, strict=True):
                require(
                    all(call[k] == v for k, v in want.items()),
                    ("independent policy", case, tag, call, want),
                )
                prior = control[case, r["name"]]
                witness = base / "held/runs" / case / r["name"] / "run/witness.pb"
                require(
                    r["witness_sha"] == digest(witness)
                    and all(prior[k] == r[k] for k in KEYS),
                    ("outcome changed", case, tag, r["name"]),
                )
                # Replay loads variable-length receipt text. Production can
                # change if one build has a few units left at the tail.
                for k, v in prior.items():
                    if k.endswith("_work") and k not in ("proof_work", "verify_work"):
                        require(r[k] == v, ("solver charge changed", k, r["name"]))
                delta = {
                    k: r[k] - prior[k]
                    for k in ("work", "proof_work", "verify_work", "attempts")
                }
                require(
                    delta["work"] == delta["proof_work"] + delta["verify_work"],
                    "unexplained charge",
                )
                differences.append(
                    {"case": case, "tag": tag, "name": r["name"], **delta}
                )
            found = [r["floor"] for r in bought if r["floor"] is not None]
            slot_work = sum(
                int(slots[case, r["name"]]["work"])
                for r in bought
                if tag.endswith("-slot")
            )
            require(stop["slot_work"] == slot_work, ("slot charge", case, tag, stop))
            report.append(
                {
                    "case": case,
                    "tag": tag,
                    "actions": ",".join(r["name"] for r in bought),
                    "calls": len(bought),
                    "score": min(r["score"] for r in bought),
                    "oracle": int(actual[:, -1].min()),
                    "proofs": sum(r["proofs"] for r in bought),
                    "lower": max(found, default=None),
                    "insurance": bought[-1]["insurance"],
                    "insured_proof": int(bool(bought[-1]["insurance"] and found)),
                    "native_work": sum(r["work"] for r in bought),
                    "slot_work": slot_work,
                    "policy_work": stop["work"],
                    "support": bought[-1]["support"].bit_count(),
                    "mass": bought[-1]["mass"],
                    "stalls": bought[-1]["stalls"],
                }
            )
    table(root / "comparison.tsv", differences, check)
    table(root / "founders.tsv", report, check)
    summary = {}
    for tag in study.tags:
        rows = [r for r in report if r["tag"] == tag]
        delta = [r for r in differences if r["tag"] == tag]
        summary[tag] = {
            "founders": len(rows),
            "certified": sum(r["lower"] is not None for r in rows),
            "misses": sum(r["score"] != r["oracle"] for r in rows),
            "changed_work": sum(r["work"] != 0 for r in delta),
            "changed_attempts": sum(r["attempts"] != 0 for r in delta),
            "delta_work": sum(r["work"] for r in delta),
            **{
                k: sum(r[k] for r in rows)
                for k in (
                    "calls",
                    "proofs",
                    "insurance",
                    "insured_proof",
                    "native_work",
                    "slot_work",
                    "policy_work",
                    "score",
                    "oracle",
                    "support",
                    "mass",
                    "stalls",
                )
            },
        }
    summary["pins"] = {
        str(k): digest(k)
        for k in (
            reference,
            q / "slots/native.tsv",
            root / "start.json",
            root / "calls.tsv",
            root / "founders.tsv",
            root / "comparison.tsv",
        )
    }
    if not check:
        write(root / "summary.json", summary)
    require(read(root / "summary.json") == summary, "changed grade")
    print(summary)
