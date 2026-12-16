"""Exploratory paired transfer after fixing the same first action in each arm."""

import argparse
from pathlib import Path

import numpy as np
from frontier_actions import digest, read, require
from next_policy_choice import parse
from next_policy_feedback import lookup

CHANNELS = (
    "trace",
    "trace+count",
    "trace+slots",
    "slots",
    "known_donor",
    "relative_trace",
    "relative_slots",
)


def evaluate(panel, f, trace, code, score, counts, known):
    matching = (panel.prices[:, f, :3] == trace).all(axis=1)
    slots = panel.slots[:, f] == code
    require((matching & slots).any(), "unseen observation")
    group = counts[code]
    same_count = np.asarray([counts[k] == group for k in panel.slots[:, f]])
    masks = [matching, matching & same_count, matching & slots, slots, known]
    gains = np.maximum(0, score - panel.prices[:, :, -1])
    gains[:, f] = 0
    for mask in masks:
        values = (panel.weight * mask) @ gains
        yield int(values.argmax()) if values.max() else f

    # Exploratory common-offset adjustment. Each scenario contributes
    # improvements relative to its own predicted first terminal score.
    deltas = np.maximum(0, panel.prices[:, f : f + 1, -1] - panel.prices[:, :, -1])
    for mask in [matching, matching & slots]:
        values = (panel.weight * mask) @ deltas
        yield int(values.argmax()) if values.max() else f


def compare(q, tag):
    root = q / "policy"
    locked = read(root / "freeze.json")
    prefix = root / "prefix.json"
    require(digest(prefix) == locked["inputs"][str(prefix)], "changed prefix")
    held = lookup(q / "schedule/producer/actions/held.tsv")
    raw = lookup(q / "slots/native.tsv")
    observed = lookup(root / "observations.tsv")
    draws = np.random.default_rng(719003).integers(64, size=(5000, 64))
    actions = locked["actions"]
    losses = []
    calls = []
    misses = []
    for founder in read(prefix)["rows"]:
        case = founder["case"]
        name = f"{tag}-slot/{case}.model"
        path = root / name
        require(digest(path) == locked["models"][name], "changed model")
        panel = parse(path)
        rows = [held[case, a] for a in actions]
        scores = [int(r["literal"]) for r in rows]
        proof = [bool(r["floor"]) for r in rows]
        first_losses = []
        first_calls = []
        first_misses = []
        for f, row in enumerate(rows):
            trace = tuple(int(row[k]) for k in ("arrival", "search1", "search2"))
            code = int(raw[case, actions[f]]["slot_signal"])
            counts = {
                k: (r["part"], r["slots"][f].bit_count())
                for k, r in zip(panel.slots[:, f], founder["rows"], strict=True)
            }
            arrived = int(observed[case, actions[f]]["donor"])
            key = founder["rows"][arrived]["key"]
            known = np.array([r["key"] == key for r in founder["rows"]])
            require(
                panel.slots[arrived, f] == code
                and (panel.prices[arrived, f, :3] == trace).all(),
                "observation mismatch",
            )
            picks = list(evaluate(panel, f, trace, code, scores[f], counts, known))
            first_losses.append(
                [min(scores[f], scores[j]) - min(scores) for j in picks]
            )
            first_calls.append([int(j != f) for j in picks])
            first_misses.append([int(not (proof[f] or proof[j])) for j in picks])
        losses.append(first_losses)
        calls.append(first_calls)
        misses.append(first_misses)
    loss = np.array(losses)
    require(loss.shape == (64, 12, len(CHANNELS)), "panel")
    for j, channel in enumerate(CHANNELS):
        gain = (loss[:, :, 0] - loss[:, :, j]).sum(1)
        lo, hi = np.quantile(gain[draws].mean(1) / 12, [0.025, 0.975])
        print(
            tag,
            channel,
            loss[:, :, j].sum(),
            np.array(calls)[:, :, j].sum(),
            np.array(misses)[:, :, j].sum(),
            (gain > 0).sum(),
            (gain < 0).sum(),
            f"{gain.mean() / 12:.5f}",
            f"{lo:.5f}",
            f"{hi:.5f}",
            sep="\t",
        )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    opt = cli.parse_args()
    print(
        "model\tchannel\tloss\tsecond_calls\tno_bound\twins\tlosses\tmean_gain\tlo\thi"
    )
    for forecast in ("direct", "spectral", "shuffle"):
        compare(opt.archive.resolve(), forecast)
