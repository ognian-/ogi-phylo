"""Insert path premises without changing any old leaf payment or integer cut."""

import argparse
import re
from pathlib import Path

from bundles_integer_audit import audit, replay
from construct_records import encode, require


def extend(original, fresh):
    base = original.splitlines(keepends=True)
    tag = "topology_certify_hybrid S ordinal="
    series = [i for i, line in enumerate(base) if line.startswith(tag)]
    require(series and fresh, "missing proof")
    for j, i in enumerate(series):
        require(base[i].startswith(tag + str(j) + " "), "ordinal")
    start = next(
        j for j, i in enumerate(series) if re.search(r" kind=(g|leaf|split) ", base[i])
    )
    for j, line in enumerate(fresh, start):
        require(
            line.startswith(tag + str(j) + " kind=p ") and line.endswith("\n"),
            "path ordinal",
        )
    for j in range(start, len(series)):
        i = series[j]
        line = base[i].replace(tag + str(j) + " ", tag + str(j + len(fresh)) + " ")
        if " kind=leaf " in line:
            prefix, terms = line.rstrip().split(" terms=")
            pairs = []
            for entry in terms.split(","):
                index, amount = map(int, entry.split(":"))
                pairs.append(
                    f"{index + (len(fresh) if index >= start else 0)}:{amount}"
                )
            line = prefix + " terms=" + ",".join(pairs) + "\n"
        base[i] = line
    base[series[start] : series[start]] = fresh
    text = "".join(base)
    key = f" hybrid_rows={len(series)} "
    require(text.count(key) == 1, "header")
    return text.replace(key, f" hybrid_rows={len(series) + len(fresh)} ")


def issue(source, paths, folder, binary, check):
    body = extend(
        (source / "proof.txt").read_text(), paths.read_text().splitlines(keepends=True)
    )

    def save(name, value):
        file = folder / name
        if check:
            require(file.read_bytes() == value, name)
        else:
            with file.open("xb") as f:
                f.write(value)

    if not check:
        folder.mkdir(parents=True)
    save("source.pb", (source / "source.pb").read_bytes())
    save("proof.txt", body.encode())
    verified = replay(folder, binary)
    save("replay.json", encode(verified))
    reported = audit(folder / "source.pb", folder / "proof.txt")
    require(
        int(verified["receipt"]["lower_bound"]) == reported["lower"], "different floor"
    )
    save("audit.json", encode(reported))
    print("verified", reported["rows"], len(reported["leaves"]), reported["lower"])


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    for name in ("source", "paths", "folder", "binary"):
        cli.add_argument(name, type=Path)
    cli.add_argument("--check", action="store_true")
    a = cli.parse_args()
    issue(a.source, a.paths, a.folder, a.binary, a.check)
