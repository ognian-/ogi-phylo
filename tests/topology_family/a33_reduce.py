"""Small integer partitions inside the intersections left by moment pricing."""
from time import process_time_ns

from a19_repack import check, records
from a19_repack_rows import terms, parse_terms, CAP, DEN
from a28_cut_branch import Memory
from a28_cut_display import Proposer, choice, prove
from a28_reprice import Results
from a30_read import aligned
from a33_tight import KEY
from u29_exchange import A28

BUDGET = 15
LOG = KEY+' node variable cut pivots price dual'
END = KEY+' nodes pivots splits closed open before after'
TIME = KEY+' cpu_ns'


class Verify:
    def __init__(self,root,data,mode):
        self.mode = mode
        self.solvers = {}
        self.memory = Memory(data/A28/'cuts/first/memory.tsv',None) if mode=='fit' else None
        self.cpu = self.nodes = self.pivots = self.strict = self.complete = 0
        path,stamp = root/'inner-prices.tsv',root/'inner-times.tsv'
        self.receipt = Results(root/'d10-inner.tsv',END,mode!='fit')
        if mode=='fit':
            self.sheet = Results(path,LOG,False)
            self.times = Results(stamp,TIME,False)
        else:
            self.old = iter(records(path,LOG.split()))
            self.times = iter(records(stamp,TIME.split()))

    def visit(self,key,upper,q=None,bounds=None):
        start = process_time_ns()
        tag = key[0],key[-2]
        if self.mode!='ledger':
            b = q.frame.b
            ids = dict(enumerate(b.copies))
            cost = [*b.copies.values()]+[0]*(len(bounds)-len(ids))
            marks = set(q.bits.values())
        if self.mode=='fit' and tag not in self.solvers:
            self.solvers[tag] = Proposer(q,cost)
        stack = [('0',bounds)]
        nodes = pivots = splits = closed = 0
        while stack and nodes<BUDGET:
            name,box = stack.pop()
            if self.mode=='fit':
                x,work,dual = self.solvers[tag].solve(box)
                value = prove(b.base,cost,q.rows,box,dual)
                j,k = (-1,0) if value>CAP*DEN else choice(x,box,ids,self.memory,marks)
                self.sheet.add((*key,name,j,k,work,value,terms(dual)))
            else:
                r = next(self.old)
                aligned(r,KEY+' node',(*key,name))
                j,k,work,value = [int(r[i]) for i in ('variable','cut','pivots','price')]
                if self.mode!='ledger':
                    proof = prove(b.base,cost,q.rows,box,parse_terms(r['dual']))
                    check(proof==value,'wrong inner price')
            check(work>=0 and (j>=0 or (j,k)==(-1,0)),'wrong inner action')
            pivots += work
            nodes += 1
            if value>CAP*DEN:
                check(j<0,'split excluded box')
                closed += 1
            elif j<0:
                # The last box stays outstanding. No allocation is inferred.
                stack.append((name,box))
                break
            else:
                if self.mode!='ledger':
                    lo,hi = box[j]
                    check(lo<=k<hi,'illegal signed split')
                    left,right = box.copy(),box.copy()
                    left[j],right[j] = (lo,k),(k+1,hi)
                else:
                    left = right = None
                stack.extend([(name+'R',right),(name+'L',left)])
                splits += 1
        check(len(stack)==1+splits-closed,'bad inner cover')
        end = upper if stack else 0
        self.receipt.add((*key,nodes,pivots,splits,closed,len(stack),upper,end))
        if self.mode=='fit':
            self.times.add((*key,process_time_ns()-start))
        else:
            t = next(self.times)
            aligned(t,KEY,key)
            check(int(t['cpu_ns'])>0,'unpaid conditional partition')
            self.cpu += int(t['cpu_ns'])
        self.nodes += nodes
        self.pivots += pivots
        self.strict += closed
        self.complete += int(not stack)
        return end

    def finish(self):
        self.receipt.finish()
        if self.mode=='fit':
            self.sheet.finish()
            self.times.finish()
        else:
            check(next(self.old,None) is None and next(self.times,None) is None,'unread inner prices')
        return dict(inner_nodes=self.nodes,inner_pivots=self.pivots,inner_ns=self.cpu,
                    inner_strict=self.strict,inner_complete=self.complete)
