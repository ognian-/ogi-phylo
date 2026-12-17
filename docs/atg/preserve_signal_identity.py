"""Audit exact physical-language and named-topology differences after equal-score restarts."""

import argparse
import time
from collections import defaultdict
from functools import cache
from pathlib import Path

from bundles_paired_witness import ordered, rooted
from preserve_signal import TEST, digest, ft, native, read_rows, require, rights, table
from preserve_signal_delta import Delta


def named(edges, clades):
    """Quotient by rooted topology, using every nonleaf clade as a signature bit."""
    slots = defaultdict(lambda: defaultdict(set))
    for u, k, v in edges:
        slots[u][k].add(v)

    @cache
    def visit(u):
        if isinstance(u, int):
            return {0}
        bit = 0 if u is None else 1 << clades.setdefault(sum(u[1]), len(clades))
        frontier = {bit}
        for choices in slots[u].values():
            options = set.union(*(visit(v) for v in choices))
            frontier = {x | y for x in frontier for y in options}
        return frontier

    return visit(None)


def folders(root, case, arm):
    path = root / "rights"
    yield 0, path / "open" / case / arm / "run/grammar-000002"
    for label, offset, rounds in (("search", 0, 1), ("step2", 2, 1), ("tail4", 4, 2)):
        folder = path / label / case / arm
        yield offset + 1, folder / "run/grammar-000000"
        for j in range(rounds):
            yield offset + 2 * (j + 1), folder / f"run/search-{j:06d}"


def comparisons(root, c, through):
    x = ft.data(f"literal-{TEST}/{c}")
    tips = {v: 1 << i for i, v in enumerate(sorted(x["leaves"]))}
    previous = {}
    init = None
    for (stage, a), (_, b) in zip(
        folders(root, c, "thin"), folders(root, c, "broad"), strict=True
    ):
        if stage > through:
            break
        shapes = []
        langs = []
        physical = []
        winners = []
        index = {}
        row = {
            "case": c,
            "checkpoint": stage,
            "event": "restore" if stage % 2 else "published",
        }
        for label, path in (("thin", a), ("broad", b)):
            witness = path / "witness.pb"
            tree, score = ordered(witness)
            shapes.append((tree, score))
            vertices = rights(native(path / "source.pb"), tips)
            physical.append(vertices)
            lang = named(vertices, index)
            langs.append(lang)
            winner = rights(native(witness), tips)
            winners.append(winner)
            old, old_score, old_hash, old_winner = previous.get(
                label, (tree, score, digest(witness), winner)
            )
            require(score <= old_score, "score regression")
            row.update(
                {
                    label + "_score": score,
                    label + "_named": len(lang),
                    label + "_physical": len(vertices),
                    label + "_new_order": int(old != tree and score == old_score),
                    label + "_new_shape": int(
                        rooted(old) != rooted(tree) and score == old_score
                    ),
                    label + "_new_label": int(
                        old_winner != winner and score == old_score
                    ),
                    label + "_new_bytes": int(
                        old_hash != digest(witness) and score == old_score
                    ),
                }
            )
            previous[label] = tree, score, digest(witness), winner
        game = Delta(*physical)
        masks = game.count[None]
        diff = [physical[0] - physical[1], physical[1] - physical[0]]
        if init is None:
            init = diff
        row.update(
            {
                "thin_only": len(langs[0] - langs[1]),
                "broad_only": len(langs[1] - langs[0]),
                "common": masks.get(0, 0),
                "thin_paths": masks.get(2, 0) + masks.get(0, 0),
                "broad_paths": masks.get(1, 0) + masks.get(0, 0),
                "edges_gained_thin_only": len(diff[0] - init[0]),
                "edges_gained_broad_only": len(diff[1] - init[1]),
                "same_score": int(shapes[0][1] == shapes[1][1]),
                "same_order": int(shapes[0][0] == shapes[1][0]),
                "same_tree": int(rooted(shapes[0][0]) == rooted(shapes[1][0])),
                "same_winner_rights": int(winners[0] == winners[1]),
                "same_bytes": int(previous["thin"][2] == previous["broad"][2]),
            }
        )
        yield row


def run(root, through, check, wait):
    cases = sorted({r["case"] for r in read_rows(root / "rights/roster.tsv")})
    rows = []
    for c in cases:
        for arm in ("thin", "broad"):
            done = root / "rights/tail4" / c / arm / "check.json"
            while through == 8 and wait and not done.exists():
                time.sleep(2)
        rows.extend(comparisons(root, c, through))
        if (len(rows) // (through if through == 8 else through + 1)) % 10 == 0:
            print(c, flush=True)
    dst = root / "signal" / f"identity{through}.tsv"
    table(dst, rows, check=check or dst.exists())
    for stage in sorted({r["checkpoint"] for r in rows}):
        rr = [r for r in rows if r["checkpoint"] == stage]
        print(
            stage,
            len(rr),
            *[
                sum(r[k] for r in rr)
                for k in (
                    "thin_paths",
                    "broad_paths",
                    "common",
                    "thin_only",
                    "broad_only",
                    "same_score",
                    "same_order",
                    "same_tree",
                    "same_winner_rights",
                    "same_bytes",
                    "thin_new_shape",
                    "broad_new_shape",
                )
            ],
            flush=True,
        )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    cli.add_argument("--through", type=int, choices=(4, 8), default=8)
    cli.add_argument("--wait", action="store_true")
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.root.resolve(), args.through, args.check, args.wait)
