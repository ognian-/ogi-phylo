"""Publish a saved candidate and replay both native proof and Python arithmetic."""

import argparse
import json
from fractions import Fraction
from math import ceil
from pathlib import Path

import adapt_pack as pack


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("candidate", type=Path, help=".../dN/round-I.json")
    parser.add_argument("out", type=Path)
    parser.add_argument(
        "--binary", type=Path, default=pack.bank.PREVIOUS / "build2/larch3"
    )
    args = parser.parse_args()
    name = args.candidate.parent.name
    obj = json.loads(args.candidate.read_bytes())
    (args.out / name).mkdir(parents=True)
    (args.out / "logs").mkdir(exist_ok=True)
    pack.publish(args, name, obj, ceil(Fraction(obj["total"])))


if __name__ == "__main__":
    main()
