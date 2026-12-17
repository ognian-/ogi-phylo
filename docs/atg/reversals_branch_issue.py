"""Carry previous leaf payments and all finite E4 separators into a v6 receipt."""

from argparse import ArgumentParser
from pathlib import Path

from construct_records import encode, require
from stitches_branch import read
from stitches_branch_issue import issue


def prepare(a):
    prev = a.previous
    original = read(prev / "split/final.json")
    old = read(prev / "branch/nine.info")["rows"]
    count = read(a.prefix.with_suffix(".info"))["rows"]
    select = set(original["selected"])
    extra = set(map(int, read(a.grade)["cover"])) | set(range(old, count))
    select.update(extra)
    require(min(extra) >= 0 and count >= old and max(select) < count, "bank range")
    a.cover = a.root / (a.name + ".json")
    a.cover.write_bytes(
        encode(
            {
                "selected": sorted(select),
                "extra": sorted(extra),
                "basis": original["basis"],
            }
        )
    )
    a.tree = prev / "split/joined.tree"
    a.goal = 627
    issue(a)


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    for k in ("root", "previous", "parent", "prefix", "grade", "binary"):
        cli.add_argument(k, type=Path)
    cli.add_argument("name")
    prepare(cli.parse_args())
