"""Separate vector work, priority reads, projection setup, clocks and catalogue build."""
from collections import defaultdict
from pathlib import Path
import sys
from campaign import table
from optimal import check
from u30_run import rows


def run(root,obstructions,label='u36'):
    def path(name):
        return root/f'{label}-{name}.tsv'
    catalog,=rows(root/'catalogue.tsv')
    builds,cpu,wall=(int(catalog[k]) for k in ('joins','cpu_ns','wall_ns'))
    clocks=rows(path('time'))
    grouped=defaultdict(list)
    for r,c,t in zip(rows(path('runs')),rows(path('costs')),clocks,strict=True):
        check(all(r[k]==c[k]==t[k] for k in ('group','region','arm')),'misaligned clock')
        grouped[r['arm']].append((r,c,t))
    deadlines,access,io=[],[],[]
    for arm,trial in grouped.items():
        loads=sum(int(r['depth'])>=8 for r,c,t in trial)
        for tag,reps in (('warm',0),('pooled',int(loads!=0)),('single',loads)):
            # One-time fees use a single alphabet, they are not added
            # to the full alignment vector work column.
            total=lambda k:sum(int(t[k]) for r,c,t in trial)
            access.append((arm,tag,len(trial),loads,reps,reps*builds,reps*int(catalog['writes']),
                           sum(int(r['spent']) for r,c,t in trial),total('support_cpu')+cpu*reps,
                           total('support_wall')+wall*reps))
            if tag=='pooled':
                continue
            def limit(field,ms):
                premium=cpu if field=='cpu' else wall
                return sum(int(r['complete']) for r,c,t in trial
                           if int(t['support_'+field])+
                           (premium if int(r['depth'])>=8 and tag=='single' else 0)<=ms*1000000)
            deadlines.append((arm,tag,len(trial),*(limit(k,ms) for k in ('cpu','wall')
                            for ms in (100,500,2000,5000))))
        fields='idx_inserts idx_queries idx_steps idx_excluded ord_reads ord_samples ord_compares ord_changed'
        io.append((arm,len(trial),*(sum(int(c[k]) for r,c,t in trial) for k in fields.split()),
                   max(int(c['ord_peak']) for r,c,t in trial)))
    table(path('deadline-time'),'arm setup trials cpu100 cpu500 cpu2000 cpu5000 wall100 wall500 wall2000 wall5000',deadlines)
    table(path('catalogue-time'),'arm setup trials loads builds scalar writes vectors support_cpu support_wall',access)
    table(path('access'),'arm trials '+fields+' peak_bytes',io)

    # Reuse of clades and rules assumes the *same* projected optimum,
    # including its support. Restriction, ranking and any triple index
    # are still paid. Blind may execute the same number of proposals.
    timing={(r['group'],r['region'],r['arm'],r['ceiling']):int(r['cpu_ns'])
            for r in rows(path('queue-time'))}
    tasks=defaultdict(list)
    totals=[]
    for r in rows(path('steering')):
        tasks[(r['arm'],r['ceiling'])].append(r)
    for (arm,k),data in tasks.items():
        total=lambda key:sum(int(r[key]) for r in data)
        check(len(data)==84,'unpaired queue')
        for setup in ('cold','prepaid'):
            if arm=='refund' and setup=='prepaid':
                continue
            phases=['P']
            if arm!='refund' and setup=='cold':
                phases.append('projection')
            if arm not in ('blind','refund'):
                phases.extend(['restriction',arm+'-rank'])
            if arm in ('mixed','triple'):
                phases.append('triple-index')
            if arm=='mixed':
                phases.extend(['rule-rank','triple-rank'])
            clock=sum(timing[r['group'],r['region'],stage,'0'] for r in data for stage in phases)
            clock+=sum(timing[r['group'],r['region'],arm,k] for r in data)
            totals.append((arm,k,setup,len(data),total('trials'),total('work' if setup=='cold' else 'sunk'),
                           total('reads'),total('gain'),total('correct'),clock))
    table(path('queue-bills-time'),'arm limit setup runs trials joins reads gain correct cpu_ns',totals)

    if not obstructions:
        return
    cases=defaultdict(list)
    for g in ('old','10','11','12'):
        for r in rows(obstructions/f'cross-{g}.tsv'):
            cases[('old' if g=='old' else 'fresh',r['level'],r['policy'])].append(r)
    result=[]
    for key,group in cases.items():
        total=lambda field:sum(int(r[field]) for r in group)
        hit=lambda k:sum(r[k]==r['optimum'] for r in group)
        result.append((*key,len(group),hit('entry'),sum(r['reason']=='escape' for r in group),
                       sum(r['reason']=='budget' for r in group),hit('cap'),total('scans'),total('reads'),
                       total('paid'),total('proven'),total('complete'),total('total'),total('visits')))
    table(obstructions/'escape.tsv','group level policy runs already escape budget optimum '
          'scans reads charges proven complete total visits',result)


if __name__=='__main__':
    run(Path(sys.argv[1]),Path(sys.argv[2]))
