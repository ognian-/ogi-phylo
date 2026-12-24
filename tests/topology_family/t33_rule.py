"""Frozen T33 panel, sampling, decision and retry priority."""
from random import Random

from a15_founder import check
from t28_live_open import words
from t32_fan import fan
from t19_replan import literal_tree

START = 57101
FRESH = [('fresh' if g<8 else 'reserve',g,l) for g in range(10) for l in (0,1)]
FIXED = [('fixed',g,l) for g,l in ((3,0),(3,1),(5,1))]
SCOPES = FRESH+FIXED
METHODS = ('first','release','neutral','screen','fullscan','two','three','four','earliest')
RETRIES = dict(first=1,two=2,three=3,four=4,earliest=4)
LIMITS = dict(primary=(6000000,4000000,64000000),previous=(4000000,3000000,64000000),
              half=(3000000,2000000,32000000),tight=(2000000,1500000,16000000),
              unlimited=None,first=None,screen=None,four=None)


def name(scope):
    return '-'.join(map(str,scope))


def plan(scope,pair):
    check(len(pair) in (1,2),'wrong offer count')
    flip = Random('T33/order/'+name(scope)).randrange(2)
    for i in range(4):
        index = (i%2 ^ i//2 ^ flip) if len(pair)==2 else 0
        yield name(scope)+'-'+str(i),index,pair[index]


def rank(trial,stage,n,ordinal=0):
    # The third grant aligns the random stream, including on identical menus.
    return Random(f'T33/{trial}/{stage}/{ordinal}').randrange(n)


def decide(e,menu,held,draws):
    check(len(draws)==4,'four choices required')
    diffs,bill = fan(e,[(tree,menu) for tree,_,_ in draws])
    releases = [len(literal_tree(tree)&held) for tree,_,_ in draws]
    leaders = [i for i in range(4) if diffs[i]==max(diffs)]
    winner = max(leaders,key=lambda i:releases[i])
    test = 3*words(e)*len(held)
    tie = (test*len(leaders)+len(leaders)-1) if len(leaders)>1 else 0
    return dict(lead=len(leaders),first=1,release=1+releases.index(max(releases)),
                neutral=1+leaders[0],screen=1+winner,fullscan=1+winner,
                predicted=','.join(map(str,releases)),relative=','.join(map(str,diffs)),
                draws=sum(fee for _,_,fee in draws),test=test,tie=tie,
                scan=bill['ordered_bill'],outside=bill['outside'],
                signatures=bill['ordered_terms'],priced=bill['ordered_priced'])


def priority(row,method):
    return (-int(row['price']),int(row['count']),0 if method=='earliest' else int(row['room']))
