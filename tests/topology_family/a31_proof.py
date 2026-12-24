"""One-process deep audit. Each solve and count is separately reconstructed."""
from pathlib import Path
from sys import argv

from a31_audit import panel_walks
from a31_data import Panel
from a31_frontier import NEXT, run as frontier
from a31_grid import run as projections
from a31_follow import run as continue_cover
from a31_groups import RANKS, common
from a31_mass import run as volumes
from a31_moment import alternatives
from a31_refine import refine
from a31_screen import screen
from a31_report import run as report


def run(root, data):
    frontier(root, data, False)
    frontier(root, data, False, NEXT, 'extension')
    continue_cover(root, data, False)
    projections(root, data, True)
    p = Panel(data, RANKS)
    volumes(root, p, True)
    walks = panel_walks(root, data, p)
    entries, _ = common(root, data, p, walks, 'check')
    cells, caps, _ = screen(root, p, entries, 'check')
    refine(root, data, p, walks, entries, cells, caps, 'check')
    alternatives(root, 'check')
    report(root, data, True)


if __name__ == '__main__':
    run(Path(argv[1]), Path(argv[2]))
