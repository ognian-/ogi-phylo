"""Fresh-process dormant row recovery, stale point accounting and replay."""

import math
import struct
import subprocess
import sys
import tempfile
from itertools import combinations
from pathlib import Path

from counter_cli import VALID, replace_point, run
from repl import bound, require
from shape_cli import conflict_triangles
from shell_replay import verify
from wide_cli import MEMORY, MILLIS, WORK


def check(binary, owner):
    conflict_triangles(binary, owner)
    points = owner / "points.txt"
    points.write_bytes(VALID)
    run(binary, owner, "empty.txt", rounds=0, bank_out="base.bank")
    base = owner / "base.bank"
    live = replace_point(base, 16)
    stale = live.copy()
    stale[12] = 1
    huge = [2**32 - 1] * 12 + [0] * 18
    examples = [stale, huge] + [live] * 62
    points.write_text(
        "POINTS2 64 30\n" + "\n".join(" ".join(map(str, p)) for p in examples)
    )
    pool = owner / "archive.txt"
    pairs = list(combinations(range(1, 13), 2))
    body = "DORMANT1 12 67\n" + "".join(f"2 {i} {j}\n" for i, j in pairs + [pairs[0]])
    pool.write_text(body)

    def invoke(tag, limit, bank="base.bank", *, bad=False, work=WORK, history=True):
        target = owner / (tag + ".proof")
        new = owner / (tag + ".bank")
        path = owner / (tag + ".history")
        inputs = [base, points, pool, owner / "certify.stdout"]
        saved = [p.read_bytes() for p in inputs]
        args = [
            binary,
            "joint",
            "--widen-counter",
            "source.pb",
            "certify.stdout",
            target,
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
            "--archive",
            pool,
            limit,
        ]
        if history:
            args.extend(["--archive-out", path])
        args.extend(["--converge", "--points", points])
        result = subprocess.run(
            list(map(str, args)),
            check=False,
            cwd=owner,
            capture_output=True,
            text=True,
            timeout=60,
        )
        require(saved == [p.read_bytes() for p in inputs], "mutated input")
        if bad:
            require(
                result.returncode == 2
                and not any(p.exists() for p in [new, target, path]),
                result,
            )
            return
        require(result.returncode == 0, result)
        data = bound["fields"](result.stdout.split()[1:])
        require(
            data["work"]
            == sum(
                data[k + "_work"] for k in ("intake", "discovery", "replay", "write")
            )
            <= work,
            data,
        )
        if work < WORK:
            require(
                data["stop"] == "work_limit"
                and not any(p.exists() for p in [new, target, path]),
                data,
            )
            return
        require(data["status"] == "verified" and data["stop"] == "none", data)
        require(data["archive_read"] == 67 and data["archive_unique"] == 66, data)
        require(
            data["archive_published"] == history
            and data["archive_history_bytes"]
            == (path.stat().st_size if history else 0),
            data,
        )
        require(0 < data["archive_work"] <= data["discovery_work"], data)
        require(
            data["archive_bytes"] == len(body) and data["archive_kept"] <= limit, data
        )
        require(
            new.stat().st_size
            + (target.stat().st_size if target.exists() else 0)
            + (path.stat().st_size if history else 0)
            == data["write_work"],
            data,
        )
        return data

    def audit(tag, ps, mask):
        header, *rows = (owner / (tag + ".history")).read_text().splitlines()
        require(header == f"MARGINS1 12 66 {len(ps)} {mask} 1", header)
        selected = []
        for ordinal, ((i, j), line) in enumerate(zip(pairs, rows, strict=True)):
            label, *rest = line.split()
            rid, rhs, active, kept, hits, bits, width, a, b, *d = map(int, rest)
            require(label == "R" and (rid, width, a, b) == (ordinal, 2, i, j), line)
            # Within each triplet every projection has four distinct words.
            # Across triplets there are only three. Every site pays one.
            require(rhs == int((i - 1) // 3 == (j - 1) // 3), line)
            require(d == [rhs - p[i - 1] - p[j - 1] for p in ps], line)
            require(hits == mask & sum((v > 0) << k for k, v in enumerate(d)), line)
            require(
                math.isfinite(struct.unpack(">d", bits.to_bytes(8, "big"))[0]), line
            )
            if kept:
                require(not active and rhs, line)
                selected.append(hits)
        return selected

    scan = invoke("scan", 0)
    mask = (1 << 64) - 2
    require(
        scan["archive_exact"] and not scan["archive_kept"] and scan["point_live"] == 63,
        scan,
    )
    require(
        (owner / "scan.bank").read_bytes() == base.read_bytes(),
        "scan-only changed bank",
    )
    require(not audit("scan", examples, mask), "limit zero")
    one = invoke("one", 1)
    require(one["archive_kept"] == 1 and one["point_eliminated"] == 62, one)
    require(audit("one", examples, mask) == [mask - 2], "integral priority")
    again = invoke("again", 0, "one.bank")
    require(again["archive_active"] == 1 and again["point_stale"] == 63, again)
    audit("again", examples, 2)
    plain = invoke("plain", 1, history=False)
    require(
        plain["archive_kept"] == 1 and not (owner / "plain.history").exists(), plain
    )
    require(
        (owner / "plain.bank").read_bytes() == (owner / "one.bank").read_bytes(),
        "optional history",
    )
    invoke("stop", 1, work=scan["intake_work"] + 32)
    for wrong in (
        "",
        body + "extra",
        body[:-4],
        body.replace("12 67", "13 67"),
        body.replace("12 67", "12 0"),
        body.replace("12 67", "12 1000001"),
        *(
            body[:-6] + last
            for last in ("2 1 1", "2 2 1", "2 0 2", "2 1 13", "1 1", "33 1")
        ),
    ):
        pool.write_text(wrong)
        invoke("bad", 1, bad=True)
    pool.write_text(body)
    invoke("negative", -1, bad=True)
    invoke("cap", 65537, bad=True)
    points.write_bytes(VALID)
    lp = invoke("lp", 66)
    require(
        not lp["archive_exact"] and lp["archive_priced"] == lp["archive_kept"] > 0, lp
    )
    require(len(audit("lp", [], 0)) == lp["archive_kept"], lp)
    require(lp["published"] and lp["lower"] == 18, lp)
    pool.unlink()
    points.unlink()
    for tag in ("one", "lp"):
        if (owner / (tag + ".proof")).exists():
            v, _ = verify(
                binary, owner, name="check-" + tag, proof=tag + ".proof", witness=False
            )
            require(v["proof_version"] == 5 and 16 < v["lower_bound"] <= 20, v)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as root:
        check(Path(sys.argv[1]).resolve(), Path(root))
