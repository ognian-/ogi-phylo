#!/usr/bin/env python3
"""Host-only symbolic controls for the proposed independent set algebra."""
import json

def leaf(n): return ("leaf", n)
def binary(left,right): return ("binary", left, right)
def reference(port): return ("reference", port)
def context_keys(catalog,value):
    if value[0] == "leaf": return {value}
    if value[0] == "reference": return port_keys(catalog,value[1])
    assert value[0] == "binary"
    return {binary(a,b) for a in context_keys(catalog,value[1]) for b in context_keys(catalog,value[2])}
def port_keys(catalog,port):
    return {binary(x,y) for left,right in catalog[port] for a in left for b in right
            for x in context_keys(catalog,a) for y in context_keys(catalog,b)}
def row(left,right): return (tuple(left),tuple(right))
def keys(rows): return port_keys({"p": rows},"p")
def old_subset(before,after):
    # All rows below have identical ordered membership masks.
    return all(all(set(a).issubset(b) and set(x).issubset(y) for b,y in after) for a,x in before)

l0=binary(binary(leaf(0),leaf(1)),leaf(2))
l1=binary(leaf(0),binary(leaf(1),leaf(2)))
r0=binary(binary(leaf(3),leaf(4)),leaf(5))
r1=binary(leaf(3),binary(leaf(4),leaf(5)))
base=[row([l0],[r0])]
added=[row([l0],[r0]),row([l1],[r1])]
merged=[row([l0,l1],[r0,r1])]
rectangular=[row([l0,l1],[r0])]
split=[row([l0],[r0]),row([l1],[r0])]
controls={
  "old_helper_false_negative": not old_subset(base,added),
  "retained_tree_is_subset_of_added_union": keys(base) <= keys(added),
  "diagonal_union_has_exactly_two_displays": len(keys(added)) == 2,
  "merging_correlated_factors_adds_two_crossed_displays": len(keys(merged)-keys(added)) == 2,
  "diagonal_and_merged_product_are_unequal": keys(added) != keys(merged),
  "rectangular_product_equals_split_row_union": keys(rectangular) == keys(split),
  "overlapping_row_union_ignores_multiplicity": keys(split+[split[0]]) == keys(split),
  "row_and_option_order_do_not_change_set": keys(list(reversed(split))) == keys(split),
  "left_and_right_orientation_is_preserved": keys(base) != keys([row([r0],[l0])]),
  "missing_old_correlated_pair_is_detected": not keys(added) <= keys(base),
}
nested={"child": [row([leaf(0)],[leaf(1)])], "parent": [row([reference("child")],[leaf(2)])]}
inlined={"parent": [row([binary(leaf(0),leaf(1))],[leaf(2)])]}
controls["selected_reference_expands_to_same_inline_tree"] = port_keys(nested,"parent") == port_keys(inlined,"parent")
assert all(controls.values()), controls
print(json.dumps({"kind":"host-only symbolic set-algebra controls","controls":controls,"passed":len(controls)},indent=2))
