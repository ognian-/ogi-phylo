"""Fresh-process active-bank selection, exact recovery and full-bank replay."""

import hashlib
import subprocess
import sys
import tempfile
from pathlib import Path

from counter_cli import VALID, replace_point, run
from repl import bound, require
from round_cli import ROUNDED, triangles
from shape_cli import conflict_triangles
from shell_replay import verify
from wide_cli import MEMORY, MILLIS, WORK


def encode(bank, ids):
    pin = hashlib.sha256(bank.read_bytes()).hexdigest()
    lines = [f"ACTIVE1 {pin} 18 {len(ids)}", *(f"A {i}" for i in ids)]
    return ("\n".join(lines) + "\n").encode()


def missed(bank, point):
    violated = []
    for i, line in enumerate(bank.read_text().splitlines()[1:19]):
        _, h, _, _, *terms = line.split()
        if sum(
            point[int(j)] * int(v) for j, v in zip(terms[::2], terms[1::2], strict=True)
        ) < int(h):
            violated.append(i)
    return violated


def check(binary, owner):
    conflict_triangles(binary, owner)
    hints = owner / "points.txt"
    hints.write_bytes(VALID)
    pool, cuts = triangles()
    (owner / "pool.txt").write_text(pool)
    (owner / "round.txt").write_text(cuts)
    run(binary, owner, "empty.txt", rounds=0, bank_out="base.bank")
    run(
        binary,
        owner,
        "all.txt",
        rounds=0,
        bank_out="all.bank",
        projections=("pool.txt", 12, "all"),
        points=ROUNDED,
    )
    bank = owner / "all.bank"
    mask = owner / "start.idx"
    input_bytes = bank.read_bytes()
    require(input_bytes.startswith(b"BANK1 12 30 12 14 4\n"), "triangle bank")

    def attempt(tag, index=True, *, bad=False, lp=None, work=WORK, prefix=()):
        new = owner / (tag + ".bank")
        active = owner / (tag + ".idx")
        proof = owner / (tag + ".proof")
        original = mask.read_bytes() if index else None
        arguments = [
            binary,
            "joint",
            "--widen-counter",
            "source.pb",
            "certify.stdout",
            proof,
            6,
            20000,
            0,
            work,
            MEMORY,
            MILLIS,
            "--bank-out",
            new,
            "--bank-in",
            bank,
            *prefix,
            "--compact-out",
            active,
        ]
        if index:
            arguments.extend(["--compact-in", mask])
        if lp is not None:
            arguments.extend(["--reactivate", lp])
        arguments.extend(["--carry", "--converge", "--points", hints])
        result = subprocess.run(
            list(map(str, arguments)),
            check=False,
            cwd=owner,
            capture_output=True,
            text=True,
            timeout=60,
        )
        require(
            bank.read_bytes() == input_bytes
            and (not index or mask.read_bytes() == original),
            "inputs changed",
        )
        if bad:
            require(
                result.returncode == 2
                and not any(p.exists() for p in (new, active, proof)),
                result,
            )
            return
        require(result.returncode == 0, result)
        x = bound["fields"](result.stdout.split()[1:])
        require(
            x["work"]
            == sum(x[k + "_work"] for k in ("intake", "discovery", "replay", "write"))
            <= work,
            x,
        )
        if work < WORK:
            require(
                x["stop"] == "work_limit"
                and not any(p.exists() for p in (new, active, proof)),
                x,
            )
            return
        require(
            x["status"] == "verified"
            and x["bank_published"]
            and x["compact_published"],
            x,
        )
        require(0 < x["compact_work"] <= x["discovery_work"], x)
        require(new.read_bytes() == input_bytes, "full bank modified")
        added = proof.stat().st_size if proof.exists() else 0
        require(
            x["compact_bytes"] == active.stat().st_size
            and x["write_work"] == added + len(input_bytes) + active.stat().st_size,
            x,
        )
        ids = [int(line.split()[1]) for line in active.read_text().splitlines()[1:]]
        require(
            ids == sorted(set(ids))
            and len(ids) == x["compact_kept"]
            and all(0 <= i < 18 for i in ids)
            and active.read_bytes() == encode(new, ids),
            x,
        )
        for i in ids:
            if i >= 14:
                j = 2 + 3 * (i - 14)
                require({j, j + 1, j + 2} <= set(ids), "orphan cut")
        return x

    plain = attempt("plain", False)
    require(plain["lower"] == 20 and plain["active_rows"] == 18, plain)
    mask.write_bytes(encode(bank, []))
    empty = attempt("no-rows")
    require(empty["active_rows"] == 0 and not empty["published"], empty)
    (owner / "warm.txt").write_text("WARM1 12 30 12 14 4 1\nM 14 1 1\n")
    warm = attempt("warm", prefix=("--warm", "warm.txt"))
    require(
        warm["warm_used"] and warm["compact_forced"] == 1 and warm["active_rows"] == 4,
        warm,
    )
    mask.write_bytes(encode(bank, [14, 15, 16, 17]))
    closed = attempt("closed")
    require(
        closed["lower"] == 20
        and closed["compact_loaded"] == 4
        and closed["active_rows"] == 16
        and closed["compact_dependencies"] >= 12,
        closed,
    )
    mask.write_bytes(encode(bank, [0, 1]))
    live = replace_point(owner / "base.bank", 16)
    stale = [0] * len(live)
    stale[12] = 1
    require(
        all(i >= 2 for i in missed(bank, live))
        and any(i < 2 for i in missed(bank, stale)),
        live,
    )
    # A stale point violates active rows. Preserve every dormant violation
    # of each active-bank survivor, even after the first exclusion.
    hints.write_text(
        "POINTS2 64 30\n"
        + "\n".join(" ".join(map(str, p)) for p in [stale] * 62 + [live] * 2)
    )
    hits = attempt("recovered")
    require(
        hits["compact_hits"] == 2
        and hits["compact_exact"] == len(missed(bank, live)) > 1,
        hits,
    )
    require(not hits["point_live"], hits)
    mask.write_bytes(encode(bank, list(range(18))))
    stale_only = attempt("stale-only")
    require(stale_only["compact_hits"] == stale_only["compact_exact"] == 0, stale_only)
    hints.write_bytes(VALID)
    mask.write_bytes(encode(bank, list(range(14))))
    limited = attempt("limited", lp=1)
    more = attempt("expanded", lp=4)
    require(
        limited["compact_restored"] == 1 and limited["compact_priced"] >= 4, limited
    )
    require(
        more["lower"] == 20 and more["compact_restored"] == 4 and more["solves"] >= 2,
        more,
    )
    require(more["compact_exact"] == more["compact_hits"] == 0, more)
    require(more["carry_restores"] == 1 and more["carry_fallbacks"] == 0, more)
    attempt("stop", work=plain["intake_work"] + 32)
    for n in (0, -1, 65537):
        attempt("invalid", bad=True, lp=n)
    valid = encode(bank, [0, 1])
    for body in (
        b"",
        valid[:-4],
        valid + b"A 2\n",
        valid.replace(b" 18 ", b" 19 "),
        valid.replace(b"ACTIVE1 ", b"ACTIVE1 0"),
        encode(owner / "base.bank", [0]),
        encode(bank, [0, 0]),
        encode(bank, [1, 0]),
        encode(bank, [18]),
        encode(bank, [-1]),
    ):
        mask.write_bytes(body)
        attempt("invalid", bad=True)
    for p in (hints, *owner.glob("*.idx"), *owner.glob("*.bank")):
        p.unlink()
    for tag in ("plain", "closed", "expanded"):
        result, _ = verify(
            binary, owner, name="check-" + tag, proof=tag + ".proof", witness=False
        )
        require(result["proof_version"] == 5 and result["lower_bound"] == 20, result)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as work:
        check(Path(sys.argv[1]).resolve(strict=True), Path(work))
