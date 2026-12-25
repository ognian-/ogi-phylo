"""All historical panels, including the old additions outside the main grammar."""
from pathlib import Path
import sys
from subprocess import run
from b36_distance import build,HERE,PREV,card,rows,verify_inputs,PICKS,ANCHORS

OLD = [('A','24.zSsgzIxi','1000-10'),('B','24.zSsgzIxi','2000-14'),
       ('H','27.vrbzyRru','panel-34'),('R','27.vrbzyRru','16995-old'),
       ('X','28.6yV6R34x','graft/47256-new'),('W','28.6yV6R34x','double/9387-new'),
       ('Z','28.6yV6R34x','double/1436-new'),('P','28.6yV6R34x','triple/9899-new'),
       ('N','29.mhdFDpuN','second/17337-all'),('M','30.H0IyfLus','plan/18444-all'),
       ('D31','31.hrSfmI5A','plan/24492-all'),('D32','32.KvjqtxmH','plan/31926-all'),
       ('D33','33.E0k2xWC6','batch/31926-all'),('D34','34.5CDG4dw9','batch/34608-all'),
       ('PA34','34.5CDG4dw9','pair/34608-all')]
OLD.extend((name,'35.uaa3dHT0','prior/'+path) for name,path in
           [('pair34','T-pair'),('small34','T-small'),('opt34','T-optimum'),('V34','V-optimum')])
OLD.extend([('A35','35.uaa3dHT0','duo/38233-all'),('D35','35.uaa3dHT0','batch/38233-all')])


def history(data):
    for name,key,path in OLD:
        yield name,data/f'larch3-A{key[:2]}-B{key}/distance/{path}.tsv'


def audit(folder,data,grammar,base,prev,old,anchors=ANCHORS):
    prefix = (HERE/'b35_distance_overlap.cpp').read_text().split('int main(int argc')[0]
    source = folder/'overlap.cpp'
    source.write_text(prefix+(HERE/'b36_overlap.cpp').read_text())
    tool = folder/'overlap'
    build(folder,source,tool.name,2)
    args = [tool,folder]

    def append(file):
        args.extend([file,card(file)])

    for file in (grammar,base,prev,*(folder/a/f'{anchors[-1]}-all.tsv'for a in ('duo','batch'))):
        append(file)
    for branch in ('duo','batch'):
        append(base)
        plan = rows(folder/branch/'active.tsv')
        args.append(str(len(plan)))
        for r in plan:
            q = r['state']
            args.extend([branch+'-'+q,r['mask']])
            for side in ('old','new','all'):
                append(folder/branch/f'{q}-{side}.tsv')
            test = int(q) not in anchors
            args.append(str(int(test)))
            if test:
                for side in ('old','new'):
                    append(folder/'isolated'/f'{q}-{side}.tsv')
    for key,file in old:
        args.append(key)
        append(file)
    run(args,check=True)


if __name__=='__main__':
    folder,data = map(Path,sys.argv[1:])
    audit(folder,data,*verify_inputs(data),data/PREV/'distance/batch/38233-all.tsv',history(data))
