"""Price the four-major alternative inside a common envelope with the minor."""
from pathlib import Path
import subprocess as sp
import sys
from optimal import check
from b36_distance import build,HERE,rows,card,call,mixed as price
from b36_overlap import history
from b38_distance import PICKS,ANCHORS,inputs,PREVIOUS,ORIGIN,A36,A37

EXTRA=25392


def parts(data):
    yield from history(data)
    for n,key,last in ((36,A36,41272),(37,A37,PREVIOUS[-1])):
        for tag,group in (('A','duo'),('D','batch')):
            yield tag+str(n),data/key/f'distance/{group}/{last}-all.tsv'


def prepare(out,data):
    grammar,base=inputs(data,38,A37,ORIGIN,PICKS,ANCHORS)
    candidates={int(r['state']):r for r in rows(out/'U-candidates.tsv')}
    selected=(*PICKS,EXTRA,*ANCHORS)
    tag=','.join('{'+str(i)+','+candidates[i]['image']+'}'for i in selected)
    template=(HERE/'b35_distance_batch.cpp').read_text().split('// All 448 possible transitions')[0]
    start=template.index('const vector<Arc> targets=')
    stop=template.index(';',start)
    template=template[:start]+'const vector<Arc> targets={'+tag+'}'+template[stop:]
    for a,b in (('ncuts=7','ncuts=8'),('k>0 && j<4','k>0 && j<5')):
        check(template.count(a)==1,'changed batch')
        template=template.replace(a,b)
    folder=out/'plus'
    folder.mkdir()
    source=out/'extend.cpp'
    source.write_text(template+(HERE/'b38_extend.cpp').read_text())
    build(out,source,'extend',2)
    call(folder/'active.tsv',[out/'extend',base,card(base),grammar,card(grammar),folder])
    sp.run(['cmp',folder/'control.tsv',out/f'batch/{ANCHORS[-1]}-all.tsv'],check=True)


def audit(out,data):
    folder=out/'plus'
    source=out/'extended-audit.cpp'
    prefix=(HERE/'b35_distance_overlap.cpp').read_text().split('int main(int argc')[0]
    source.write_text(prefix+(HERE/'b38_extended_audit.cpp').read_text())
    build(out,source,'extended-audit',2)
    args=[out/'extended-audit',folder,rows(folder/'active.tsv')[0]['mask']]
    def add(f):
        args.extend([f,card(f)])
    add(data/A37/'enrichment/full/restricted.tsv')
    add(out/f'batch/{ANCHORS[-1]}-all.tsv')
    for s in ('common','major',f'{EXTRA}-all',f'{EXTRA}-old',f'{EXTRA}-new','prefix'):
        add(folder/f'{s}.tsv')
    for name,file in parts(data):
        args.append(name)
        add(file)
    call(folder/'audit.tsv',args)


if __name__=='__main__':
    out,data=map(Path,sys.argv[1:3])
    if sys.argv[3]=='prepare':
        prepare(out,data)
    elif sys.argv[3]=='price':
        price(out,data,'plus',(EXTRA,),False)
    elif sys.argv[3]=='audit':
        audit(out,data)
    else:
        raise ValueError(sys.argv[3])
