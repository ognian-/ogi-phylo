"""Collect every deficient physical comparison, then run a locked held family."""
from pathlib import Path
import json
import sys
import subprocess as sp
from collections import Counter
import u36_probes as old
from u36_probes import FOREST,MASK,LEAVES,ORIGINAL,SWAP,STAGED,JOINT,BANK
from optimal import check
from t29_live_open import save

HERE=Path(__file__).resolve().parent
BASE=ORIGINAL+SWAP+STAGED
PANELS=(BASE,ORIGINAL+JOINT)


def program():
    source=(HERE/'u36_probes.cpp').read_text()
    def change(a,b):
        nonlocal source
        check(source.count(a)==1,'missing native section')
        source=source.replace(a,b)
    change('int main(){','int main(int argc,char** argv){')
    change('for(int p=1;p<=5;++p){','for(int p=1;p<=(argc==1?5:8);++p){')
    change('++raw[d];',r'''++raw[d];
    if(p<=5 && d[0]<3){
        for(int j=0;j<m;++j)if(i!=j){
            int deficit=3-popcount((enc.response^originals[j])&panels[0]);
            if(deficit>0){
                cout<<"need "<<p<<' '<<i<<' '<<j<<' '<<deficit;
                for(unsigned char c:enc.bytes)cout<<' '<<int(c);
                cout<<'\n';
            }
        }
    }''')
    change('if(p==2){',r'''if(p>5){
                for(auto pair:sets[i]){
                    if(__builtin_popcountll(U(pair))+__builtin_popcountll(U(pair>>64))!=2)continue;
                    for(int j=0;j<n;++j){
                        Mask tip=Mask(1)<<j;
                        if(tip&pair)continue;
                        Mask tri=pair|tip;
                        bool same=find(sets[i].begin(),sets[i].end(),tri)!=sets[i].end();
                        if(p!=8 && (p==6)!=same)continue;
                        Tree u;
                        u.prune(t,t.size-1,tri);
                        assert(u.size==183);
                        int top=u.size;
                        for(auto inner:{pair,low(pair)|tip,(pair^low(pair))|tip}){
                            if((inner==pair)!=(p!=8))continue;
                            int a=u.leaf(id(low(inner)));
                            int b=u.leaf(id(inner^low(inner)));
                            int c=u.leaf(id(tri^inner));
                            int three=u.link(u.link(a,b),c);
                            for(int e=0;e<top;++e){
                                Tree graft;
                                auto copy=[&](auto& apply,int k)->int{
                                    auto v=u.a[k];
                                    int r;
                                    if(v.a<0)r=graft.leaf(id(v.mask));
                                    else{
                                        int x=apply(apply,v.a),y=apply(apply,v.b);
                                        r=graft.link(x,y);
                                    }
                                    if(k==e)r=graft.link(r,apply(apply,three));
                                    return r;
                                };
                                copy(copy,top-1);
                                score(p,i,graft);
                            }
                            u.size=top;
                        }
                    }
                }
            }else if(p==2){''')
    return source


def encode(repair):
    menu=list(dict.fromkeys(BANK+repair))
    fields=(*PANELS,BASE+repair,ORIGINAL+SWAP)
    check(len(menu)<64 and len(set(BASE+repair))==len(BASE+repair),'duplicate or overwide panel')
    # The query and tree masks use the physical U36 encoding.
    def pack(x):
        m=sum(1<<j for j,v in enumerate(LEAVES) if v&x)
        check(x&~MASK==0,'unknown name')
        print(m&((1<<64)-1),m>>64)
    print(len(menu))
    for q in menu:
        values=(q,) if type(q)==int else q
        print(len(values))
        for v in values:
            pack(v)
    for col in fields:
        print(sum(1<<menu.index(z) for z in col))
    for tree in FOREST:
        for a in sorted(tree):
            pack(a)
    return menu


def native(work,repair=None):
    work.mkdir(parents=True,exist_ok=True)
    src=work/'native.cpp'
    src.write_text(program())
    tool=work/'run'
    sp.run(['g++','-std=c++20','-O3','-march=native',str(src),'-o',tool],check=True)
    name='calibration' if repair is None else 'held'
    from contextlib import redirect_stdout
    with (work/(name+'.in')).open('w')as file,redirect_stdout(file):
        menu=encode(repair or [])
    with (work/(name+'.in')).open()as file,(work/(name+'.txt')).open('w')as stream:
        sp.run([tool]+(['held'] if repair is not None else []),stdin=file,stdout=stream,check=True)
    return menu


def decode(data):
    it=iter(data)
    T=set()
    def visit():
        k=next(it)
        if k:
            return LEAVES[k-1]
        a,b=visit(),visit()
        check(not a&b and a&-a<b&-b,'noncanonical name')
        T.add(a|b)
        return a|b
    check(visit()==MASK and next(it,None)is None and len(T)==94 and T not in FOREST,'invalid tree')
    return frozenset(T)


def demands(path):
    result=[]
    for line in path.read_text().splitlines():
        if line.startswith('need '):
            p,i,j,d,*key=map(int,line.split()[1:])
            t=decode(key)
            check(i!=j and p==5 and 3-(old.direct(t,BASE)^old.direct(FOREST[j],BASE)).bit_count()==d>0,
                  'not a deficit')
            result.append((i,j,t,d))
    check(len({q[2]for q in result})==658,'earlier calibration changed')
    return result


if __name__=='__main__':
    work=Path(sys.argv[1])
    if len(sys.argv)==2:
        native(work)
        print(Counter(r[3]for r in demands(work/'calibration.txt')))
    else:
        bank=[tuple(v) if type(v)==list else v for v in json.loads(Path(sys.argv[2]).read_text())['added']]
        native(work,bank)
