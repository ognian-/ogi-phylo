"""One-row implications among the charged projections, independent of signed parents."""
from collections import defaultdict

from a19_repack import check, records
from a19_repack_rows import parse_terms
from a28_reprice import Results

FIELDS = 'id kind donors sites body rhs real integer'


def implies(left,right,discrete):
    """Can a nonnegative vector pay left while violating right?"""
    body,h = left
    other,k = right
    v = dict(other)
    if any(i not in v for i,c in body):
        return False
    if not discrete:
        return all(v[i]*h>=c*k for i,c in body)
    # Large enough on the left using strictly less than k on the right.
    best = [0]
    for budget in range(1,k):
        best.append(max([0]+[c+best[budget-v[i]] for i,c in body if v[i]<=budget]))
    return best[-1]<h


def run(root,checking):
    pool = defaultdict(list)
    for r in records(root/'d10-colour-rows.tsv'):
        tag = r['kind'],r['sites'],r['body'],r['rhs']
        pool[tag].append((r['rank'],r['wave']))
    for r in records(root/'grown.tsv'):
        sites = ','.join(map(str,parse_terms(r['row'])))
        pool['growth',sites,r['row'],r['bound']].append((r['rank'],r['wave']))
    rows = [(tuple(parse_terms(body).items()),int(h)) for kind,sites,body,h in pool]
    def sources(discrete):
        def strong(i,j):
            return implies(rows[i],rows[j],discrete)
        keep = [i for i in range(len(rows)) if not any(strong(j,i) and
                (j<i or not strong(i,j)) for j in range(len(rows)) if i!=j)]
        out = {}
        for j in range(len(rows)):
            if j in keep:
                out[j] = 0
            else:
                out[j] = min(i+1 for i in keep if strong(i,j))
        return out
    real = sources(False)
    integer = sources(True)
    dst = Results(root/'d10-transfer.tsv',FIELDS,checking)
    for j,((kind,sites,body,h),addresses) in enumerate(pool.items()):
        check(not real[j] or integer[j] or implies(rows[j],rows[real[j]-1],True),
              'lost integer implication')
        refs = ','.join(n+'/'+wave for n,wave in dict.fromkeys(addresses))
        dst.add((j+1,kind,refs,sites,body,h,real[j],integer[j]))
    dst.finish()
