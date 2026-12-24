"""State identity shared by local proposals and native donor proposals.

Names are scoped to a problem. Menu support, acquired rights and unsettled
work are distinct from the version of the producer that issued them.
"""
from dataclasses import dataclass
from hashlib import sha256
import json

from optimal import check


def key(*parts):
    return sha256(json.dumps(parts, separators=(",", ":"), ensure_ascii=True).encode()).hexdigest()


@dataclass(frozen=True)
class Account:
    scope: str
    grammar: str
    paid: str
    pending: str

    def address(self):
        return key("U30/1", self.scope, self.grammar, self.paid, self.pending)

    def accept(self, parent, charge, ceiling):
        check(parent == self.address(), "stale proposal")
        check(0 <= charge <= ceiling, "unfunded proposal")
