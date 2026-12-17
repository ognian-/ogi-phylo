"""Reissue the 101 unpriced rows or the full d10 transfer from frozen inputs."""

import json
from argparse import ArgumentParser
from collections import Counter
from hashlib import sha256
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

import numpy as np
from horizons_signal_extra import run as rerun
from horizons_signal_gate import study
from horizons_signal_setup import BEFORE
from horizons_signal_summary import summarize
from repairs_signal import digest, require


def check(root, allrows=False):
    old = root.parent / BEFORE
    saved = root / "signal"
    pins = {
        old
        / "branch/issued/source.pb": "9d13e98730fb8ccc2763c34cddcee58e597ebbf23c1fe27d0d35c3a167110aee",
        old
        / "branch/issued/proof.txt": "d4165805a281197dd45fed68a2ffa4cd2f41523dffcab30af730a7d92a4f6223",
        old
        / "growth/paths.so": "373373035743e3eb13fab9565fc510169d5c434c5ffd43100d326db10a9a9259",
        root
        / "branch/nearest5.json": "d83e033431dd92cf5b678b089a2218f75f2fe0d9aa172d11fd3bbe442da24a6e",
        saved
        / "all.gate": "d7008939eca7f94addcc047647330bfb3041dff1f397245ac5ee349398344e6e",
        saved
        / "deferred.json": "ab8022e476c609cf89ddff37dadbbdaecf8856e2ac5641b36355b04d88a75ed0",
    }
    for p, h in pins.items():
        require(digest(p) == h, f"input drift in {p}")
    h = sha256()
    for i in range(56):
        name = "remaining" + (f".{i}" if i else "") + ".points"
        h.update((old / "branch" / name).read_bytes())
    require(
        h.hexdigest()
        == "f203615ec2d55779dc8dcfcb9eb4c08996f8f4baab289385ffad28f095754b37",
        "vectors",
    )
    roster = json.loads((root / "branch/nearest5.json").read_text())
    gate = np.loadtxt(saved / "all.gate", dtype=int)
    ids = [i for i in roster["broad"] if not gate[i, 0]]
    require(len(ids) == len(set(ids)) == 101, "tail")
    with TemporaryDirectory(dir=root.parent, prefix="signal-tail.") as work:
        scratch = Path(work)
        d = scratch / "signal"
        d.mkdir()
        (scratch / "branch").symlink_to(root / "branch")
        (d / "anchors.json").symlink_to(saved / "anchors.json")
        source = Path(__file__).parent
        flags = ["c++", "-std=c++20", "-O3", "-Wall", "-Wextra", "-Werror"]
        run([*flags, source / "horizons_signal.cpp", "-o", d / "split"], check=True)
        for lib in ["soft", "gate"] if allrows else ["soft"]:
            run(
                [
                    *flags,
                    "-shared",
                    "-fPIC",
                    source / f"horizons_signal_{lib}.cpp",
                    "-o",
                    d / f"{lib}.so",
                ],
                check=True,
            )
        if allrows:
            study(scratch, "all")
            require(
                digest(d / "all.gate") == pins[saved / "all.gate"], "gate disagreement"
            )
        else:
            (d / "all.gate").symlink_to(saved / "all.gate")
        rerun(scratch, 0, 1)
        summarize(scratch)
        require(
            digest(d / "deferred.json") == pins[saved / "deferred.json"],
            "ledger disagreement",
        )
        ledger = json.loads((d / "deferred.json").read_text())["outcomes"]
        reasons = Counter(ledger[str(i)] for i in ids)
        require(reasons == Counter(cut=14, laminar=48, fan=39), "unresolved tail")
        print("Replayed 101 new exclusions", reasons, flush=True)
        if allrows:
            rerun(scratch, 0, 1, True)
            summarize(scratch, allrows=True)
            require(
                digest(d / "full.json")
                == digest(saved / "full.json")
                == "50b6e5bccf16c63a972d268565ea74ad3f08547f9b99dcd6cd9b53d96c7ce268",
                "broader ledger disagreement",
            )
            from horizons_signal_extended import extend

            extend(d, 0, 1)
            statuses = Counter(
                json.loads(p.read_text())["status"]
                for p in (d / "extended").glob("*.closed.json")
            )
            require(statuses == Counter(sat=21, unsat=1), "expanded menus")
            r = json.loads((d / "extended/defer-1629.closed.json").read_text())
            require(r["status"] == "unsat" and r["nodes"] == 38, "limit check")
            print("Replayed full transfer and larger domains", statuses)


if __name__ == "__main__":
    cli = ArgumentParser()
    cli.add_argument("root", type=Path)
    cli.add_argument("--all", action="store_true")
    args = cli.parse_args()
    check(args.root.resolve(), args.all)
