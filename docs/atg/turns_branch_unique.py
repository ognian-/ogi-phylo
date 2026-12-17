"""Preserve first discovery of each unordered triple debit and bonus."""

import argparse
import json
from pathlib import Path


def key(record):
    sites, costs, bonus = record
    return tuple(
        sorted((tuple(k), a) for k, a in zip(sites, costs, strict=True))
    ), bonus


def save(old, proposals, out):
    def records(paths):
        for f in paths:
            yield from json.loads(f.read_bytes())

    seen = {key(r) for r in records(old)}
    rows = []
    for r in records(proposals):
        if key(r) in seen:
            continue
        rows.append(r)
        seen.add(key(r))
    print("new triples", len(rows), flush=True)
    out.write_text(json.dumps(rows))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("out", type=Path)
    cli.add_argument("--old", type=Path, nargs="+")
    cli.add_argument("--proposals", type=Path, nargs="+")
    save(**vars(cli.parse_args()))
