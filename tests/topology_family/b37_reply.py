"""Verify every placed free product, then price all grant transitions."""
from pathlib import Path
import tempfile
import os
import subprocess as sp
from optimal import check
from b36_reply import HERE,program,collect,audit
from b36_enrich_chart import total


def trim(work,previous,current,path,verify):
    tool=path/'compare'
    sp.run([os.environ.get('CXX','g++'),'-O3','-march=native','-std=c++20',
            HERE/'b37_base.cpp','-lgmpxx','-lgmp','-o',tool],check=True)
    for name in ('claims.tsv','packets.tsv'):
        (path/name).symlink_to((current/name).resolve())
    job=[tool,previous/'full/restricted.tsv',total(previous),current/'full/restricted.tsv',
         total(current),str(path)+'/']
    (path/'trim.tsv').write_bytes(sp.check_output(job))
    for k in ('trim.tsv','unreached.tsv'):
        raw=(path/k).read_bytes()
        if verify:
            check((work/k).read_bytes()==raw,'changed physical trim')
        else:
            (work/k).write_bytes(raw)
    print((path/'trim.tsv').read_text(),flush=True)


def reprice(mode,work,source,previous,number,arms):
    check(__debug__,'assertions required')
    with tempfile.TemporaryDirectory() as tmp:
        path=Path(tmp)
        chart=f'B{number}'
        program(path,source,'run' if mode=='collect' else 'check',arms,number)
        if mode=='collect':
            collect(work,source,previous,path,chart,arms)
            return
        with tempfile.TemporaryDirectory()as sub:
            trim(work,previous,source,Path(sub),mode=='check')
        copy=path/'b35_reply_inputs.py'
        script=copy.read_text()
        old="    assert build['first_grants'] == initial['live_rules'] == build['arcs'] - build['placements']"
        start="counts.get(parent, (initial['optimum'], initial['live_rules']))"
        check(script.count(old)==script.count(start)==1,'changed price contract')
        script=script.replace(old,"""    support = record(output.parent/'trim.tsv')
    assert support['states'] == build['states'] and support['live'] == initial['live_states']
    assert support['placements'] == build['placements'] and support['old_count'] == initial['optimum']
    assert support['reached'] == initial['live_rules']
    assert build['first_grants'] == support['free'] == build['arcs'] - build['placements']
    assert support['free'] == support['reached'] + support['dead']
    assert max(support['below'], support['above']) <= support['dead'] <= support['below']+support['above']""")
        copy.write_text(script.replace(start,start.replace("initial['live_rules']","support['free']")))
        audit(work,source,previous,path,chart,mode=='check')
