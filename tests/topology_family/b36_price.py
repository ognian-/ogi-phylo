"""Instrument the full open trial phase without changing the literal verifier."""
from pathlib import Path
import sys
from b36_distance import build,HERE
from optimal import check


def compile_price(folder):
    source=(HERE/'b35_distance_price.cpp').read_text()
    def change(a,b):
        nonlocal source
        check(source.count(a)==1,'new price template')
        source=source.replace(a,b)
    change('    vector<Job> pending;', '    vector<Job> pending;\n#include "b36_mixed.hpp"')
    change('        const auto data=stream.measure(path);',
           '        const auto data=stream.measure(path);\n        replay_open(path,data);')
    change('        shell.compute(depth);','        child=&exposed;\n        shell.compute(depth);')
    change('                auto q=translate(shell.s.bank,key);',
           '                auto q=translate(shell.s.bank,key);\n                external[d].emplace_back(q,cost);')
    change('            for(auto& [key,c]:opened[d])',
           '            child=&inside;\n            external[d].assign(opened[d].begin(),opened[d].end());\n'
           '            for(auto& [key,c]:opened[d])')
    path=folder/'price.cpp'
    path.write_text(source)
    build(folder,path,'price')


if __name__=='__main__':compile_price(Path(sys.argv[1]))
