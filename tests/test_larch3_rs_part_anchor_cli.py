#!/usr/bin/env python3
"""Current named anchors resolve equal-sized clades without changing domains."""
import argparse
from functools import lru_cache
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS
from test_larch3_rs_joint_profiles_cli import encoded
from test_larch3_rs_checkpoint_cli import wire_checkpoint
from test_larch3_rs_spr_sweep_cli import named

MODES = ("rs_part_joint", "rs_part_bnb", "rs_part_bnb_cached", "rs_part_bnb_cached_early",
         "rs_part_joint3", "rs_part_bnb3", "rs_part_bnb_cached3", "rs_part_bnb_cached_early3")
WORK, CLI_CALLS = 1000000000, 0


def triple(base, option):
    a, b, c = (chr(97 + base + k) for k in range(3))
    return (((a, b), c), ((a, c), b), (a, (b, c)))[option]


def display(al=0, ar=0, bl=0, br=0, changed=False):
    tree = ((triple(0, al), triple(3, ar)), (triple(6, bl), triple(9, br)))
    def rename(part):
        return {"b": "g", "g": "b"}.get(part, part) if isinstance(part, str) else tuple(map(rename, part))
    return rename(tree) if changed else tree


def data(tie=False):
    patterns = ((0, 2, 2 if tie else 3), (1, 2, 2 if tie else 1), (3, 5, 2),
                (6, 8, 2), (7, 8, 1), (9, 11, 2))
    columns = [tuple(2 if leaf in (a, b) else 1 for leaf in range(12))
               for a, b, copies in patterns for _ in range(copies)]
    columns += [(2,) * 12, (3, 1, 2, 4, 15, 2, 4, 8, 3, 15, 1, 2)]
    return "A" * (len(columns) - 2) + "TG", tuple(tuple(col[leaf] for col in columns) for leaf in range(12))


@lru_cache(maxsize=None)
def literal_costs(tree, column):
    if isinstance(tree, str):
        return tuple(0 if column[ord(tree) - 97] & (1 << state) else 1000000 for state in range(4))
    children = [literal_costs(child, column) for child in tree]
    return tuple(sum(min(value + (state != parent) for state, value in enumerate(child)) for child in children)
                 for parent in range(4))


def score(tree, domain):
    reference, masks = domain
    total = ua = 0
    # Every original coordinate is scored, including duplicate weighted sites.
    for site, ref in enumerate(reference):
        costs = literal_costs(tree, tuple(row[site] for row in masks))
        best = min(costs)
        closure = costs["ACGT".index(ref)] != best
        total += best + closure
        ua += closure
    return total, ua


def trees(target, left=(0, 1, 2), right=(0, 1)):
    return [display(0, 0, a, b) if target else display(a, b) for a in left for b in right]


def prefix(paths):
    return "".join(f'load(raw_{name},"{path}");rs_fold_input({name},raw_{name});drop(raw_{name});'
                   for name, path in zip(("carrier", "s0", "s1", "s2"), paths))


def anchor(target=0, count="6"):
    return f'clade("{"g" if target else "a"}-full-original-profile-name",{count})'


class RsPartAnchorCli(unittest.TestCase):
    def invoke(self, script="", flags=()):
        global CLI_CALLS
        CLI_CALLS += 1
        return subprocess.run([str(OPTIONS.larch3), *LIMITS, "--max-node-site-work", str(WORK),
                               "--tile-sites", "1", *flags], input=script, text=True,
                              capture_output=True, timeout=30)

    @classmethod
    def tearDownClass(cls):
        print(json.dumps({"case": "exact-current-anchor-cli", "cli_invocations": CLI_CALLS}, sort_keys=True))

    @staticmethod
    def rows(actual, tag):
        return [dict(word.split("=", 1) for word in line.split() if "=" in word)
                for line in actual.stdout.splitlines() if line.startswith(tag)]

    def row(self, actual, tag):
        rows = self.rows(actual, tag)
        self.assertEqual(len(rows), 1, actual.stdout + actual.stderr)
        return rows[0]

    def retired(self, actual):
        self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stdout)
        row = self.row(actual, "objects ")
        self.assertEqual(tuple(row[k] for k in ("graphs", "folds", "private_owned_bytes", "private_reserved_bytes")), ("0",) * 4)

    @staticmethod
    def inputs(root, domain, changed=False):
        paths = tuple(root / name for name in ("carrier.pb", "s0.pb", "s1.pb", "s2.pb"))
        for path, tree in zip(paths, (display(changed=changed), display(1, 1, 1, 1, changed),
                                      display(2, 0, 2, 0, changed), display(1, 1, 1, 1, changed))):
            path.write_bytes(encoded(tree, *domain))
        return paths

    def produce(self, command, paths, target=0, checkpoint=None, donors=None, flags=()):
        donors = donors or (("s0", "s1", "s2") if command.endswith("3") else ("s0", "s1"))
        suffix = ",1,1" if command == "rs_part_display" else ""
        saved = f'rs_checkpoint(winner,"{checkpoint}");' if checkpoint else ""
        return self.invoke(prefix(paths) + f'const n=(1+2)*2;{command}(winner,carrier,{anchor(target, "n")},{",".join(donors)}{suffix});'
                           'rs_drop(carrier);rs_drop(s0);rs_drop(s1);rs_drop(s2);rs_score(winner);' + saved +
                           'rs_drop(winner);objects;', flags)

    def scientific(self, actual, command, domain, target=0, left=(0, 1, 2), right=(0, 1)):
        alternatives = trees(target, left, right)
        scores = [score(tree, domain) for tree in alternatives]
        selected = len(right) + 1 if command == "rs_part_display" else min(range(len(scores)), key=lambda i: scores[i][0])
        row = self.row(actual, command + " winner ")
        total, ua = scores[selected]
        classes = len({(ref, tuple(values[c] for values in domain[1])) for c, ref in enumerate(domain[0])})
        wanted = dict(status="complete", scope="frozen_context_two_slot_tuple" if command == "rs_part_display" else "frozen_context_two_slot_family", total=str(total), ua=str(ua),
                      part_leaves="6", left_leaves="3", right_leaves="3", left_options=str(len(left)),
                      right_options=str(len(right)), derivations=str(len(alternatives)), classes=str(classes),
                      sites=str(len(domain[0])), logical_leaves="12", materialized_nodes="23", verified="1",
                      completed="1", published="1", family_current_bytes="0", query_current_bytes="0")
        self.assertEqual({k: row[k] for k in wanted}, wanted)
        self.assertGreater(int(row["selector_work"]), 0)
        self.assertEqual(int(row["work"]), sum(int(row[k]) for k in
                         ("selector_work", "family_work", "display_work" if command == "rs_part_display" else "optimization_work")))
        if command != "rs_part_display":
            self.assertEqual((row["selected_derivation"], row["left_choice"], row["right_choice"]),
                             tuple(map(str, (selected, selected // len(right), selected % len(right)))))
            self.assertEqual((row["seed_total"], row["seed_ua"], row["identity_verifications"]), (*map(str, scores[0]), "1"))
            self.assertEqual(int(row["candidates_scored"]) + int(row["covered_derivations"]), len(alternatives))
            self.assertEqual(row["incumbents_verified"], row["provisional_gains"])
            if "bnb" in command:
                self.assertEqual((row["bounds"], row["left_branches"]), (str(len(left)), str(len(left))))
                self.assertGreater(int(row["pruned_prefixes"]), 0)
            else:
                self.assertEqual((row["bounds"], row["candidates_scored"]), ("0", str(len(alternatives))))
        scored = self.row(actual, "rs_score winner ")
        self.assertEqual(tuple(scored[k] for k in ("total", "ua", "classes", "sites", "logical_leaves")),
                         (str(total), str(ua), str(classes), str(len(domain[0])), "12"))
        self.assertTrue(all(k not in row for k in ("global_optimal", "all_optimal", "plateau", "converged", "contextual_ua")))
        return row, alternatives[selected]

    def checkpoint(self, actual, path, domain, tree):
        row = self.row(actual, "rs_checkpoint winner ")
        self.assertEqual(tuple(row[k] for k in ("completed", "verified", "published")), ("1",) * 3)
        reference, identity, masks, topology = wire_checkpoint(path)
        self.assertEqual((reference, identity), (domain[0].encode(), b"synthetic-rs-stage1"))
        self.assertEqual(masks, {named(chr(97 + i)): values for i, values in enumerate(domain[1])})
        self.assertEqual(topology, named(tree))
        self.assertEqual(int(row["encoded_bytes"]), path.stat().st_size)
        self.assertEqual(list(path.parent.glob(path.name + ".tmp.*")), [])
        fresh = self.invoke(f'load(raw,"{path}");rs_score(raw);rs_fold_input(fresh,raw);drop(raw);rs_score(fresh);rs_drop(fresh);objects;')
        self.retired(fresh)
        for tag in ("rs_score raw ", "rs_score fresh "):
            scored = self.row(fresh, tag)
            self.assertEqual(tuple(scored[k] for k in ("total", "ua")), tuple(map(str, score(tree, domain))))

    def test_every_form_both_equal_sized_anchors_full_owned_outputs(self):
        domain = data()
        self.assertEqual((len(domain[0]), len(set(zip(domain[0], *domain[1])))), (13, 8))
        with tempfile.TemporaryDirectory(prefix="ogi-exact-anchor-") as temporary:
            root = Path(temporary)
            paths = self.inputs(root, domain)
            for target in (0, 1):
                for command in ("rs_part_display", *MODES):
                    checkpoint = root / f"{command}-{target}.pb"
                    actual = self.produce(command, paths, target, checkpoint)
                    self.retired(actual)
                    _, tree = self.scientific(actual, command, domain, target)
                    self.checkpoint(actual, checkpoint, domain, tree)
            for command in MODES:
                actual = self.produce(command, paths, flags=("--tile-sites", "3", "--storage", "chain", "--workers", "1"))
                self.retired(actual)
                self.scientific(actual, command, domain)

    def test_order_duplicates_total_ties_and_all_displays(self):
        columns = [(2, 1, 2) + (1,) * 9] * 2 + [(1, 2, 2) + (1,) * 9] * 2 + [(1,) * 3 + (2, 1, 2) + (1,) * 6] * 2
        domain = "A" * 6, tuple(tuple(col[leaf] for col in columns) for leaf in range(12))
        self.assertEqual(score(display(1, 1), domain), score(display(2, 1), domain))
        self.assertLess(score(display(1, 1), domain)[0], score(display(), domain)[0])
        with tempfile.TemporaryDirectory(prefix="ogi-exact-order-") as temporary:
            root = Path(temporary)
            paths = self.inputs(root, domain)
            for command in MODES:
                donors = ("s1", "s0", "s0") if command.endswith("3") else ("s1", "s0")
                checkpoint = root / (command + ".pb")
                actual = self.produce(command, paths, checkpoint=checkpoint, donors=donors)
                self.retired(actual)
                _, tree = self.scientific(actual, command, domain, left=(0, 2, 1))
                self.assertEqual(tree, display(2, 1))
                self.checkpoint(actual, checkpoint, domain, tree)
            for a in range(3):
                for b in range(2):
                    actual = self.invoke(prefix(paths) + f'rs_part_display(winner,carrier,{anchor()},s0,s1,{a},{b});rs_score(winner);')
                    self.assertEqual((actual.returncode, actual.stderr), (0, ""), actual.stdout)
                    row = self.row(actual, "rs_part_display winner ")
                    self.assertEqual(tuple(row[k] for k in ("total", "ua")), tuple(map(str, score(display(a, b), domain))))

    def denied(self, actual, forbidden, committed=12):
        self.assertEqual(actual.returncode, 1, actual.stdout + actual.stderr)
        self.assertEqual(sum((self.rows(actual, command + " ") for command in ("rs_part_display", *MODES)), []), [])
        self.assertIn(f"committed_commands={committed};", actual.stderr)
        self.assertNotIn("ownership imbalance", actual.stderr)
        self.assertFalse(forbidden.exists())

    def test_invalid_names_anchor_domain_unused_donor_and_censors_are_atomic(self):
        domain = data()
        with tempfile.TemporaryDirectory(prefix="ogi-exact-denied-") as temporary:
            root = Path(temporary)
            paths = self.inputs(root, domain)
            forbidden = root / "must-not-publish.pb"
            bad_members = root / "changed-members.pb"
            bad_members.write_bytes(encoded(display(1, 1, 1, 1, True), *domain))
            masks = [list(row) for row in domain[1]]
            masks[0][0] = 4
            bad_masks = root / "bad-masks.pb"
            bad_masks.write_bytes(encoded(display(), domain[0], masks))
            for command in ("rs_part_display", *MODES):
                tail = ",s0,s1" + (",s2" if command.endswith("3") else "") + (",0,0" if command == "rs_part_display" else "")
                for selected in ("6", 'clade("missing-original-name",6)', 'clade("a",6)',
                                 anchor(count="0"), anchor(count="1"), anchor(count="5"), anchor(count="12")):
                    actual = self.invoke(prefix(paths) + f'{command}(winner,carrier,{selected}{tail});rs_checkpoint(carrier,"{forbidden}");')
                    self.denied(actual, forbidden)
                for changed in (bad_members, bad_masks):
                    bad_paths = (*paths[:2], changed, paths[3])
                    # Third source duplicates the carrier; invalid second source
                    # remains required even where its option would be unused.
                    actual = self.invoke(prefix(bad_paths) + f'{command}(winner,carrier,{anchor()}{tail});rs_checkpoint(carrier,"{forbidden}");')
                    self.denied(actual, forbidden)
            for selected in ("6", "clade", "clade+0"):
                actual = self.invoke(prefix(paths) + f'const clade=6;rs_part_joint(winner,carrier,{selected},s0,s1);rs_checkpoint(carrier,"{forbidden}");')
                self.denied(actual, forbidden)
                self.assertIn("RS part cardinality selector is ambiguous", actual.stderr)
            for command in ("rs_part_display", MODES[0], MODES[-1]):
                baseline = self.produce(command, paths)
                self.retired(baseline)
                row, _ = self.scientific(baseline, command, domain)
                for flags in (("--max-node-site-work", str(int(row["work"]) - 1)), ("--controller-bytes", "64"),
                              ("--score-bytes", "64"), ("--aggregate-bytes", str(int(row["reserved_bytes"]) - 1))):
                    tail = ",s0,s1" + (",s2" if command.endswith("3") else "") + (",1,1" if command == "rs_part_display" else "")
                    actual = self.invoke(prefix(paths) + f'{command}(winner,carrier,{anchor()}{tail});rs_checkpoint(carrier,"{forbidden}");', flags)
                    self.denied(actual, forbidden)
                exact = self.produce(command, paths, flags=("--max-node-site-work", row["work"]))
                self.retired(exact)
                self.scientific(exact, command, domain)

    def test_authored_recognition_submission_atomicity_and_original_quotas(self):
        with tempfile.TemporaryDirectory(prefix="ogi-exact-syntax-") as temporary:
            script = Path(temporary) / "commands.l3"
            for command in ("rs_part_display", *MODES):
                tail = ",s0,s1" + (",s2" if command.endswith("3") else "") + (",1,1" if command == "rs_part_display" else "")
                for selected in (anchor(), anchor(1, "(1+2)*2")):
                    script.write_text(f'{command}(out,missing,{selected}{tail});', encoding="ascii")
                    actual = self.invoke(flags=("--check", "--script", str(script), "--script-mode", "submission"))
                    self.assertEqual((actual.returncode, actual.stdout, actual.stderr), (0, "", ""))
                for invalid in ('clade("a")', 'clade(a,6)', 'clade("",6)', 'clade("a",-1)', 'clade("a",1+)',
                                'clade("a",18446744073709551616)', 'clade("a",6,7)'):
                    script.write_text(f'help;{command}(out,missing,{invalid}{tail});', encoding="ascii")
                    actual = self.invoke(flags=("--script", str(script), "--script-mode", "submission"))
                    self.assertEqual((actual.returncode, actual.stdout), (1, ""), actual.stderr)
                    self.assertIn("committed_commands=0;", actual.stderr)
                    self.assertNotIn("ownership imbalance", actual.stderr)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3", type=Path, required=True)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0], *remaining])
