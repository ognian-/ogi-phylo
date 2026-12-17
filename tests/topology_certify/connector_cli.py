"""Strengthen disconnected all-terminal projections in an imported bank."""

import hashlib
import subprocess
import sys
import tempfile
from itertools import combinations
from pathlib import Path

from counter_cli import POINTS, VALID, run
from repl import bound, require
from shape_cli import conflict_triangles
from shell_replay import verify
from wide_cli import MEMORY, MILLIS, WORK

# Each of the two wide projections combines the four words of an observed
# binary square with the four even-parity words of another triple, sharing
# just the reference. Seven words pay six changes. The unit graph has four
# components and one unobserved word touches at most three of them. Two
# connectors raise the floor to eight, attainable by joining the square
# at cost three and the triple at cost five. The last square is connected.
SUPPORTS = ((1, 2, 4, 5, 6), (7, 8, 10, 11, 12), (1, 2))


def checkpoint(base, strengthened=False, forged=False):
    header, r1, r2, p1, p2 = base.splitlines()
    require(header == "BANK1 12 30 12 2 0", "premises changed")
    rows, recipes = [r1, r2], [p1, p2]
    for i, sites in enumerate(SUPPORTS):
        strong = strengthened and i < 2
        h = 4 if forged and i == 0 else 3 if strong else 1
        rows.append(f"R {h} 1 {len(sites)} " + " ".join(f"{j - 1} 1" for j in sites))
        recipes.append(
            f"P {6 if strong else 5} {h} {len(sites)} "
            + " ".join(f"{j} 1" for j in sites)
        )
    # Preserve the multiplier recipe. The cleared RHS of this rounded
    # primitive changes from ceil(1/2) to ceil(3/2).
    rows.append(f"R {2 if strengthened else 1} 1 5 0 1 1 1 3 1 4 1 5 1")
    recipes.append("K 2 1 2 1")
    return "\n".join(["BANK1 12 30 12 5 1", *rows, *recipes, ""])


def probe(owner, base, trial):
    # All twelve square supports are connected. Extending any one
    # square to its parity triple erases the distinct-word excess:
    # four words minus one, minus three singleton floors. The four
    # isolated observations need two connectors. Recover this debit
    # before the ordinary growth filter discards the extension.
    _, r1, r2, p1, p2 = base.splitlines()
    rows, primitives = [r1, r2], [p1, p2]
    for k in range(0, 12, 3):
        for i, j in combinations(range(k, k + 3), 2):
            rows.append(f"R 1 1 2 {i} 1 {j} 1")
            primitives.append(f"P 5 1 2 {i + 1} 1 {j + 1} 1")
    path = owner / "squares.bank"
    path.write_text("\n".join(["BANK1 12 30 12 14 0", *rows, *primitives, ""]))
    exchange = ("--exchange-growth", "1", "24")
    options = (*exchange, "--connectors")
    control = trial("squares-control", path.name, options)
    require(
        control["lower"] == 18
        and not control["exchange_kept"]
        and not control["connector_probes"],
        control,
    )
    for count, kept in ((1, 1), (1000000, 4)):
        name = f"probe-{count}"
        result = trial(name, path.name, (*options, "--probe-connectors", str(count)))
        require(
            result["lower"] == 20
            and result["probe_connectors"] == count
            and 0 < result["connector_probes"] <= count
            and result["exchange_kept"] == kept,
            result,
        )
        emitted = [
            line
            for line in (owner / (name + ".bank")).read_text().splitlines()
            if line.startswith("P 6 ")
        ]
        require(
            len(emitted) == len(set(emitted)) == kept
            and set(emitted)
            <= {f"P 6 2 3 {i} 1 {i + 1} 1 {i + 2} 1" for i in range(1, 13, 3)},
            emitted,
        )
    for count, reserved in ((1, 1), (1024, 23), (1024, 1)):
        flags = (*options, "--regrow-connectors", str(count), "42", str(reserved))
        result = trial(f"regrow-{count}-{reserved}", path.name, flags)
        require(
            0 < result["regrow_checks"] <= count
            and result["regrow_starts"] > 0
            and result["regrow_seed"] == 42
            and result["regrow_offered"] <= 24 - reserved
            and result["regrow_offered"] == result["exchange_kept"]
            and not result["connector_probes"],
            result,
        )
        if count == 1024:
            require(result["lower"] == 20 and result["regrow_offered"] > 0, result)
    for args in (
        (*options, "--regrow-connectors", "0", "42", "1"),
        (*options, "--regrow-connectors", "1000001", "42", "1"),
        (*options, "--regrow-connectors", "1", "42", "24"),
        (*exchange, "--regrow-connectors", "1", "42", "1"),
        ("--connectors", "--regrow-connectors", "1", "42", "1"),
        (*options, "--probe-connectors", "0"),
        (*options, "--probe-connectors", "1000001"),
        (*exchange, "--probe-connectors", "1"),
        ("--connectors", "--probe-connectors", "1"),
    ):
        trial("bad-probe", path.name, args, invalid=True)


def check(binary, owner):
    conflict_triangles(binary, owner)
    (owner / "points.txt").write_bytes(VALID)
    run(binary, owner, "initial.txt", rounds=0, bank_out="base.bank")
    base = (owner / "base.bank").read_text()
    seed = checkpoint(base)
    strong = checkpoint(base, True)
    (owner / "seed.bank").write_text(seed)

    def trial(tag, source="seed.bank", flags=("--connectors",), **kwargs):
        return run(
            binary,
            owner,
            tag + ".proof",
            bank_in=source,
            bank_out=tag + ".bank",
            rounds=0,
            points=(*flags, *POINTS),
            **kwargs,
        )

    original = trial("ordinary", flags=())
    require(
        (owner / "ordinary.bank").read_text() == seed and original["lower"] == 16,
        original,
    )
    raised = trial("strong")
    require(
        (owner / "seed.bank").read_text() == seed
        and (owner / "strong.bank").read_text() == strong,
        raised,
    )
    require(
        raised["connector_scans"] == 3
        and raised["connector_raised"] == 2
        and raised["connector_extra"] == 4
        and raised["connector_cuts"] == 1
        and raised["published"]
        and raised["lower"] == 18,
        raised,
    )
    for name, flags in (("copy", ()), ("again", ("--connectors",))):
        result = trial(name, "strong.bank", flags)
        require(
            result["lower"] == 18 and (owner / (name + ".bank")).read_text() == strong,
            result,
        )
        if flags:
            require(result["connector_raised"] == 0, result)
    (owner / "forged.bank").write_text(checkpoint(base, True, True))
    trial("forged", "forged.bank", invalid=True)
    trial("duplicate", flags=("--connectors", "--connectors"), invalid=True)
    run(
        binary,
        owner,
        "missing.proof",
        rounds=0,
        points=("--connectors", *POINTS),
        invalid=True,
    )
    trial("stop", work=raised["intake_work"] + 32, stop="work_limit")
    probe(owner, base, trial)
    # The index pin applies before strengthening. Integer screening, in
    # contrast, must see the increased debits. This point pays two on each
    # disconnected panel, one on the connected panel, four on the bridge.
    pin = hashlib.sha256(seed.encode()).hexdigest()
    (owner / "seed.idx").write_text(f"ACTIVE1 {pin} 6 2\nA 0\nA 1\n")
    x = [int(i in {1, 4, 6, 9}) for i in range(30)]
    (owner / "points.txt").write_text("POINTS2 1 30 " + " ".join(map(str, x)))
    args = [
        binary,
        "joint",
        "--widen-counter",
        "source.pb",
        "certify.stdout",
        "active.proof",
        6,
        20000,
        0,
        WORK,
        MEMORY,
        MILLIS,
        "--bank-out",
        "active.bank",
        "--bank-in",
        "seed.bank",
        "--connectors",
        "--compact-out",
        "new.idx",
        "--compact-in",
        "seed.idx",
        *POINTS,
    ]
    proc = subprocess.run(
        list(map(str, args)),
        cwd=owner,
        timeout=60,
        capture_output=True,
        text=True,
        check=True,
    )
    stats = bound["fields"](proc.stdout.split()[1:])
    require(
        stats["compact_exact"] == 2
        and stats["compact_hits"] == 1
        and stats["lower"] == 18,
        stats,
    )
    new_pin = hashlib.sha256(strong.encode()).hexdigest()
    require(
        (owner / "new.idx").read_text().startswith(f"ACTIVE1 {new_pin} 6 "),
        "stale sidecar",
    )
    for p in (owner / "points.txt", *owner.glob("*.bank"), *owner.glob("*.idx")):
        p.unlink()
    result, _ = verify(
        binary, owner, name="check-connectors", proof="strong.proof", witness=False
    )
    require(result["proof_version"] == 5 and result["lower_bound"] == 18, result)
    result, _ = verify(
        binary, owner, name="check-probes", proof="probe-1000000.proof", witness=False
    )
    require(result["proof_version"] == 5 and result["lower_bound"] == 20, result)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as work:
        check(Path(sys.argv[1]).resolve(strict=True), Path(work))
