"""Exploratory arithmetic disjunctions after the fixed LP-policy study."""
from collections import Counter
from a19_repack import check, parse, records, table, Proof, Screen
from a20_allpairs import key
from a23_overlay import read_polynomials
from a23_signed import volume
from a24_search import rank, PANEL
from a24_portfolio import restrict_to


def gate(root,pool,prices,state,screen):
    common = read_polynomials(root/'common.tsv')
    decisions = list(records(root/'gate.tsv'))
    check([key(r) for r in decisions]==list(common),'wrong trim cohort')
    for r in decisions:
        k = key(r)
        a,b = pool[k][0][:2]
        batch = parse(r['core'])
        check(screen.close(a,b|batch,True)[1] in ('cross','debit'),'unlicensed trimmed demand')
        if int(r['trimmed'])<prices[k]:
            cover = restrict_to(pool[k][0],common[k],batch)
            m = volume(cover)
            check(m==int(r['trimmed']),'wrong trimmed volume')
            prices[k] = m
            if m:
                state[k] = cover
            else:
                state.pop(k,None)


def sweep(root,data,pool,prices,state):
    proof = Proof(data)
    screen = Screen(proof,47)
    gate(root,pool,prices,state,screen)
    yield 'trimmed'
    counts = {}
    for i,(k,r) in enumerate(zip(rank(pool)[PANEL:],records(root/'pressure.tsv'),strict=True),1):
        v = pool[k][0]
        before = prices[k]
        core = parse(r['required_any'])
        check(k==key(r) and len(core)==int(r['size']),'incorrect pressure domain')
        if int(r['proved']):
            check(screen.close(v[0],v[1]|core,True)[1] in ('cross','debit'),'unlicensed pressure cover')
            if before:
                current = state.get(k,{v[:2]:1})
                # An already displayed clade satisfies the demand.
                if not core & v[0]:
                    cover = restrict_to(v,current,core)
                    m = volume(cover)
                    check(m<=before,'pressure cover larger than input')
                    if m<before:
                        prices[k]=m
                        if m:
                            state[k]=cover
                        else:
                            state.pop(k,None)
        size = len(core) if int(r['proved']) else -1
        counts.setdefault(size,Counter()).update(dict(domains=1,screens=int(r['screens']),
                    reduced=int(prices[k]<before),before=before,after=prices[k]))
        if i%250==0:
            print('screen',i,flush=True)
    table(root/'d10-pressure.tsv','size domains screens reduced before after',
          ((n,c['domains'],c['screens'],c['reduced'],c['before'],c['after']) for n,c in sorted(counts.items())))
    yield 'pressure'
