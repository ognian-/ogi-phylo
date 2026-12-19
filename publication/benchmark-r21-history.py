#!/usr/bin/env python3
"""Tabulate the d10 historical diagnostics. Only --refresh runs the archived readers."""

import csv
import re
import subprocess
import sys
from argparse import ArgumentParser
from ast import literal_eval
from hashlib import sha256
from pathlib import Path

READERS = {
    "profiles": "cdfbbac4559d4bb625b48acb9f0db9e0996e1c16f51427df622c549cbfb98b07",
    "strip": "0e2e3c3de22dab3d1ba712a7d92d5dfa3c487b1b90c307e6b5d28b242d7c7932",
    "lift": "de871a1dfb640c38e622a80948e110db495a6c37f4c5509395d31c83f3263026",
    "late": "a6029d6c19d9174c1e23a355bfddd0d7cfc144a2ac155d90aa2c21781350efc6",
    "stages": "057ef3d78a858791e876d8bd907e6f9d83a77583c5aaf317560b77fb204593cf",
}
DATA = {
    "growth/prices.so": "e285ca4ef0eca6a71547143d5e365b8a764ba20ad2963845d80a3edb24f9a0d1",
    "growth/chart.so": "ce379a1dc21b18d14a07a4c7c7cc96a6c9836246bb9a4b366d72cd448bc39777",
    "branch/inputs.npz": "77fd07b68e3550b9662a2ed4106239ba291c08453b7a98dd7e6474a301bd0cab",
}


def table(name, header, rows):
    fields = header.split()
    with (dest / f"R21-history-{name}.tsv").open("x", newline="") as out:
        writer = csv.writer(out, delimiter="\t", lineterminator="\n")
        writer.writerow(fields)
        for row in rows:
            assert len(row) == len(fields)
            writer.writerow(row)


def measurements():
    history = root / "larch3-r21.e5SIe8JE/history"
    for folder, pins in [
        (history, {f"{k}.py": v for k, v in READERS.items()}),
        (cursor, DATA),
    ]:
        for name, digest in pins.items():
            if sha256((folder / name).read_bytes()).hexdigest() != digest:
                raise ValueError(f"changed input {name}")
    samples = {}
    for name in READERS:
        file = history / (name + (".log" if name == "stages" else ".out"))
        data = file.read_bytes()
        if args.refresh:
            result = subprocess.check_output(
                [sys.executable, "-B", history / f"{name}.py", root]
            )
            if result != data:
                (dest / file.name).write_bytes(result)
                raise ValueError(f"reader result differs for {name}")
        samples[name] = data.decode().splitlines()
    return samples


def roles(samples):
    assert samples["lift"][0] == "199 180"
    totals, origin, removed = {}, [], {}
    name = role = None
    for line in samples["lift"][1:]:
        if line.startswith(" "):
            assert name and role
            for source, (count, charge) in literal_eval(line.strip()).items():
                phase, step = literal_eval(source)
                origin.append(
                    [name, role, phase, step, count, charge if name != "branch" else "-"]
                )
        else:
            name, role, *metrics = line.split()
            totals[name, role] = metrics
    for line in samples["strip"]:
        name, role, count, rest = line.split(maxsplit=3)
        seen, delta, release = literal_eval("[" + rest.replace("} {", "}, {") + "]")
        assert seen["bad"] == 0 and not any(delta.values())
        assert seen.get("same", 0) + seen.get("neutral", 0) == int(count)
        removed[name, role] = (
            seen.get("neutral", 0),
            seen["slots"],
            release.get("neutral", 0),
        )
    rows = []
    for line in samples["profiles"][1:]:
        (
            name,
            role,
            n,
            unique,
            width,
            words,
            comp,
            shared,
            overlap,
            rank2,
            rank_mass,
            hidden,
            lifts,
            chart,
            metric,
            under,
            over,
            missed,
            sites,
        ) = line.split()
        slots, sites2, useful, _, private, _, _, _, charge, gain, _ = totals[name, role]
        neutral, freed, release = removed[name, role]
        assert sites == sites2 and lifts == chart and int(private) == freed
        assert under == over == missed == "0"
        mass = [charge, rank_mass, gain, release] if name != "branch" else ["-"] * 4
        rows.append(
            [
                name,
                role,
                n,
                slots,
                unique,
                width,
                words,
                comp,
                shared,
                overlap,
                rank2,
                hidden,
                metric,
                lifts,
                sites,
                useful,
                private,
                neutral,
                *mass,
            ]
        )
    table(
        "roles",
        "case role rows operands unique_supports median_width median_words median_components "
        "median_repeat overlapping bonus_ge_2 above_diversity metric_gt_contact attachment_lifts "
        "sites informative_sites private_uses neutral_rows weighted_rhs weighted_bonus "
        "weighted_attachment freed_capacity",
        rows,
    )
    table("origins", "case role latest_family round rows weighted_rhs", origin)


def rounds():
    records = []
    for name, expected in (("search", 5), ("deeper", 9)):
        i = 0
        for line in (cursor / f"growth/{name}.log").read_text().splitlines():
            if line.startswith("mutations "):
                _, pivots, tail = line.split(maxsplit=2)
                counts, eligible = tail.rsplit(" ", 1)
                priced = literal_eval(counts)
            elif line.startswith("coupled "):
                _, hits, tail = line.split(maxsplit=2)
                stats, _, kept, pairs = tail.rsplit(" ", 3)
                apart, overlap = literal_eval(stats)
                assert (
                    int(pivots) * (int(eligible) + (int(pivots) - 1) / 2)
                    == apart[0] + overlap[0]
                )
            elif line.startswith("joint "):
                _, rows, score, _, paid, _ = line.split(maxsplit=5)
                records.append(
                    [
                        name,
                        i,
                        pivots,
                        *priced,
                        eligible,
                        apart[0],
                        overlap[0],
                        apart[6],
                        overlap[6],
                        hits,
                        kept,
                        pairs,
                        rows,
                        paid,
                        score,
                    ]
                )
                i += 1
        assert i == expected
    table(
        "rounds",
        "family round pivots mutations chart_queries chart_visits chart_caps chart_lifts "
        "eligible disjoint_pairs overlapping_pairs disjoint_lp_hits overlapping_lp_hits "
        "union_hits new_operands kept_pairs bank_rows paid_pairs fitted_floor",
        records,
    )


def stages(samples):
    lines = samples["stages"]
    assert lines[1] == "unmapped 0"
    rows = []
    for line in lines[2:15]:
        name, count, tail = line.split(maxsplit=2)
        kinds, score, direct, mass, union = tail.rsplit(" ", 4)
        (width,) = literal_eval(kinds)
        role = {7: "r", 3: "t"}[width]
        rows.append([name, role, count, score, direct, f"{float(mass):.6f}", union])
    assert sum(int(x[4]) for x in rows) == 69
    assert sum(int(x[6]) for x in rows) == 1917
    table(
        "stages",
        "first_stored role claims fitted_floor pass6_paid pass6_weighted_rhs union_628",
        rows,
    )
    assert lines[16].startswith("top ")
    central = literal_eval(lines[16][4:])
    assert central == [
        (32, 78, 1, 884),
        (28, 50, 0, 295),
        (29, 50, 0, 295),
        (30, 47, 0, 294),
    ]
    late = samples["late"]
    assert late[-1] == "verified all 1053600 24" and late[-3] == "participation 29 144"
    survival = re.findall(r"\d+", late[3].replace("np.int64", ""))
    assert list(map(int, survival)) == [
        884,
        14,
        869,
        10,
        24,
        869,
        14,
        15,
        1,
        21066,
        0,
        150,
    ]


if __name__ == "__main__":
    if not __debug__:
        raise RuntimeError("run with assertions enabled")
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument(
        "--refresh", action="store_true", help="repeat the five numerical readers"
    )
    args = parser.parse_args()
    root = args.archive.resolve(strict=True)
    cursor = root / "atg-cursors.dIplKHsI"
    dest = args.output
    dest.mkdir(parents=True, exist_ok=False)
    samples = measurements()
    roles(samples)
    rounds()
    stages(samples)
