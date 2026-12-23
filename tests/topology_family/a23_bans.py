"""Optional research acceleration of signed-clade counting, with portable controls."""
import ctypes as ct
from functools import lru_cache
from itertools import combinations
from math import prod
from os import environ
from random import Random

from a19_binary import independent
from a19_repack import check, count, crosses
from independent import hierarchy
from joint import allowed, resolutions

LIB = environ.get("A23_BANS")
if LIB:
    library = ct.CDLL(LIB)
    local = library.a23_bans
    fast = getattr(library, "a25_bans", None)
    if fast:
        fast.argtypes = [ct.c_uint, ct.c_uint, ct.c_char_p, ct.c_int, ct.c_char_p, ct.c_uint]
        fast.restype = ct.c_int
    local.argtypes = [ct.c_uint, ct.c_uint, ct.POINTER(ct.c_uint16), ct.c_char_p,
                      ct.c_int, ct.c_char_p, ct.c_uint]
    local.restype = ct.c_int


@lru_cache(maxsize=16384)
def native(n, bans, fixed):
    if not bans:
        return resolutions(n)
    if not LIB or len(bans) > 128:
        return allowed(n, bans)
    xs = sorted(bans,key=lambda x:(x.bit_count(),x))
    m = len(xs)
    if fast and n <= 320 and all(x.bit_length() <= 320 for x in xs):
        raw = b"".join(x.to_bytes(40,"little") for x in xs)
        output = ct.create_string_buffer(2048)
        check(fast(n, m, raw, fixed, output, len(output)) == 0, "native forbidden mask polynomial")
        return int(output.value)
    widths = (ct.c_uint16*m)(*(x.bit_count() for x in xs))
    arcs = bytes(2 if x!=y and x&y==y else int(bool(x&y)) for x in xs for y in xs)
    output = ct.create_string_buffer(2048)
    check(local(n, m, widths, arcs, fixed, output, len(output)) == 0, "native forbidden polynomial")
    return int(output.value)


def both(n, need, ban):
    if not LIB:
        m = count(n,need,ban)
        check(independent(n,need,ban) == m,"disputed term")
        return m
    if need & ban or any(crosses(x,y) for x,y in combinations(need,2)):
        return 0
    full = (1<<n)-1
    check(all(0 < x < full and x.bit_count()>1 for x in need|ban), "invalid clade")
    levels = hierarchy(n,sorted(need|{full}))
    avoid = {m:set() for m in levels}
    for x in ban:
        parent = min(m for m in levels if m&x == x)
        parts = [y for y in levels[parent] if y&x]
        if sum(parts) == x:
            avoid[parent].add(sum(y&-y for y in parts))
    result = 1
    for m,children in levels.items():
        size = len(children)
        masks = frozenset(avoid[m])
        a = native(size,masks,1)
        b = native(size,masks,0)
        check(a==b,"disputed local coefficient")
        result *= a
    return result


if __name__ == "__main__":
    rng = Random(231)
    for i in range(512):
        n = 4+i%8
        pool = [x for x in range(1,(1<<n)-1) if x.bit_count()>=2]
        bans = frozenset(rng.sample(pool,rng.randrange(1,min(30,len(pool))+1)))
        need = frozenset(rng.sample(pool,i%4))
        check(both(n,need,bans) == independent(n,need,bans) == count(n,need,bans),"hierarchy control")
        check(native(n,bans,0) == native(n,bans,1) == allowed(n,bans), "local control")
    print("verified 512 signed hierarchies and 512 local controls")
