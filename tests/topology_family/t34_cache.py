"""Append-only additive quote cache, scoped to one lane and physical bank."""
from itertools import combinations

from a15_founder import check
from t28_live_open import Surface,words
from t29_live_open import save
from t33_bills import paths,reject
from u30_account import Account
from t33_effects import member
from t33_reuse import checked
from u30_payments import room

FILES = ('t34-cache.tsv','t34-siblings.tsv','t34-reuse.tsv')


class Quotes:
    def __init__(self,e,bank,optional):
        self.e,self.bank,self.opt = e,bank,optional
        self.explicit = {}
        self.entries = []
        self.rows = []

    def quote(self,prior,menu,paid,due,required,result):
        """One cache per history. Exact resident grammar, capacity and fixed bank."""
        slots = room(paid,due)
        width = 3*words(self.e)
        lookup = 0
        # Linear search on immutable already-canonical grammar handles.
        # Charge a full comparison even if a different rule occurs early.
        for j,(old,k,payment,answer,cost) in enumerate(self.entries,1):
            lookup += 2
            if (k,len(old))!=(slots,len(menu)):
                continue
            lookup += len(menu)*width
            if old==menu:
                paid_diff = int(payment!=prior['payment'])
                miss = 0
                break
        else:
            surface = Surface(self.e,menu,self.bank,self.opt,slots)
            mask = surface.fix()
            answer = surface.decode(mask),surface.value(mask)
            cost = surface.tariff()
            self.entries.append((menu,slots,prior['payment'],answer,cost))
            j = len(self.entries)
            miss,paid_diff = 1,0
        check(answer==(required,result),'wrong additive optimum')
        if (menu,paid) not in self.explicit:
            solver = Surface(self.e,menu-paid,self.bank,self.opt,5)
            mask = solver.fix(solver.mask(paid))
            self.explicit[menu,paid] = solver.decode(mask),solver.value(mask),solver.tariff()
        held,value,explicit = self.explicit[menu,paid]
        check(held==paid|required and result==value,'wrong paid optimum')
        # One scalar read per price, count and size plus the literal rules.
        # A miss writes one such answer and a grammar handle and room.
        read = 3+width*len(required)
        lookup += read+miss*(2+read)
        rec = {k:prior[k] for k in ('panel','group','lane','trial','state','grammar','payment','room')}
        self.rows.append(dict(**rec,entry=j,hit=1-miss,other_payment=paid_diff,explicit=explicit,
                              direct=cost,access=lookup,cached=cost*miss+lookup))
        return explicit


def summarize(out,dest,cache):
    ledger = paths(out/'live')
    rows = [checked(path,i,j) for path in ledger.values() for i,j in combinations(range(1,5),2)]
    check(len(rows)==624 and len(cache)==520,'missing siblings or quotes')
    summaries = []
    for cohort in ('new','fresh','reserve','repeat'):
        frame = [v for v in rows if member(v,cohort)]
        same = [v for v in frame if v['grammar']]
        matched = [v for v in same if not v['room_diff']]
        unpaid = [v for v in matched if v['paid_diff']]
        aligned = [v for v in frame if v['aligned'] and v['held_diff']]
        # The additive answer can be identical. Hold scope, pending and
        # grammar fixed and substitute the actual other payment.
        for pair in unpaid:
            path = ledger[pair['trial']]
            x,y = (path['grant2',pair[k]] for k in ('left','right'))
            a = Account(x['state'],x['grammar'],x['payment'],'purchase')
            b = Account(x['state'],y['grammar'],y['payment'],'purchase')
            reject(b,a.address(),0,0)
            reject(a,b.address(),0,0)
        measured = [v for v in cache if member(v,cohort)]
        def total(data,k):
            return sum(v[k] for v in data)
        summaries.append(dict(panel=cohort,pairs=len(frame),equal=total(frame,'price_count'),
            equal_grammar=len(same),different_paid=total(same,'paid_diff'),
            different_room=total(same,'room_diff'),different_buy=total(same,'offer_diff'),
            changed_value=total(same,'value_diff'),changed_price=total(same,'price_diff'),
            same_grammar_room=len(matched),different_id=len(unpaid),swaps_rejected=2*len(unpaid),
            different_fee=total(unpaid,'quote_fee_diff'),
            after_paid_diff=total(unpaid,'third_paid_diff'),after_room_diff=total(unpaid,'third_room_diff'),
            aligned_different_id=len(aligned),aligned_after_room_diff=total(aligned,'third_room_diff'),
            quotes=len(measured),**{k:total(measured,k) for k in
                ('hit','other_payment','explicit','direct','access','cached')}))
    for f,data in zip(FILES,(cache,rows,summaries),strict=True):
        save(dest/f,data)
