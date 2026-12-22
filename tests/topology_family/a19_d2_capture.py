#!/usr/bin/env python3
"""Replay the A18 premises, now naming every whole terminal of each unresolved skeleton."""
import argparse
import json
from pathlib import Path

import a18_d2_capture as earlier


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("data", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    args.run = args.data/"larch3-A17-B17.qrfvZtIE/d2-fixed"
    archive = args.data/"larch3-A18-B18.gDtsiCTc/d2"
    original = earlier.cover
    names = {}

    def record(box, tree, bans, wide, local, *rest, **kwargs):
        def flatten(c):
            if c in local or c not in tree:
                return [c]
            return [leaf for k in tree[c] for leaf in flatten(k)]

        names[box] = dict(units=flatten(wide), required=sorted(tree), banned=sorted(bans))
        return original(box, tree, bans, wide, local, *rest, **kwargs)

    earlier.cover = record
    earlier.collect(args)
    for name in ("anchors.json", "d2-cross.tsv"):
        earlier.check((args.out/name).read_bytes() == (archive/name).read_bytes(), "changed A18 input")
    (args.out/"names.json").write_text(json.dumps(names, separators=(",", ":"), sort_keys=True)+"\n")


if __name__ == "__main__":
    main()
