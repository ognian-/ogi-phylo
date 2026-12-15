"""Public D2 contact steering and session profile reuse through grammar changes."""

import json
import sys
import tempfile
from pathlib import Path

from joint_cli import invoke
from joint_g4 import run
from repl import load_fixture, require, score_tree
from replay import native, parse_tree


def founder(root):
    # First founder of the fixed D2 comparison. Seven active tips plus
    # eleven reference copies. The exact seven-tip optimum is 48.
    leaves = {
        f"x{i:02}": word
        for i, word in enumerate(
            (
                b"CACCCACAACGTTCAT",
                b"ACCGCTCCACTAGGCA",
                b"ACAACACCAATAGGAC",
                b"CGAACAGAACCCACAA",
                b"AGCCAAACACGCACCC",
                b"TTTGCAAAGCGCGCAC",
                b"GGCTGTACTGAACGAG",
            )
        )
    }
    tree = ((("x03", "x00"), "x02"), ("x06", (("x01", "x04"), "x05")))
    for i in range(7, 18):
        name = f"x{i:02}"
        leaves[name] = b"A" * 16
        tree = tree, name
    return load_fixture(root / "source.pb", b"A" * 16, leaves, [tree]), leaves


def price(path, leaves, sites):
    graph = native(path)
    _, children, root, _, _ = parse_tree(graph, literal=True)

    def visit(node):
        if not children[node]:
            return graph.names[node].decode()
        return tuple(visit(child) for child in children[node])

    def pick(word):
        return bytes(word[s - 1] for s in sites)

    (tree,) = children[root]
    return score_tree(
        visit(tree), {k: pick(v) for k, v in leaves.items()}, pick(graph.reference)
    )[0]


def exercise(binary, root):
    source, leaves = founder(root)
    flags = ["--contacts", "4", "--bundle-trials", "9", "--shape-work", "100000000"]
    baseline = None
    for order, pricing, keep in (
        ("pilot", "check", True),
        ("contraction", "check", True),
        ("spectral", "check", True),
        ("spectral", "bank", True),
        ("spectral", "bank", False),
        ("spectral", "direct", False),
    ):
        tag = f"{order}-{pricing}-{keep}"
        out, result, events = run(
            binary,
            root,
            source,
            tag,
            *flags,
            "--bundle-order",
            order,
            "--bundle-pricing",
            pricing,
            *(["--persistent-mib", "8"] if keep else []),
            "--memory-mib",
            "2048",
            status="bounded",
            rounds=2,
        )
        require(result["lower_bound"] <= 48 <= result["upper_bound"], result)
        requests = [r for r in events if r["event"] == "request"]
        require(len(requests) == 2 and all(r["verified"] for r in requests), requests)
        first, second = requests
        require(second["generation"] > first["generation"], second)
        require(first["positive_triples"] == first["pilot_triples"] == 40, first)
        require(first["mode_iterations"] == (12 if order == "spectral" else 0), first)
        require(second["positive_triples"] == second["mode_iterations"] == 0, second)
        if keep:
            require(
                first["persistent_hits"]
                == 0
                < second["persistent_hits"]
                <= second["bank_hits"],
                second,
            )
            peak = result["settings"]["persistent_peak_bytes"]
            require(0 < second["persistent_bytes"] <= peak <= 8 << 20, result)
        else:
            require("persistent_hits" not in second, second)
        menus = []
        for request in requests:
            base = out / f"request-{request['id']:06}"
            trace = json.loads(base.with_suffix(".json").read_bytes())
            info = trace["bundles"]
            sites = info["pilot_positions"]
            require(
                info["order"] == order and len(set(sites)) == info["pilot_sites"] == 8,
                info,
            )
            require(
                info["pilot_complete"]
                and info["pilot_work"] <= info["work"] <= request["work"],
                info,
            )
            require(
                info["pilot_base"]
                == price(out / request["snapshot"] / "witness.pb", leaves, sites),
                info,
            )
            winner = info["prices"][info["winner"]]
            require(
                (winner["total"], winner["ua"])
                == (request["total"], request["actual_ua"]),
                winner,
            )
            tree = base.with_suffix(".pb")
            if request == first:
                require(winner["mode_rank"] is not None, winner)
                require(winner["pilot_total"] == price(tree, leaves, sites), winner)
            for row in info["prices"]:
                if row["mode_rank"] is not None:
                    require(
                        row["contacts"]
                        == len(set(row["ids"]))
                        == len(set(row["key_hashes"]))
                        == 3,
                        row,
                    )
                    require(row["pilot_total"] < info["pilot_base"], row)
            menus.append(
                (
                    [(p["ids"], p["total"], p["ua"]) for p in info["prices"]],
                    tree.read_bytes(),
                )
            )
        if order == "spectral":
            if baseline is not None:
                require(baseline == menus, tag)
            baseline = menus

    out, result, _ = run(
        binary,
        root,
        source,
        "partial",
        *flags,
        "--bundle-order",
        "spectral",
        "--bundle-pricing",
        "check",
        "--request-work",
        "110000",
        "--persistent-mib",
        "8",
        status="bounded",
        rounds=1,
    )
    q = json.loads((out / "request-000000.json").read_bytes())["bundles"]
    require(0 < q["pilot_triples"] < q["pilot_eligible"] and not q["pilot_complete"], q)
    require(
        q["mode_iterations"] == 0 and q["trials"] > 0 and result["upper_bound"] >= 48, q
    )
    for i, args in enumerate(
        (
            ["--contacts", "2", "--bundle-order", "spectral"],
            ["--contacts", "1", "--bundle-order", "pilot"],
            ["--contacts", "2", "--bundle-order", "contraction"],
            ["--contacts", "4", "--bundle-order", "spectral", "--preserve-clade"],
            ["--persistent-mib", "10"],
            ["--contacts", "3", "--persistent-mib", "0"],
            ["--contacts", "4", "--persistent-mib", "1024", "--memory-mib", "2048"],
            ["--contacts", "4", "--persistent-mib", str(2**64 - 1)],
            ["--contacts", "4", "--persistent-mib", "1", "--bundle-pricing", "direct"],
        )
    ):
        target = root / f"invalid-{i}"
        invoke(
            [
                binary,
                "joint",
                "--shared-grammar",
                "--source",
                source,
                "--out",
                target,
                *args,
            ],
            root,
            2,
        )
        require(not target.exists(), args)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as work:
        exercise(Path(sys.argv[1]).resolve(), Path(work))
