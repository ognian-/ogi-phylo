"""Attain both exposed cost profiles on the same d6 credit hierarchy."""
from random import Random
from a25_marked_prices import Panel,bits,check,covers,parser,resolve,table


def refine(parts,p,q,bans,rng):
    # At ties allow any orientation. Avoid new grants and forbidden cuts.
    # This is proposal logic only. Literal Fitch scoring checks the result.
    state = {1<<i:(x,y) for i,(x,y) in enumerate(zip(p[:-1],q[:-1],strict=True))}
    tree = set()
    for side,ports in parts.items():
        local = list(ports)
        while len(local)>1:
            rng.shuffle(local)
            rank = -1
            for j,u in enumerate(local):
                a,b = state[u]
                for v in local[:j]:
                    if u|v in bans: continue
                    c,d = state[v]
                    score = 2*bool(a&c)+bool(b&d)
                    if score>rank:
                        rank = score
                        i,k = u,v
                        best = (a&c or a|c,b&d or b|d)
                    if rank==3:break
                if rank==3: break
            if rank<0:return None
            local.remove(i)
            local.remove(k)
            local.append(i|k)
            tree.add(i|k)
            state[i|k] = best
        check(local==[side],'bad resolution')
    return tree


def evaluate(n,columns,tree,bans,edges,parts,credits):
    check(not tree & bans and parts.keys()<=tree and len(tree)==n-1,'illegal witness')
    earned = 0
    values = {1<<i:tuple(x[i] for x in columns) for i in range(n)}
    score = [0]*len(columns)
    for t in sorted(tree):
        earned |= edges.get(t,0)
        a,b = [x for x in values if x&t==x]
        left,right = values.pop(a),values.pop(b)
        check(a|b==t and not a&b,'malformed clade')
        for i,(x,y) in enumerate(zip(left,right,strict=True)):
            score[i] += int(not x&y)
        values[t] = tuple(x&y or x|y for x,y in zip(left,right,strict=True))
    check(earned==credits and list(values)==[(1<<n)-1],'different credit set')
    root, = values.values()
    return tuple(s+int(not x&p[-1]) for x,s,p in zip(root,score,columns,strict=True))


def example(panel,out,ref):
    n,k,forces,edges,offers,q,ids,bans = panel.menu(ref)
    rng = Random(ref[0]*100+ref[1])
    for chosen,slack in covers(out,ref)[1]:
        parts,mass,earned,twice,over,clashes = resolve(n,forces,edges,chosen)
        avoid = bans | {s for s,g in edges.items() if g&~earned}
        for e in clashes[:25]:
            a,b = (x.bit_length()-1 for x in bits(e))
            base = [2+sum(bool(v>>i&1) for v in over) for i in (a,b)]
            found = []
            for j,(u,v) in enumerate(((a,b),(b,a))):
                for _ in range(10):
                    tree = refine(parts,q[u],q[v],avoid,rng)
                    if not tree:continue
                    score = evaluate(n,(q[a],q[b]),tree,bans,edges,parts,earned)
                    if score==(base[0]+j,base[1]+1-j):
                        found.append((*ref,hex(chosen),hex(earned),ids[a],ids[b],*base,*score,
                                      ','.join(format(t,'x') for t in sorted(tree))))
                        break
                else:break
            if len(found)==2:return found
    raise ValueError(f'no joint face witness at {ref}')


def run(panel,out):
    rows = []
    for r in ((3,2),(3,4),(34,2),(34,4)):
        examples = example(panel,out,r)
        print(examples[0][:-1],flush=True)
        rows.extend(examples)
    table(out/'d6-physical.tsv','box class cuts grants i j minimum_i minimum_j score_i score_j clades',rows)


if __name__=='__main__':
    a = parser().parse_args()
    run(Panel(a.data),a.out)
