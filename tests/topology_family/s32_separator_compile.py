"""Generate and archive the optional-separator charts."""
from argparse import ArgumentParser
import gc
from pathlib import Path
from resource import getrusage, RUSAGE_SELF
from time import perf_counter_ns

from s31_census import save
from s32_separator_cases import panels
from s32_separator_exact import dump
from s32_separators import Compiler

STATS = ("segments","max_ports","max_pivot","templates","multicolor","trials","accepted")
TABLE = "case tips sites signal score trees bags weak allocated reachable "+" ".join(STATS)


def run(root):
    folder = root/"grammar"
    folder.mkdir()
    stats,clocks,inputs = [],[],[]
    for z in panels():
        inputs.append((z.name,z.signal,z.rows[0],",".join(z.rows[1:])))
        t0 = perf_counter_ns()
        model = Compiler(z.rows,z.signal)
        g = model.graph
        t1 = perf_counter_ns()
        dump(g,folder/(z.name+".tsv"))
        stats.append((z.name,len(z.rows)-1,len(z.rows[0]),z.signal,model.score,g.count,
                      len(model.bags),model.weight.count(1),len(g.mask),len(g.used),
                      *(model.stats[s] for s in STATS)))
        clocks.append((z.name,t1-t0,perf_counter_ns()-t1,getrusage(RUSAGE_SELF).ru_maxrss))
        print(*stats[-1],flush=True)
        del model,g
        gc.collect()
    save(root/"s32-separator-inputs.tsv","case signal ua tips",inputs)
    save(root/"s32-separator-compile.tsv",TABLE,stats)
    save(root/"compile-clock.tsv","case compile_ns dump_ns peak_rss_kib",clocks)


if __name__=="__main__":
    cli = ArgumentParser(description=__doc__)
    cli.add_argument("out",type=Path)
    run(cli.parse_args().out)
