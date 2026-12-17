"""Cross order and labels when equal donor topology changed the admitted winner."""

import argparse
from pathlib import Path

from alternatives_rights import command, invoke
from alternatives_signal import (
    SEED,
    digest,
    encode_source,
    ft,
    native,
    ordered,
    read_rows,
    require,
    rooted,
    table,
)
from alternatives_signal_oracle import fingerprint
from memory_temporal_physical import rights


def change_order(path, x, tree, donor, check):
    """Retain the complete labelled edge set. Only use tree to order child slots."""
    tips = {k: 1 << i for i, k in enumerate(sorted(x["leaves"]))}
    given = rights(native(donor), tips)
    by_clade = {sum(p[1]): p[0] for p, _, _ in given if p is not None}
    states = {}

    def collect(v):
        if isinstance(v, str):
            genome = x["leaves"][v].encode()
            mask = tips[v]
        else:
            mask = sum(collect(c) for c in v)
            genome = by_clade[mask]
        states[v] = [b"ACGT".index(a) for a in genome]
        return mask

    collect(tree)
    if not check and not path.exists():
        path.parent.mkdir(parents=True, exist_ok=True)
        encode_source(path, x["reference"].encode(), [(tree, states)])
    actual, cost = ordered(path)
    require(
        actual == tree
        and ordered(donor)[1] == cost
        and rights(native(path), tips) == given,
        "wrong crossover",
    )


def run(root, check):
    src = root / "rights"
    base = root / "signal"
    pre = root / "release/install"
    owners = {r["case"]: r for r in read_rows(root / "panel/roster.tsv")}
    broad = {r["case"]: r for r in read_rows(src / "roster.tsv")}
    mapping = {(r["case"], r["method"]): r for r in read_rows(src / "mapping.tsv")}
    prior = {(r["case"], r["branch"]): r for r in read_rows(src / "eight.tsv")}
    roster = [
        r["case"]
        for r in read_rows(base / "owners.tsv")
        if r["price_shape"] == "1" and r["delivery_shape"] == "0"
    ]
    records = []
    launch = []
    for c in roster:
        x = ft.data(f"literal-{SEED}/{c}")
        nominees = {k: Path(mapping[c, k]["donor"]) for k in ("all4", "spectral")}
        for label, given in nominees.items():
            for order, model in nominees.items():
                tree, score = ordered(model)
                require(rooted(ordered(given)[0]) == rooted(tree), "unmatched pair")
                record = {"case": c, "labels": label, "order": order, "price": score}
                if label == order:
                    owner = prior[c, mapping[c, label]["branch"]]
                    folder = src / "runs" / c / owner["branch"] / "step0"
                    for key in ["delivery", "job2", "job4", "job6", "job8"]:
                        record[key] = int(owner[key])
                else:
                    branch = base / "cross" / c / (label + "-" + order)
                    path = branch / "donor.pb"
                    change_order(path, x, tree, given, check)
                    anchor = broad[c]
                    restored = Path(anchor["snapshot"])
                    for name, rounds, end in [
                        ("step0", 1, 2),
                        ("step2", 1, 4),
                        ("tail4", 2, 8),
                    ]:
                        dst = branch / name
                        cmd = command(pre / "bin/larch3", anchor, restored, dst, rounds)
                        if end == 2:
                            cmd.extend(["--donor", path])
                        data, steps = invoke(
                            pre,
                            dst,
                            cmd,
                            owners[c],
                            15,
                            check or (dst / "check.stdout").exists(),
                        )
                        launch.append(
                            {
                                "case": c,
                                "labels": label,
                                "order": order,
                                "horizon": end,
                                **data,
                            }
                        )
                        if end == 2:
                            folder = dst
                            require(
                                steps[1]["accepted"]
                                and steps[1]["offered_total"] == score
                                and digest(dst / "run/donor-000000.pb") == digest(path),
                                "admission",
                            )
                            record["delivery"] = steps[1]["total"]
                        require(steps[-1]["jobs"] == 2 * rounds, "interrupted")
                        for i in range(rounds):
                            record[f"job{end - 2 * i}"] = steps[-i - 1]["total"]
                        restored = dst / "run" / steps[-1]["snapshot"]
                delivered = folder / "run/grammar-000001/witness.pb"
                record["delivered_shape"] = fingerprint(ordered(delivered)[0])
                record["delivered_bytes"] = digest(delivered)
                records.append(record)
                print(*record.values(), flush=True)
    require(len(records) == 8 and len(launch) == 12, "coverage")
    for tag, rows in [("cross", records), ("cross-receipts", launch)]:
        file = base / f"{tag}.tsv"
        table(file, rows, check=check or file.exists())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.check)
