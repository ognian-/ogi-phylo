#!/usr/bin/env python3
"""Laminar chart frontend identity, raw aliases and owned lifecycle originals."""
import argparse
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

import rs_chart_oracle as literal

MIB = 1 << 20
LIMITS = ("--memory-bytes", str(64*MIB), "--aggregate-bytes", str(512*MIB),
          "--controller-bytes", str(32*MIB), "--score-bytes", str(16*MIB),
          "--output-bytes", str(16*MIB), "--merge-bytes", str(32*MIB),
          "--seed-bytes", str(16*MIB), "--working-bytes", str(16*MIB),
          "--max-node-site-work", "1000000000", "--tile-sites", "3")
CALL_MATRIX = {"tiny_identity_orders_and_fresh_reload": 4,
               "six_port_raw_alias_scope": 1,
               "depth_roots_and_zero_one_reductions": 1,
               "overflow_chain": 1,
               "malformed_arity_expression_and_bands": 5,
               "namespace_and_foreign_observations": 3,
               "output_and_work_caps": 2}
EXPECTED_CLI_CALLS = sum(CALL_MATRIX.values())
CLI_CALLS = 0
CENSORS = []


def invoke(program, flags=()):
    global CLI_CALLS
    CLI_CALLS += 1
    print(f"chart_cli_attempt={CLI_CALLS}", flush=True)
    # The executable's ordinary frontend refinement uses its supported default
    # worker count; no unsupported two-worker path is requested.
    return subprocess.run([str(OPTIONS.larch3), *LIMITS, *flags], input=program,
                          text=True, capture_output=True, timeout=90)


def load(path, name):
    return f'load(raw,"{path}");rs_fold_input({name},raw);drop(raw);'


def files(root, kind):
    carrier, donor, masks, band, anchor = literal.fixture(kind)
    paths = (root / f"{kind}-carrier.pb", root / f"{kind}-donor.pb")
    for path, tree in zip(paths, (carrier, donor)):
        path.write_bytes(literal.wire.encode(tree, masks))
    return paths, (carrier, donor, masks, band, anchor)


def setup(paths, anchor, swapped=False, keep_sources=False):
    carrier, donor = paths[::-1] if swapped else paths
    program = load(carrier, "carrier") + load(donor, "donor")
    program += f'rs_part_bank_begin(bank,carrier,clade("{anchor}",3),partitioned);'
    program += 'rs_part_bank_add(bank,donor);rs_part_bank_add(bank,donor);'
    if not keep_sources:
        program += 'rs_drop(carrier);rs_drop(donor);'
    return program


class ChartCli(unittest.TestCase):
    @staticmethod
    def rows(actual, tag, name=None):
        prefix = tag + " " + (name + " " if name is not None else "")
        result = []
        for line in actual.stdout.splitlines():
            if line.startswith(prefix):
                pairs = [word.split("=",1) for word in line.split() if "=" in word]
                if len(pairs) != len({key for key,_ in pairs}):
                    raise AssertionError("duplicate output key: " + line)
                result.append(dict(pairs))
        return result

    def one(self, actual, tag, name=None):
        rows = self.rows(actual,tag,name)
        self.assertEqual(len(rows),1,actual.stdout + actual.stderr)
        return rows[0]

    def empty(self, actual):
        self.assertEqual((actual.returncode,actual.stderr),(0,""),actual.stdout)
        objects = self.rows(actual,"objects")[-1]
        for key in ("graphs","folds","has_part_bank","private_owned_bytes","private_reserved_bytes"):
            self.assertEqual(objects[key],"0",(key,objects))

    def score_rows(self, actual, expected):
        self.assertEqual([(row["total"],row["ua"]) for row in self.rows(actual,"rs_score")],
                         [(str(total),str(ua)) for total,ua in expected])

    def interval(self, actual, name, carrier, donor, masks, band, lower):
        value = literal.score(carrier,masks)
        chosen = literal.selection(carrier,(carrier,donor),*band)
        alternatives = [literal.local_language((carrier,donor),part) for part in chosen["parts"]]
        raw_count = 1
        for choices in alternatives:
            raw_count *= len(choices)
        classes = len(literal.classes(masks))
        row = self.one(actual,"rs_chart_bounds",name)
        expected = dict(status="complete",outcome="complete",scope="laminar_common_closed_chart",
                        selection="all_current_common_proper_left_to_right",tuple_policy="identity",
                        derivation_count="raw_source_option_product",min_leaves=str(band[0]),max_leaves=str(band[1]),
                        selected_by_band="1",selection_completed="1",candidates=str(chosen["candidates"]),
                        common_ports=str(len(chosen["parts"])),excluded_ports=str(chosen["excluded"]),
                        parts=str(len(chosen["parts"])),maximal_ports=str(chosen["parents"].count(literal.MISSING)),
                        nested_ports=str(len(chosen["parts"])-chosen["parents"].count(literal.MISSING)),
                        max_depth=str(max(chosen["depths"],default=0)),covered_leaves=str(chosen["covered"]),
                        outside_leaves=str(chosen["outside"]),classes=str(classes),sites="3",
                        logical_leaves=str(len(masks)),lower_bound=str(lower),upper_bound=str(value["total"]),
                        fixed_total=str(value["total"]),total=str(value["total"]),ua=str(value["ua"]),
                        gap=str(value["total"]-lower),interval_available="1",domain_complete="1",
                        lower_bound_available="1",fixed_complete="1",requested_identity="1",requested_complete="1",
                        returned_identity="1",witness_verified="1",returned_verified="1",completed="1",published="1",
                        seed_total=str(value["total"]),seed_ua=str(value["ua"]),seed_verified="1",
                        selected_fresh_total="0",selected_fresh_ua="0",selected_fresh_verified="0",
                        selected_work="0",envelope_classes_completed=str(classes),fixed_classes_completed=str(classes),
                        unique_whole_count_available="0",bank_donors="1",trace_completed="1")
        for key,value in expected.items():
            self.assertEqual(row[key],value,(key,row))
        self.assertEqual(row["before_version"],row["after_version"])
        self.assertEqual(row["equal_bounds"],str(int(lower == int(row["total"]))))
        self.assertEqual(row["count_available"],str(int(raw_count <= literal.MISSING)))
        if raw_count <= literal.MISSING:
            self.assertEqual(row["derivations"],str(raw_count))
        # The new layers are totals/subsets, not separately additive work.
        self.assertEqual(int(row["work"]),int(row["control_work"])+int(row["kernel_work"]))
        self.assertEqual(int(row["kernel_work"]),int(row["selection_work"])+int(row["bounds_work"]))
        self.assertEqual(int(row["bounds_work"]),sum(int(row[key]) for key in
                         ("binding_work","compile_work","seed_work","envelope_work","fixed_work","selected_work","kernel_control_work")))
        self.assertLessEqual(int(row["selection_compatibility_work_subset"]),int(row["selection_work"]))
        for key in ("hierarchy_work_subset","source_map_work_subset"):
            self.assertLessEqual(int(row[key]),int(row["compile_work"]))
        self.assertLessEqual(int(row["verification_work_subset"]),int(row["seed_work"])+int(row["selected_work"]))
        self.assertEqual(int(row["trace_copy_bytes"]),int(row["domain_trace_copy_bytes_subset"])+int(row["hierarchy_trace_copy_bytes_subset"]))
        parts = self.rows(actual,"rs_chart_part",name)
        hierarchy = self.rows(actual,"rs_chart_hierarchy",name)
        partitions = self.rows(actual,"rs_chart_partition",name)
        self.assertEqual([int(part["index"]) for part in parts],list(range(len(chosen["parts"]))))
        self.assertEqual([int(part["part_leaves"]) for part in parts],[len(part) for part in chosen["parts"]])
        self.assertEqual([int(part["derivations"]) for part in parts],[len(part) for part in alternatives])
        self.assertEqual(len(hierarchy),len(parts))
        self.assertEqual([int(part["index"]) for part in hierarchy],list(range(len(parts))))
        self.assertEqual([int(part["parent"]) for part in hierarchy],chosen["parents"])
        self.assertEqual([int(part["depth"]) for part in hierarchy],chosen["depths"])
        self.assertTrue(all(int(part["compiled_node"]) != literal.MISSING for part in hierarchy))
        self.assertEqual(len(partitions),sum(int(part["partition_count"]) for part in parts))
        for part in parts:
            for key in ("requested_partition","requested_left","requested_right","returned_partition","returned_left","returned_right"):
                self.assertEqual(part[key],"0",(key,part))
        return row

    def test_tiny_orders_and_owned_reload(self):
        for backend,swapped in (("chain",False),("cdra",True)):
            with self.subTest(backend=backend,swapped=swapped), tempfile.TemporaryDirectory(prefix="ogi-chart-owned-") as directory:
                root = Path(directory)
                paths,(carrier,donor,masks,band,anchor) = files(root,"tiny")
                if swapped:
                    carrier,donor = donor,carrier
                saved = root / "owned.pb"
                actual = invoke(setup(paths,anchor,swapped) + 'const lo=1+2;const hi=lo+2;'
                                + 'rs_chart_bounds(owned,bank,lo,hi);rs_part_bank_retire(bank);'
                                + f'rs_score(owned);rs_checkpoint(owned,"{saved}");rs_drop(owned);objects;',
                                ("--storage",backend))
                self.empty(actual)
                self.interval(actual,"owned",carrier,donor,masks,band,3)
                self.assertEqual([part["changed"] for part in self.rows(actual,"rs_part_bank_add")],["1","0"])
                value = literal.score(carrier,masks)
                self.score_rows(actual,[(value["total"],value["ua"])])
                tree,observations = literal.wire.decode(saved.read_bytes())
                self.assertEqual((tree,observations),(carrier,masks))
                self.assertEqual(literal.score(tree,observations),value)
                fresh = invoke(load(saved,"fresh")+'rs_score(fresh);rs_drop(fresh);objects;',("--storage",backend))
                self.empty(fresh)
                self.score_rows(fresh,[(value["total"],value["ua"])])

    def test_six_port_raw_alias_scope(self):
        with tempfile.TemporaryDirectory(prefix="ogi-chart-six-") as directory:
            paths,(carrier,donor,masks,band,anchor) = files(Path(directory),"six")
            actual = invoke(setup(paths,anchor)+'rs_chart_bounds(owned,bank,3,6);'
                            +'rs_part_bank_retire(bank);rs_score(owned);rs_drop(owned);objects;')
            self.empty(actual)
            row = self.interval(actual,"owned",carrier,donor,masks,band,12)
            self.assertEqual((row["derivations"],row["unique_whole_count_available"],row["gap"]),("256","0","1"))
            self.score_rows(actual,[(13,1)])

    def test_depth_roots_and_reductions(self):
        with tempfile.TemporaryDirectory(prefix="ogi-chart-reductions-") as directory:
            root = Path(directory)
            paths,(carrier,donor,masks,_,anchor) = files(root,"tiny")
            program = setup(paths,anchor)+'rs_chart_bounds(one,bank,3,3);rs_drop(one);'
            program += 'rs_chart_bounds(zero,bank,100,100);rs_drop(zero);rs_part_bank_retire(bank);'
            deep_paths,(deep,other,neutral,band,deep_anchor) = files(root,"depth")
            program += setup(deep_paths,deep_anchor)+'rs_chart_bounds(deep,bank,3,5);'
            program += 'rs_part_bank_retire(bank);rs_score(deep);rs_drop(deep);objects;'
            actual = invoke(program)
            self.empty(actual)
            self.interval(actual,"one",carrier,donor,masks,(3,3),3)
            self.interval(actual,"zero",carrier,donor,masks,(100,100),5)
            self.interval(actual,"deep",deep,other,neutral,band,0)
            self.score_rows(actual,[(0,0)])

    def test_overflow_chain(self):
        with tempfile.TemporaryDirectory(prefix="ogi-chart-overflow-") as directory:
            paths,(carrier,donor,masks,band,anchor) = files(Path(directory),"overflow")
            actual = invoke(setup(paths,anchor)+'rs_chart_bounds(owned,bank,3,67);'
                            +'rs_part_bank_retire(bank);rs_score(owned);rs_drop(owned);objects;',("--storage","cdra"))
            self.empty(actual)
            row = self.interval(actual,"owned",carrier,donor,masks,band,0)
            self.assertEqual((row["parts"],row["max_depth"],row["count_available"]),("65","65","0"))
            self.score_rows(actual,[(0,0)])

    def test_invalid_and_censored_prefixes(self):
        with tempfile.TemporaryDirectory(prefix="ogi-chart-denied-") as directory:
            root = Path(directory)
            paths,(_,_,masks,_,anchor) = files(root,"tiny")
            forbidden = root / "forbidden.pb"
            malformed = ("rs_chart_bounds(out,bank,3);", "rs_chart_bounds(out,bank,3,5,5);",
                         "rs_chart_bounds(out,bank,1+,5);", "rs_chart_bounds(out,bank,0,5);",
                         "rs_chart_bounds(out,bank,5,3);")
            cases = [(f"malformed-{i}",setup(paths,anchor),command,()) for i,command in enumerate(malformed)]
            cases += [("occupied",setup(paths,anchor,keep_sources=True),"rs_chart_bounds(carrier,bank,3,5);",()),
                      ("unknown-bank",setup(paths,anchor),"rs_chart_bounds(out,absent,3,5);",())]
            foreign = root / "foreign.pb"
            changed = dict(masks)
            changed[literal.tiny_name("a")] = (1,1,1)
            foreign.write_bytes(literal.wire.encode(literal.tiny_tree(1,0),changed))
            # An incompatible contributor is rejected by the bank before any
            # automatic noncommon-clade filtering can excuse that mismatch.
            cases += [("foreign-observations",load(paths[0],"carrier")+load(foreign,"foreign")
                       +f'rs_part_bank_begin(bank,carrier,clade("{anchor}",3),partitioned);',
                       'rs_part_bank_add(bank,foreign);rs_chart_bounds(out,bank,3,5);',()),
                      ("output-cap",setup(paths,anchor),"rs_chart_bounds(out,bank,3,5);",("--output-bytes","1")),
                      ("work-cap",setup(paths,anchor),"rs_chart_bounds(out,bank,3,5);",("--max-node-site-work","1"))]
            for label,prefix,command,flags in cases:
                with self.subTest(case=label):
                    actual = invoke(prefix+command+f'rs_checkpoint(out,"{forbidden}");',flags)
                    self.assertEqual(actual.returncode,1,actual.stdout+actual.stderr)
                    self.assertTrue(actual.stderr)
                    for failure in ("ownership imbalance","AddressSanitizer","runtime error:"):
                        self.assertNotIn(failure,actual.stderr)
                    self.assertFalse(forbidden.exists())
                    self.assertEqual(list(root.glob("forbidden.pb.tmp.*")),[])
                    self.assertEqual(self.rows(actual,"rs_chart_bounds"),[])
                    CENSORS.append(dict(case=label,bank_begun=bool(self.rows(actual,"rs_part_bank_begin")),
                                        bank_adds_completed=len(self.rows(actual,"rs_part_bank_add")),result_published=False))


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3",type=Path,required=True)
    OPTIONS = parser.parse_args()
    status = 1
    try:
        literal.verify_literals()
        result = unittest.main(argv=[sys.argv[0]],exit=False).result
        status = 0 if result.wasSuccessful() and CLI_CALLS == EXPECTED_CLI_CALLS else 1
    finally:
        print(json.dumps(dict(case="chart-frontend-cli",actual_cli_calls=CLI_CALLS,
                              expected_cli_calls=EXPECTED_CLI_CALLS,call_matrix=CALL_MATRIX,
                              censor_prefixes=CENSORS),sort_keys=True),flush=True)
    sys.exit(status)
