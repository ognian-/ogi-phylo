"""Frozen A28 d10 parent counts and A27 signed wave-20 inclusions."""
from collections import defaultdict
from hashlib import sha256
from a19_repack import check, parse, pin, records
from a19_repack_rows import parse_terms
from a23_priority import load
from a25_assemble import disjoint, subset
from a27_modes_base import population
from a28_reprice import key
from a29_price import BASE, RANKS, inputs

A27 = 'larch3-A27-B27.vrbzyRru'
FILES = {
    'limits.tsv':'01a6314f1fc3b0e1b5ed4ae0d0a7934dbf59f87234cfe39ee6435985bc4ee2b4',
    'domains.tsv':'209e2b9264bde0d103755044e728e05b4bc1614413d4b43edf0e0dd8032b6587',
    'leaves-20.tsv':'9e663c65d9ad53cf7304c614434958b3108325ac182845640190b058fa77edfc',
    'origins-20.tsv':'7d2ed6d7ee18debe7cc263db541e0b0e9f661e21a2298b43e6544fd1fe5ac71f',
}


def ledger(data):
    src = data/BASE/'cuts'
    old = data/A27/'proof'
    for name,digest in FILES.items():
        pin((src if name in ('limits.tsv','domains.tsv') else old)/name,digest)
    limits = list(records(src/'limits.tsv'))
    signed = list(records(src/'domains.tsv'))
    check(len(limits)==2092 and len(signed)==1811,'wrong incoming ledger')
    return limits,signed


def filters(old,keys):
    """Stream only the selected cells but authenticate the complete signed index."""
    digest = sha256()
    out = defaultdict(list)
    with (old/'filters.tsv').open('rb') as stream:
        digest.update(stream.readline())
        for line in stream:
            digest.update(line)
            b,p,t,tail = line.split(b'\t',3)
            k = int(b),int(p),t.decode()
            if k in keys:
                z,m,a,c = tail.decode().rstrip('\n').split('\t')
                out[k].append((int(z),int(m),parse(a),parse(c)))
    check(digest.hexdigest()=='6f7791019af2c6343c33a13c2d38ed068ff3804d6459bfaef9e2f55f0dc23825',
          'wrong signed index')
    return out


class Panel:
    def __init__(self,out,data,ranks=RANKS):
        old = data/A27/'proof'
        limits,signed = ledger(data)
        prior = population(data)
        actual = load(old,20)
        addresses = {key(r) for r in signed if int(r['rank']) in ranks}
        selected = filters(old,addresses)
        source = inputs(data,ranks)
        for r in records(out/'third.tsv'):
            n = int(r['rank'])
            check('third' not in source[n],'duplicate third')
            source[n]['third'] = key(r),(int(r['floor']),parse_terms(r['fee']))
        self.ranks = ranks
        self.limits = {int(r['rank']):int(r['effective']) for r in limits}
        self.keys = {int(r['rank']):key(r) for r in limits}
        self.certs,self.children,self.parents = {},{},{}
        for n in ranks:
            k = self.keys[n]
            self.parents[n] = prior[k][0][:2]
            banks = source[n]
            check(set(banks)=={'block','soft','third'} and all(j==k for j,v in banks.values()),
                  'foreign parent price')
            self.certs[n] = tuple(banks[bank][1] for bank in ('block','soft','third'))
            self.children[n] = {}
            for r in signed:
                if int(r['rank'])!=n:
                    continue
                x = key(r)
                cell,owner,_,label,m = actual[x]
                check(owner==k and k==(*x[:2],r['parent']) and m==int(r['arithmetic'])
                      and subset(cell,self.parents[n]),'foreign child')
                terms = selected[x] if label else [(1,cell[2],*cell[:2])]
                check(label in (None,x) and all(z and mass and subset((a,b),cell)
                      for z,mass,a,b in terms) and sum(z*mass for z,mass,a,b in terms)==m,
                      'unbalanced signed child')
                self.children[n][x] = m,cell[:2],terms
            check(len(self.children[n])==(4 if n==100 else 1),'missing signed descendants')
            disjoint([s for m,s,t in self.children[n].values()])
