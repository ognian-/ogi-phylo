"""Parametrize the two B35 native samplers using an independently pinned inventory."""
from hashlib import sha256
from pathlib import Path
from subprocess import run
from argparse import ArgumentParser
import os
from optimal import check

HERE=Path(__file__).parent.resolve()
PREV='larch3-A35-B35.uaa3dHT0'
BONUSES=(9,18,36,72)


def hashed(path):
    from hashlib import file_digest
    with path.open('rb') as f:return file_digest(f,'sha256').hexdigest()


def source(name,number,paid,bonuses,active):
    s=(HERE/f'b35_enrich_{name}.cpp').read_text()
    def change(a,b):
        nonlocal s
        check(s.count(a)==1,'changed enrichment template '+a)
        s=s.replace(a,b)
    if name in ('draw','previous'):
        seeds=[sha256(f'B{number}/draw/{j}'.encode()).hexdigest()[:16] for j in range(8)]
        i=s.index('constexpr Wide histories[]{')+len('constexpr Wide histories[]{')
        change(s[i:s.index('};',i)],','.join('0x'+v+'ULL'for v in seeds))
        if name=='draw':
            change('reward[]{1,3,6,9}','reward[]{'+','.join(map(str,bonuses))+'}')
        else:
            change('arm ? 3*arm : 1','std::array<U,4>{'+','.join(map(str,bonuses))+'}[arm]')
        # Preserve physical streams and all costs. The independent replay
        # deliberately computes credit using the pre-existing dense lookup.
    if name=='validate':
        change('34881786',str(active))
    if name=='market':
        change('bonus[]{1,3,6,9}','bonus[]{'+','.join(map(str,bonuses))+'}')
        change('if(arm==1)','if(k%4==0)')
        change('10*bonus[j]+bonus[k]','10000*bonus[j]+bonus[k]')
        change('mix<<99','mix<<10001*bonus[3]')
        change('11*bonus[j]','10001*bonus[j]')
        change('        check(removal.flush()', '#include "b36_repeat.hpp"\n        check(removal.flush()')
    s=s.replace('35026032',str(paid))
    return s.replace('B34',f'B{number-1}').replace('b34_',f'b{number-1}_')


def compile_one(folder,name,number,paid,bonuses,active):
    src=folder/(name+'.cpp')
    src.write_text(source(name,number,paid,bonuses,active))
    run([os.environ.get('CXX','g++'),'-O2','-march=native','-std=c++20','-I',HERE,
         src,'-lgmpxx','-lgmp','-o',folder/name],check=True)


def draw(folder,prior,obs,number,paid,count,bonuses,protocol):
    folder.mkdir(parents=True)
    (folder/'protocol.txt').write_bytes(protocol.read_bytes())
    history=prior/'full/restricted.tsv'
    old=prior/'dormant.tsv'
    def seal(name,paths):
        (folder/name).write_text(''.join(f'{hashed(folder/q)}  {q}\n' for q in paths))
    seal('lock.sha256',['protocol.txt'])
    for name in ('draw','previous'):
        compile_one(folder,name,number,paid,bonuses,None)
        dest=folder if name=='draw'else folder/'replay'
        if name!='draw':dest.mkdir()
        with (dest/'inventory.tsv').open('wb')as f:
            run([folder/name,obs,history,str(count),old,str(dest)+'/'],stdout=f,check=True)
        same='inventory.tsv draws.tsv drawing.tsv waves.tsv donors.tsv dormant.tsv claims.tsv packets.tsv'.split()
        if name=='draw':
            seal('holdout.sha256',['lock.sha256',*same,'parent-credit.tsv','first.tsv'])
            print((folder/'inventory.tsv').read_text(),flush=True)
        else:
            with (folder/'replay.tsv').open('w')as f:
                print('file\tsha256',file=f)
                for q in same:
                    run(['cmp',folder/q,dest/q],check=True)
                    print(q,hashed(dest/q),sep='\t',file=f)
                    (dest/q).unlink()
            dest.rmdir()


if __name__=='__main__':
    a=ArgumentParser()
    a.add_argument('folder',type=Path)
    a.add_argument('data',type=Path)
    args=a.parse_args()
    prior=args.data/PREV/'enrichment'
    pub=HERE.parents[1]/'publication/A35-B35'
    from csv import DictReader
    def read(name):
        with (pub/('b35-enrich-'+name+'.tsv')).open()as f:return list(DictReader(f,delimiter='\t'))
    checks={r['file']:r['sha256']for r in read('pins')}
    for q in ('full/restricted.tsv','dormant.tsv'):
        check(hashed(prior/q)==checks[q],'B35 inventory changed')
    record,=read('result')
    obs=args.data/'larch3-A19-B19.eMcgLgLA/enrichment/obs.txt'
    draw(args.folder,prior,obs,36,int(record['paid']),int(record['total']),BONUSES,HERE/'b36_enrich_protocol.txt')
