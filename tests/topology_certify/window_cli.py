"""Reprice window and band donors and check the paths clock on each generation."""

import argparse
import json
from itertools import groupby
from pathlib import Path
from tempfile import TemporaryDirectory

from construct_cli import independent
from joint_cli import check_literal, invoke, replay
from repl import load_fixture, require
from replay import native, parse_tree

REGION = (
    (("b", ("i", "a")), ("d", (("f", "h"), (("e", "c"), "g")))),
    b"ACCACACCCCCAACACACACAACC",
    (
        b"CCACCCAACCAAACCCAACCCAAA",
        b"ACCACCCACAACAAACCAAAACAA",
        b"CCCACACCAAACACCCAAAACACC",
        b"AAACCCAACAACACCACCAAAAAC",
        b"CCCCCAACCAACCCAACCCACCAA",
        b"ACACACCCCCAACAACAAAACACA",
        b"ACCCAACACCACCCAACCCAACAC",
        b"CCCCCCAAACCAACCAACCCACCA",
        b"CAACCCAACAACCACCACCACAAA",
    ),
)
BAND = (
    ((("e", ("g", "d")), (("a", "f"), "c")), "b"),
    b"CACCACAAACACCCCCAAACCAAACCCACCA",
    (
        b"CAACAACCACCCCCAAACCCCCACACCACCA",
        b"ACACACCACCCCAACCCAACCCAAACAAACC",
        b"AAAAAACAAACACCCCCACACCCCACCCACA",
        b"ACCCCCCACACCCCAACCCCAAAACACCCCA",
        b"CCCCAAACAAACAACAAAACCAAAACCACAC",
        b"CAAAAAACCACCCCCCCCCCAACCCCAAAAA",
        b"ACAACCACCAAAACCCAACACCAAAAACAAA",
    ),
)


def fixture(root, name, data, fan=False):
    shape, ref, rows = data
    leaves = {chr(97 + i): row for i, row in enumerate(rows)}
    src = load_fixture(
        root / (name + ".pb"), ref, leaves, [tuple(leaves) if fan else shape]
    )
    return src, leaves, ref


def checked(data, path):
    src, leaves, ref = data
    require(
        parse_tree(native(path), literal=True)[0]
        == parse_tree(native(src), literal=True)[0],
        "observations",
    )
    return independent(path, leaves, ref)


def groups(path):
    graph = native(path)
    _, children, root, _, _ = parse_tree(graph, literal=True)
    found = set()

    def visit(i):
        if not children[i]:
            return frozenset([graph.names[i]])
        family = frozenset.union(*(visit(j) for j in children[i]))
        found.add(family)
        return family

    visit(root)
    return found


def donor(exe, data, mode, limit=5000000, denied=False):
    src = data[0]
    dest = src.with_name(src.stem + "-" + mode + ("-limit" if denied else "") + ".pb")
    stdout = invoke(
        [
            exe,
            "joint",
            "--construct-donor",
            src,
            mode,
            dest,
            str(limit),
            str(64 << 20),
            "30000",
        ],
        src.parent,
        2 if denied else 0,
    )
    head, *fields = stdout.split()
    row = dict(v.split("=", 1) for v in fields)
    require(
        head == "construct" and len(fields) == len(row) and int(row["work"]) <= limit,
        row,
    )
    if denied:
        require(row["status"] == "limit" and not dest.exists(), row)
        return row
    require(
        row["status"] == "offered" and checked(data, dest) == int(row["terminal"]), row
    )
    require(checked(data, src) == int(row["literal"]), row)
    if row["reason"] == "neutral":
        require(
            mode == "neutral"
            and row["terminal"] == row["literal"]
            and groups(src) != groups(dest),
            row,
        )
    else:
        require(
            row["reason"] == "strict" and int(row["terminal"]) < int(row["literal"]),
            row,
        )
    return row


def events(directory):
    return [
        json.loads(x) for x in (directory / "LEDGER.jsonl").read_text().splitlines()
    ]


def shared(exe, data, name, *options, clock=False, invalid=False):
    src = data[0]
    target = src.parent / name
    cmd = [
        exe,
        "joint",
        "--shared-grammar",
        "--source",
        src,
        "--out",
        target,
        "--unguided",
        "--rounds",
        "1" if clock else "0",
        "--proof-candidates",
        "0",
        "--proof-work",
        "250000",
        *options,
    ]
    invoke(cmd, src.parent, 2 if invalid else 3)
    if invalid:
        require(not target.exists(), "invalid paths clock accepted")
        return None
    summary = json.loads((target / "RESULT.json").read_text())
    require(
        not summary["pending"]
        and check_literal(target / "witness.pb", summary)[0]
        == summary["best_checked"]["TOTAL"],
        "shared witness",
    )
    if clock:
        return target
    replay(exe, target, summary)
    (offer,) = [r for r in events(target) if r["event"] == "construct"]
    (adopted,) = [
        r
        for r in events(target)
        if r["event"] == "commit" and r["reason"] == "construct"
    ]
    require(
        adopted["accepted"]
        and adopted["total"]
        <= offer["terminal"]
        == checked(data, target / "construct-000000.pb"),
        offer,
    )
    return offer


def run(exe, root):
    region = fixture(root, "region", REGION)
    band = fixture(root, "initial", BAND)
    fan = fixture(root, "fan", BAND, True)
    for mode, cost in (("window", 71), ("larger", 69), ("shift", 69), ("neutral", 75)):
        r = donor(exe, region, mode)
        require(int(r["terminal"]) == cost and int(r["windows"]) > 0, r)
        require(
            r["refinements"] == "0"
            and (r["reason"] == "neutral") == (mode == "neutral"),
            r,
        )
        if mode == "shift":
            require(
                r["count"] == "2"
                and r["shifted"] == "1"
                and all(
                    int(r[k]) > 0
                    for k in (
                        "second_offers",
                        "changed_sites",
                        "span",
                        "carried",
                        "kept",
                    )
                ),
                r,
            )
            donor(exe, region, mode, int(r["work"]) - 1, True)
        other = donor(exe, fan, mode)
        require(
            other["refinements"] == "1"
            and other["start"] == "81"
            and other["reason"] == "strict",
            other,
        )
        # Repeated neutral construction stops when the admitted chart stays flat.
        p = shared(
            exe,
            region,
            "shared-" + mode,
            "--construct",
            mode,
            "--construct-passes",
            "3" if mode == "neutral" else "1",
        )
        require(
            p["reason"] == r["reason"] and p["terminal"] == cost and not p["moves"], p
        )
    for mode in ("band", "band-only", "band-direct", "band-uniform"):
        r = donor(exe, band, mode)
        require(
            r["offers"] == "7" and r["terminal"] == ("71" if mode == "band" else "72"),
            r,
        )
        reserve = 0 if mode == "band-only" else 2
        require(
            int(r["reserved"]) == reserve
            and int(r["scans"]) == 3 + reserve
            and int(r["local_checks"]) == (9 if mode == "band" else 0),
            r,
        )
    p = shared(exe, band, "shared-band", "--construct", "band")
    require(p["terminal"] == 71 and p["reserved"] == 2 and len(p["moves"]) == 2, p)

    for position in ("0", "5", "7", "off"):
        folder = shared(
            exe,
            region,
            "jobs-" + position,
            "--paths-after",
            position,
            "--slice-jobs",
            "28",
            clock=True,
        )
        jobs = [
            e
            for e in events(folder / "search-000000")
            if e["event"] == "enrichment-job"
        ]
        require(jobs, "no producer events")
        seen = 0
        for _, batch in groupby(jobs, key=lambda e: e["generation"]):
            sequence = list(batch)
            for i, job in enumerate(sequence):
                if job["kind"] == "paths":
                    require(position == str(i) and job["depth"] == 3, job)
                    seen += 1
                else:
                    require(str(i) != position, job)
        require(bool(seen) == (position != "off"), (position, jobs))
    for value in ("14", "-1", "bad"):
        shared(
            exe,
            region,
            "bad-" + value,
            "--paths-after",
            value,
            clock=True,
            invalid=True,
        )
    shared(exe, region, "no-search", "--paths-after", "0", invalid=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser()
    cli.add_argument("binary", type=Path)
    with TemporaryDirectory() as temp:
        run(cli.parse_args().binary.resolve(), Path(temp))
