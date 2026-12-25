"""Small independent physical examples and arithmetic readback for S35."""
from itertools import combinations
from pathlib import Path
import sys

from optimal import brute, check
from s34_separator_lab import parse_tree, table, tree_key
from s35_separator_census import locks
from s35_separator_large import components, problem
from s35_separator_pair import Pair


def read(out):
    for row in table(out/"s35-separator-boundary.tsv"):
        ua,*tips = row["rows"].split("/")
        z = Pair([ua,*tips])
        score,all_names = brute(ua,tips)
        cond = locks(z,row["lock"])
        check(tree_key(sorted(z.marks))==row["markers"] and int(row["score"])==z.score==score,"example")
        names = {t for t in all_names if cond["present"]<=set(t) and not cond["absent"].intersection(t)}
        check(len(names)==int(row["trees"]),"example names")
        triple = parse_tree(row["x_y_z"])
        tests = [{t for t in names if m.bit_count()==1 or m in t} for m in triple]
        check(not set.intersection(*tests),"invalid obstruction")
        for (x,y),key in zip(combinations(tests,2),("xy","xz","yz"),strict=True):
            count = len(x&y)
            tree = row["tree_"+key]
            check(count==int(row[key]) and (parse_tree(tree) in x&y if count else tree=="-"),"bad pair")
        if row["event"].startswith("two_pairs"):
            a,b,u = triple
            check(a|b==u and not z.decide(a,b,**cond),"bad rule")
    for group in ("physical","grammar"):
        for x in table(out/f"s35-separator-{group}.tsv"):
            check(sum(int(x[k]) for k in ("none","one","two","all"))==int(x["candidates"]),
                  "pair support subtotal")
    for x in table(out/"s35-separator-large.tsv"):
        yes = int(x["join"])>0
        check(yes==all(int(x[k]) for k in ("ab","au","bu"))==(x["test"]!="blocked"),
              "large rule")
        if x["case"] in {"path-16","binary-16"}:
            shape,_ = x["case"].split("-")
            z,_,a,b,on,off = next(t for t in problem(shape,16) if t[1]==x["test"])
            check(components(z,on,off)==int(x["forced_pieces"]),"wrong piece count")
            for flag,col in zip((3,5,6,7),("ab","au","bu","join"),strict=True):
                count,_ = z.support(a,b,flag,present=on,absent=off)
                check(count==int(x[col]),"conditional count")
    print("S35 pairwise support, examples and conditional counts verified")


if __name__=="__main__":
    read(Path(sys.argv[1]))
