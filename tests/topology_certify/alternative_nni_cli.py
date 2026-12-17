"""Price rooted NNI on explicit grammar alternatives and check the published witness."""

import argparse
import json
from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess

from construct_cli import independent
from joint_cli import invoke, replay
from repl import load_fixture, require, score_tree


def neighbors(t):
    if isinstance(t, str):
        return
    for p, out in (t, t[::-1]):
        if not isinstance(p, str):
            left, right = p
            yield ((left, out), right)
            yield ((right, out), left)
            for u in neighbors(p):
                yield (u, out)


def run(exe, root):
    a = ((("a", "b"), "c"), (("d", "e"), "f"))
    b = ((("a", "c"), "b"), (("d", "f"), "e"))
    ref = b"AAAAGA"
    leaves = dict(
        zip(
            "abcdef",
            [b"TTTCCC", b"GGATCG", b"CTCAGC", b"CCTCCT", b"TGAGTG", b"GAGAGA"],
            strict=True,
        )
    )

    def price(t):
        return score_tree(t, leaves, ref)[0]

    require(
        (
            price(a),
            price(b),
            min(map(price, neighbors(a))),
            min(map(price, neighbors(b))),
        )
        == (24, 25, 24, 23),
        "lost reversal",
    )
    src = load_fixture(root / "input.pb", ref, leaves, [a])
    dag = load_fixture(
        root / "grammar.pb", ref, leaves, [a, b, a[::-1], tuple("abcdef")]
    )
    star = load_fixture(root / "fan.pb", ref, leaves, [tuple("abcdef")])
    foreign = load_fixture(root / "wrong.pb", ref, {**leaves, "b": ref}, [b])

    def quote(
        name,
        mode="ranked",
        slack=2,
        k=4,
        cap=100,
        work=10_000_000,
        memory=1 << 26,
        grammar=dag,
        witness=src,
        bad=False,
    ):
        target = root / (name + ".pb")
        line = invoke(
            [
                exe,
                "joint",
                "--alternative-nni",
                grammar,
                witness,
                target,
                mode,
                *map(str, (slack, k, cap, 788039, work, memory, 30000)),
            ],
            root,
            2 if bad else 0,
        )
        if bad:
            require(not target.exists(), "partial publication")
            return
        tag, *fields = line.split()
        record = dict(f.split("=") for f in fields)
        require(tag == "alternative_nni" and record.pop("status") == "complete", line)
        row = {key: int(value) for key, value in record.items()}
        require(
            row["best"]
            == independent(target, leaves, ref)
            <= row["start"]
            <= row["literal"]
            and row["work"] <= work
            and row["peak_bytes"] <= memory,
            row,
        )
        return row

    row = quote("off")
    require(
        (
            row["best"],
            row["source"],
            row["moves"],
            row["scanned"],
            row["unique"],
            row["novel"],
        )
        == (23, 25, 12, 3, 2, 1)
        and row["hits"] > 0,
        row,
    )
    require(quote("inc", "incumbent")["best"] == 24, "incumbent")
    require(quote("zero", slack=0)["eligible"] == 1, "slack")
    require(quote("limited", cap=1)["truncated"] == 1, "source cap")
    for mode in ("random", "all", "aligned"):
        r = quote(mode, mode, k=8)
        require((r["best"], r["moves"]) == (23, 16), r)
    quote("short", work=row["work"] - 1, bad=True)
    require(quote("exact", work=row["work"])["work"] == row["work"], "exact budget")
    quote("memory", memory=100, bad=True)
    quote("wrong-source", grammar=foreign, bad=True)
    quote("no-source", cap=0, bad=True)
    quote("unknown", mode="bad", bad=True)
    quote("not-binary", witness=star, bad=True)
    r = quote("resolution", "refine-all", witness=star, grammar=star)
    require(
        r["refined"] and r["start"] == price(((("a", "b"), ("c", "d")), ("e", "f"))), r
    )

    def shared(name, *options):
        dest = root / name
        cmd = [
            exe,
            "joint",
            "--source",
            dag,
            "--out",
            dest,
            "--rounds",
            "0",
            "--shared-grammar",
            "--proof-candidates",
            "0",
            "--unguided",
            "--proof-work",
            "1000000",
            *options,
        ]
        proc = subprocess.run(cmd, check=False, capture_output=True, timeout=60)
        require(proc.returncode in (0, 3), proc.stderr)
        summary = json.loads((dest / "RESULT.json").read_bytes())
        replay(exe, dest, summary)
        log = [
            json.loads(line)
            for line in (dest / "LEDGER.jsonl").read_bytes().splitlines()
        ]
        return dest, summary, next(e for e in log if e["event"] == "construct")

    args = ["--construct", "alternatives", "--nni-mode", "all", "--nni-slack", "1"]
    dest, summary, proposal = shared("paid", *args)
    require(
        proposal["source_price"] == 25
        and proposal["terminal"] == 23
        and summary["best_checked"]["TOTAL"] == 23
        and summary["settings"]["nni_slack"] == 1,
        proposal,
    )
    require(
        (dest / "construct-000000.pb").read_bytes() == (root / "off.pb").read_bytes(),
        "different proposal",
    )
    dest, _, proposal = shared("tiny", *args, "--construct-work", "1")
    require(
        proposal["status"] == "limit" and not list(dest.glob("construct-*.pb")),
        proposal,
    )
    for opt in (
        ["--nni-positions", "1"],
        [*args, "--nni-sources", "0"],
        [*args, "--nni-mode", "random"],
        ["--construct", "wide", "--nni-slack", "1"],
    ):
        invoke(
            [
                exe,
                "joint",
                "--source",
                src,
                "--out",
                root / "invalid",
                "--shared-grammar",
                *opt,
            ],
            root,
            2,
        )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("binary", type=Path)
    with TemporaryDirectory() as tmp:
        run(cli.parse_args().binary.resolve(), Path(tmp))
