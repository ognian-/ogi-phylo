"""Check that each control reproduces on the binary used for conflict trials."""

import argparse
import json
from pathlib import Path

from next_records import inputs, owner, parse, require, roster, sha, table


def compare(root, study, repeat):
    current = json.loads((study / "base.json").read_text())
    old = json.loads((repeat / "base.json").read_text())
    require(old["owners"] == current["owners"], "different premises")
    rows = []
    for spec, phase, mode in roster(inputs(root), ["widen", "shapes"]):
        name = spec["case"]
        rel = Path(phase) / mode / name
        a, b = study / rel, repeat / rel
        binary = (study / phase / "conflicts" / name / "producer").read_text().strip()
        require(
            binary == old["binary"] == (b / "producer").read_text().strip(),
            "wrong build",
        )
        for file in ("source.pb", "argv.json", "stderr"):
            require((a / file).read_bytes() == (b / file).read_bytes(), str(rel / file))
        original = current["owners"][owner(spec, phase)]
        source = a / "proof.txt"
        pub = source.exists()
        require(pub == (b / "proof.txt").exists(), "publication")
        if pub:
            require(
                source.read_bytes() == (b / "proof.txt").read_bytes(), "changed proof"
            )
        v, w = (
            parse((path / "stdout").read_bytes(), phase, original, pub)
            for path in (a, b)
        )
        require(
            v == w,
            "changed metrics "
            + str(rel)
            + " "
            + repr({k for k in set(v) | set(w) if v.get(k) != w.get(k)}),
        )
        rows.append(
            {
                "case": name,
                "phase": phase,
                "mode": mode,
                "lower": v["lower"],
                "work": v["work"],
                "original": (a / "producer").read_text().strip(),
                "repeat": binary,
                "proof": sha(source.read_bytes()) if pub else "",
            }
        )
    return rows


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("study", type=Path)
    cli.add_argument("repeat", type=Path)
    cli.add_argument("table", type=Path)
    a = cli.parse_args()
    rows = compare(a.archive, a.study, a.repeat)
    table(a.table, rows)
    print("Matching decisions and recipes", len(rows))
