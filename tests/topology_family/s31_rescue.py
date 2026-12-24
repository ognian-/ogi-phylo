"""An explicit larger-budget continuation after the weak path refusal."""
from argparse import ArgumentParser
from hashlib import sha256
from pathlib import Path
import json

from campaign import table
from optimal import check
from s31_census_path import Family
from s31_repair import expand, invoke, key, OPTIONS


def recover(tool, folder):
    name = "path-6-1"
    result = folder/"path-6-higher"
    opts = ["--direct","--decompose","--source",folder/"experiment"/(name+".pb"),
            "--work","2000000000",*OPTIONS]
    rec = invoke(tool,["optimal-topologies","--out",result,*opts])
    verify = invoke(tool,["verify-topologies","--result",result,*opts])
    v,_,named,ops = expand(result,15,True,set())
    model = Family(6,1)
    source = json.loads((result/"RESULT.json").read_bytes())
    check(v == model.count and {key(model.unrank(i)) for i in range(v)} == named and
          source["minimum_changes"] == 15 and int(source["represented_trees"]) == v,
          "incorrect weak path")
    table(folder/"s31-higher.tsv", "case work verification chart arity nodes trees grammar",
          [(name,rec["work"],verify["work"],source["chart_work"],source["max_table_arity"],ops,v,
            sha256((result/"grammar.tsv").read_bytes()).hexdigest())])


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("tool", type=Path)
    p.add_argument("folder", type=Path)
    a = p.parse_args()
    recover(a.tool, a.folder)
