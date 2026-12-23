"""Generate tied response menus, then run native donor interventions in isolated branches."""
from concurrent.futures import ProcessPoolExecutor
from functools import lru_cache
from pathlib import Path
from random import Random
from tempfile import TemporaryDirectory
import runpy
import sys

from a15_founder import check, nni, proper, parse, tags, table
from a15_founder_native import digest, read
from t18_policy import price
from t18_walk import Alignment, replay
from t19_replan import literal_tree, merged
from t19_native import batch
from t21_acquire import donor, literal
from t23_acquire import TOOL
from t24_acquire import BINARY
from t24_predict import distribution

HERE = Path(__file__).parent
PINS = {
    'd2': '2b9d8a8eb40411021ee9f49c2915e415c6f838fea2c56991e3ca367cfab9c3e3',
    'd5': '3c6e83ff0e6a399c55c85feef78b68e29f31ff4e77a741fff4468cbe88b56a6c',
    'd6': 'ef1bf1550cc004033bce4a72ba95790f54b68d70e0017328817c777a71eed9b5',
    'd10': '660fbf035ced3cd39d7591e670238a59fd25236217a2cb8da5a2f3c3291260dc',
}
SPEC = HERE/'t25_response_protocol.txt'
MENU = 'panel seed role score key clades'
SETUP = 'panel seed attempt n sites varying tries probes joins roots charts rules count'
ANS = ('panel seed slot step key before recipient volume chart_work pairs physical '
       'donor profile tbr witness clades')


def writepins(folder, files):
    return ''.join(f'{digest(folder/k)}  {k}\n' for k in files)


def checkpins(folder, path):
    for line in path.read_text().splitlines():
        sha,k=line.split('  ',1)
        check(digest(folder/k)==sha,('pin drift',k))


@lru_cache(maxsize=1)
def wire():
    return runpy.run_path(str(HERE.parents[1]/'tools'/'generate_workloads.py'))


class Physical(Alignment):
    def __init__(self,root,panel):
        super().__init__(root,panel)
        check(digest(self.path)==PINS[panel], 'R21 input changed')
        ref=self.graph.reference
        self.names=[x.decode() for x in sorted(self.ranks)]
        self.refid=self.graph.reference_id.decode()
        obs=replay.parse_tree(self.graph,literal=True)[0]
        self.identity=replay.bound['reference_and_observations_pin'](
            obs,ref,self.graph.reference_id)
        self.active=[i for i,c in enumerate(self.columns) if len(set(c))>1]
        self.ref=[b'ACGT'.index(ref[i]) for i in self.active]

    def export(self,tree,path):
        """Sparse form of the standard Fitch traceback. Constants never mutate."""
        varint,integer,message,text=(wire()[k] for k in ('varint','integer','message','text'))
        records=[]
        labels=[None]
        def visit(t,parent,idx,old):
            i=len(labels)
            labels.append(None if t.left else self.names[t.mask.bit_length()-1])
            row=[]
            edge=integer(1,len(records))+integer(2,parent)+integer(3,idx)+integer(4,i)
            for pos,b,digit in zip(self.active,old,format(t.profile,'x'),strict=True):
                value=int(digit,16)
                x=b if value & (1<<b) else (value&-value).bit_length()-1
                row.append(x)
                if x!=b:
                    mutation=(integer(1,pos+1)+integer(2,b)+message(3,varint(x))+
                              text(5,'chromosome_1'))
                    edge+=message(5,mutation)
            records.append(message(1,edge))
            if t.left:
                visit(t.left,i,0,row)
                visit(t.right,i,1,row)
        visit(tree,0,0,self.ref)
        vertices=[message(2,integer(1,i)+(text(2,name) if name else b''))
                  for i,name in enumerate(labels)]
        path.write_bytes(b''.join([*records,*vertices,text(3,self.refid),
                                    message(4,self.graph.reference)]))
        check(literal(self,path).key==tree.key, 'sparse serialization mismatch')


def cases(part):
    if part=='train':
        return [(p,i) for i in range(16) for p in ('d2','d10')]
    check(part=='held','unknown cohort')
    return [(p,i) for i in range(16,28) for p in PINS]


def menu(e,panel,seed,previous):
    start=e.work.copy()
    tries=charts=0
    for attempt in range(12):
        key=f'T25-response-{panel}-{seed}-{attempt}'
        rng=Random(key+'/edits')
        t=e.resolve(key)
        trail=[t]
        changes=set()
        for _ in range(2+2*(seed%4)):
            moves=list(nni(t))
            rng.shuffle(moves)
            value=e.score(t)
            for act,old,p in moves:
                u=e.move(t,act)
                if e.score(u)>value:
                    t=u
                    trail.append(u)
                    changes.update((old,p,act[0],act[1],act[0]|act[1]))
                    break
            else:
                raise RuntimeError('no uphill neighbor')
        peers=[t]
        value=e.score(t)
        moves=list(nni(t))
        rng.shuffle(moves)
        # Directly touching the last edited region is a source-sampling
        # criterion. It is common to every method in this comparison.
        near=[m for m in moves if changes.intersection((m[1],m[2],*m[0]))]
        used=set()
        total=1
        for pool,target in ((near,4),(moves,6)):
            for act,_,_ in pool:
                if len(peers)==target: break
                if act in used: continue
                used.add(act)
                u=e.move(t,act)
                if e.score(u)!=value: continue
                v,c,h=price(e,merged([*peers,u]))
                tries+=1
                charts+=h
                if v==value:
                    peers.append(u)
                    total=c
        keys={v.key for v in peers}
        if len(keys)==6 and keys.isdisjoint(previous):
            previous.update(keys)
            results=[]
            for j,u in [*enumerate(trail[-3:-1],-2),*enumerate(peers)]:
                results.append([panel,seed,j,e.score(u),u.key.hex(),tags(proper(u))])
            w=e.work-start
            return results,[panel,seed,attempt,e.n,len(e.columns),len(e.active),tries,
                    w['probe'],w['join'],w['reference'],charts,len(merged(peers)),total]
    raise RuntimeError('unavailable menu')


def prefix(root,out):
    out.mkdir(exist_ok=True)
    (out/'protocol.txt').write_bytes(SPEC.read_bytes())
    for panel in PINS:
        e=Physical(root,panel)
        previous=set()
        for part in ('train','held'):
            for p,i in cases(part):
                if p!=panel: continue
                rows,bill=menu(e,panel,i,previous)
                folder=out/part/f'{panel}-{i}'
                folder.mkdir(parents=True)
                table(folder/'menu.tsv',MENU,rows)
                table(folder/'setup.tsv',SETUP,[bill])
        print('menus',panel,len(previous),flush=True)
    files=['protocol.txt']+[f'{part}/{p}-{i}/{x}.tsv' for part in ('train','held')
                for p,i in cases(part) for x in ('menu','setup')]
    (out/'prefix.sha256').write_text(writepins(out,files))


def load(e,folder):
    rows=read(folder/'menu.tsv')
    check([int(r['role']) for r in rows]==list(range(-2,6)), 'role drift')
    trees=[e.read(parse(r['clades'])) for r in rows]
    check(all(u.key.hex()==r['key'] and e.score(u)==int(r['score'])
              for u,r in zip(trees,rows,strict=True)), 'source drift')
    peers=trees[2:]
    score,count,_=price(e,merged(peers))
    check(all(e.score(v)==score for v in peers) and
          count==int(read(folder/'setup.tsv')[0]['count']), 'untied opening')
    return trees[:2],peers


def acquire_one(args):
    root,folder,panel,i=args
    tool=root/BINARY
    e=Physical(root,panel)
    _,peers=load(e,folder)
    base=merged(peers)
    outcomes=[]
    tasks=[]
    with TemporaryDirectory(dir=folder) as name:
        temp=Path(name)
        for j,t in enumerate(peers):
            src=temp/f'{j}.pb'
            e.export(t,src)
            view=base
            for step in (1,2):
                dst=temp/f'{j}-{step}'
                u,p,w=donor(e,tool,src,dst)
                view=view|literal_tree(u)
                v,c,h=price(e,view)
                check((v,c)==distribution(e,view)[:2],'count disagreement')
                tasks.append((e,view,frozenset(),0))
                source=dst/'witness.pb'
                outcomes.append([panel,i,j,step,t.key.hex(),e.score(t),v,c,None,h,
                                 e.score(u),u.key.hex(),p,w,digest(source),tags(proper(u))])
                src,t=source,u
        for r,(v,_,_) in zip(outcomes,batch(tool,temp,'verify',tasks),strict=True):
            check(r[6]==int(v['price']), 'chart disagreement')
            r[8]=int(v['work'])
    table(folder/'outcomes.tsv',ANS,outcomes)
    return folder.name


def acquire(root,out,part,workers):
    check(1<=workers<=2 and digest(root/BINARY)==TOOL,'workers or tool')
    checkpins(out,out/'prefix.sha256')
    if part=='held':
        checkpins(out,out/'forecast.sha256')
        checkpins(HERE,out/'code.sha256')
        checkpins(out,out/'train.sha256')
        checkpins(out,out/'features.sha256')
    wave=cases(part)
    tasks=[(root,out/part/f'{p}-{i}',p,i) for p,i in wave]
    with ProcessPoolExecutor(max_workers=workers) as pool:
        for t in pool.map(acquire_one,tasks):
            print(part,t,flush=True)
    (out/(part+'.sha256')).write_text(writepins(out,[f'{part}/{p}-{i}/outcomes.tsv' for p,i in wave]))


if __name__=='__main__':
    phase=sys.argv[1]
    root,out=map(lambda s:Path(s).resolve(),sys.argv[2:4])
    if phase=='prefix':
        prefix(root,out)
    else:
        acquire(root,out,phase,int(sys.argv[4]))
