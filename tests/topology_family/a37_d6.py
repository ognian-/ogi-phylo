"""Condition the next seven complete left keys. Distinguish variants at key 44."""
from pathlib import Path
from unittest.mock import patch
import sys
import a36_d6 as prior
from a19_repack import check
from a26_marked import read,key
from a36_d6_report import load
from c37_sources import A36,verify

# Most frequent simultaneous requirements on measured sites, paired
# with the more permissive two-colour reading on site 960.
FOCUS={62:'2222222221122',124:'2222222222221',44:'2222222222122',
       265:'2221222222121',88:'2122232222222',249:'2221232222121',37:'2212222222222'}
FULL={62:199,124:650,44:122,265:1288,88:445,249:1220,37:98}
ROOM={62:4,124:3,44:4,265:5,88:4,249:2,37:3}
BANKS={name:{k:(word,ROOM[k]-j) for k,word in FOCUS.items()}
       for name,j in [('narrow',1),('full',0)]}
TASKS=('k62','k124','k44','remaining','expanded')


def previous(data):
    verify(data,A36,36,{'d6'})
    bank,saved,_=load(data)
    earlier=data/A36/'d6'
    for z in read(earlier,'d6-rows.tsv'):
        tag=key(z),int(z['rank'])
        check(saved.get(tag,int(z['previous']))==int(z['previous']),'old row identity')
        saved[tag]=int(z['wider'])
    leaders=[(int(z['measured_key']),int(z['full_key']))for z in read(earlier,'d6-next.tsv')
             if z['panel']=='left']
    check(leaders[:len(FULL)]==list(FULL.items()),'stale priority')
    return bank,earlier,saved


def compile_large(build):
    # A35 used a 4-bit unary reserve per site. For five spare units,
    # keep 5 bits only at sites needing overlap. Apply the same layout
    # to every subset in the query and reject an over-wide request.
    with patch.object(prior,'run'):
        prior.compile_star(build)
    src=build/'sparse.cpp'
    code=src.read_text()
    for before,after in (
        ('room<=4','room<=5'),
        ('int used=0;\n      for (int j=0;j<width;++j)',
         'int used=0,slot=0;\n      for (int j=0;j<width;++j)'),
        ('if (overlap) reserve|=U((1<<cost)-1)<<(4*j);',
         'if (overlap) {\n'
         '          int offset=room==5 ? 5*slot++ : 4*j;\n'
         '          check(offset+(room==5 ? 5 : 4)<=60 && cost<=room);\n'
         '          reserve|=U((1<<cost)-1)<<offset;\n'
         '        }')):
        check(code.count(before)==1,'changed packed junction')
        code=code.replace(before,after)
    src.write_text(code)
    prior.run([prior.os.environ.get('CXX','g++'),'-O3','-march=native','-std=c++17','-I',prior.HERE,
               src,'-lgmpxx','-lgmp','-o',build/'star-next'],check=True)
    (build/'star-next').replace(build/'star')


def solve(data,build,folder,reverse,banks=BANKS):
    compile_large(build)
    for name,q in banks.items():
        with patch.dict(prior.QUERIES,q,clear=True):
            prior.solve(data,build,folder/name,q,reverse)


if __name__=='__main__':
    data,build,dest=map(Path,sys.argv[1:4])
    previous(data)
    chosen=sys.argv[5:] or BANKS
    solve(data,build,dest,sys.argv[4]=='reverse',{k:BANKS[k] for k in chosen})
