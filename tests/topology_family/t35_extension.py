"""Transfer complete physical witnesses. The receiving history pays for each visit."""
from collections import Counter,defaultdict
from contextlib import contextmanager
from gzip import compress,decompress
from pathlib import Path
from tempfile import TemporaryDirectory
from time import perf_counter_ns,process_time_ns

from a15_founder import Experiment,check,table
from a15_founder_native import digest as sha,read
from t20_menu import encode,decode
from t24_predict import distribution
from t25_install import DONORS
from t26_acquire import BINARY
from t28_founders import HERE,manifest,seal
from t28_live_open import words
from t28_live_run import State,COST
from t29_live_open import save
from t32_plan import draw_cost
from t35_founders import T34
from t35_grants import Anchor,files,verify as check_local
from t35_rule import EXAMPLES,rank
from t35_signal import inventory
from u30_payments import digest,masks

SOURCES = ('t35_extension.py',)
PUBLIC_ROWS = ('t35-returns.tsv',)
TIMES = 't35-extension-clock.tsv'
LOCKS = ('source.sha256','returns.sha256','raw.sha256')


def source(out):
    return manifest(HERE,SOURCES)+manifest(out,['live/raw.sha256'])


def locked(folder):
    return manifest(folder,['source.sha256','purchased.tsv',*PUBLIC_ROWS])


def physical(folder):
    return manifest(folder,['states.tsv','menus.tsv','returns.sha256',
                            *(p.relative_to(folder) for p in files(folder)),
                            *(p.relative_to(folder) for p in (folder/'native').glob('*.in.gz'))])


def verify(out):
    folder = out/'extension'
    for k,data in zip(LOCKS,(source(out),locked(folder),physical(folder)),strict=True):
        check((folder/k).read_text()==data,'changed T35 extension '+k)


@contextmanager
def unpacked(folder):
    """Expose the exact archived chart inputs for the existing native readers."""
    with TemporaryDirectory() as work:
        path = Path(work)/'extension'
        (path/'native').mkdir(parents=True)
        for k in ('donor','donors.tsv'):
            (path/k).symlink_to((folder/k).resolve())
        for data in (folder/'native').glob('*.in.gz'):
            request = path/'native'/data.stem
            request.write_bytes(decompress(data.read_bytes()))
            output = data.with_suffix('').with_suffix('.tsv')
            request.with_suffix('.tsv').symlink_to(output.resolve())
        yield path


class Transfer(Anchor):
    def __init__(self,root,out):
        self.tool = root/BINARY
        self.e = Experiment(root)
        self.folder = out/'extension'
        self.audit = False
        self.memo,self.charts,self.cases,self.donors,self.repairs = {},{},{},[],[]
        self.samples = defaultdict(set)
        self.tables,self.owned,self.menus = {},{},{}
        self.keys,self.source_menus,self.indices,self.banks = {},{},{},{}
        self.archived = inventory(root)
        self.ledger = []
        self.pending_draws = []
        self.labels = {}
        for folder in (out/'live',root/T34/'live'):
            older = folder!=out/'live'
            key = lambda r:(older,r['panel'],r['group'],r['lane'])
            for r in read(folder/'states.tsv'):
                if r['stage'] in ('repair','purchase') and (not older or r['trial'] in EXAMPLES):
                    self.keys[r['state']] = r
                    self.labels[r['state']] = key(r)
            for r in read(folder/'menus.tsv'):
                self.source_menus[r['grammar']] = decode(r['names'])
            for r in read(folder/'banks.tsv'):
                self.banks[key(r)] = decode(r['productions'])
            for r in read(folder/'rights.tsv'):
                rule, = decode(r['production'])
                self.indices.setdefault(key(r),defaultdict(dict))[r['kind']][rule] = int(r['bit'],16)
        self.active = None

    def chart(self,menu):
        n = len(self.charts)
        result = super().chart(menu)
        if len(self.charts)>n:
            request = self.folder/'native'/f'install-{n}.in'
            encoded = request.with_suffix('.in.gz')
            raw = request.read_bytes()
            encoded.write_bytes(compress(raw,compresslevel=2,mtime=0))
            check(decompress(encoded.read_bytes())==raw,'failed chart round trip')
            request.unlink()
        return result

    def switch(self,label):
        if label==self.active:
            return
        self.active = label
        _,panel,g,lane = label
        self.group = g
        self.header = dict(panel=panel,group=g,lane=lane)
        self.flags = self.indices[label]['optional']
        self.pre = self.indices[label]['inherited']
        self.bank = self.banks[label]
        self.bank_id = digest(encode(self.bank))
        self.cases.clear()

    def resume(self,r):
        row = self.keys[r['parent']]
        self.switch(self.labels[r['parent']])
        menu = self.source_menus[row['grammar']]
        due = self.owned[row['state']] = masks(self.pre,row['inherited'])
        paid = self.unpack(int(row['held'],16))
        check(row['version']==r['version']==digest(digest(encode(menu)),digest(encode(paid),encode(due)),
              self.bank_id),'wrong receiver')
        state = State(menu-paid,int(row['held'],16),int(row['price']),int(row['count']),
                      row['winner'],Counter({k:int(row[k]) for k in COST}))
        return row,state

    def archive(self,forecasts,stage):
        for r in forecasts:
            row,state = self.resume(r)
            trial,i = r['trial'],int(r['ordinal'])
            item = self.archived[r['entry']]
            check(item.donor['source']==r['source'] and item.event==r['event'],'wrong donor')
            # A file read of one canonical production per internal node.
            # Forecast fees are paid separately in the policy ledger.
            fee = 3*words(self.e)*(self.e.n-1)
            draw = item.tree,'-',fee
            post,grant = self.advance(state,draw)
            check(item.grant==grant,'changed physical outcome')
            a = self.record(trial,stage,post,row,grant,i)
            self.ledger.append(a)
            if stage=='early':
                bought = self.quote(post,trial,5,0)
                b = self.record(trial,'refill',bought,a,ordinal=i)
                self.ledger.append(b)
                self.schedule(b,bought,trial,'return',i)

    def repeat(self,draws):
        for r in draws:
            prev,state = self.resume(r)
            trial = f"repeat-{r['panel']}-{r['trial']}-{r['j']}"
            self.schedule(prev,state,trial,'repeat',int(r['side']),int(r['rank']))

    def schedule(self,prev,state,trial,stage,i,j=None):
        menu = self.menu(state)
        if menu not in self.tables:
            self.tables[menu] = distribution(self.e,menu)
        p,n,pick,work = self.tables[menu]
        check((p,n)==(state.score,state.count),'wrong third pool')
        if j is None:
            j = rank(trial,'third',n)
        t,cost = pick(j),draw_cost(self.e,work)
        row = dict(trial=trial,stage=stage,ordinal=i,parent=prev['state'],version=prev['version'],
                   rank=j,price=p,count=n,source=self.remember(t),draw=cost)
        self.pending_draws.append((row,self.active,prev,state,(t,j,cost)))

    def finish_draws(self):
        for r,label,prev,state,sample in self.pending_draws:
            self.switch(label)
            post,grant = self.advance(state,sample)
            self.ledger.append(self.record(r['trial'],r['stage'],post,prev,grant,r['ordinal']))
        self.e.verify(self.samples)
        table(self.folder/'donors.tsv',DONORS,self.donors)
        matched = {r['source']:r for r in read(self.folder/'donors.tsv')}
        check(all(matched[item.donor['source']]==item.donor for item in self.archived.values()),
              'fresh run differs from archived input or output')
        save(self.folder/'states.tsv',self.ledger)
        save(self.folder/'menus.tsv',[dict(grammar=h,names=code) for h,code in self.menus.values()])


def acquire(root,out):
    check_local(root,out)
    folder = out/'extension'
    folder.mkdir()
    seal(folder/LOCKS[0],source(out))
    start,cpu = perf_counter_ns(),process_time_ns()
    run = Transfer(root,out)
    for when in ('early','late'):
        run.archive(read(out/f'live/t35-{when}.tsv'),when)
        print('T35',when,len(run.ledger),'visits',len(run.charts),'charts',flush=True)
    run.repeat(read(out/'live/t35-repeat-draws.tsv'))
    save(folder/'purchased.tsv',run.ledger)
    save(folder/PUBLIC_ROWS[0],[r for r,*_ in run.pending_draws])
    seal(folder/LOCKS[1],locked(folder))
    print('T35 transfers sealed',sha(folder/LOCKS[1]),flush=True)
    run.finish_draws()
    seal(folder/LOCKS[2],physical(folder))
    save(folder/TIMES,[dict(stage='extension',wall_ns=perf_counter_ns()-start,
                           cpu_ns=process_time_ns()-cpu)])
    verify(out)
    print('T35 transfer visits',len(run.ledger),'donors',len(run.memo),'charts',len(run.charts),
          sha(folder/LOCKS[2]),flush=True)


if __name__=='__main__':
    import sys
    acquire(Path(sys.argv[2]).resolve(),Path(sys.argv[1]).resolve())
