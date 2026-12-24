"""Each purchase evolves on its own first and second sampled winners."""
from unittest.mock import patch
from a15_founder import check
from t31_forecast import sample
from t31_live_open import before, FILES
import t30_live_run as previous


class Run(previous.Run):
    def __init__(self,root,live,g,lane,audit):
        with patch.object(previous,'FILES',FILES), patch.object(previous,'before',before):
            super().__init__(root,live,g,lane,audit)

    def draw(self,state,step):
        if step == 1:
            if state is self.original:
                self.stream = 'wait'
            else:
                origin, = (r['origin'] for r in self.offers if int(r['replicate'])==self.rep
                           and int(r['mask'],16)==state.held)
                self.stream = origin
        check(self.stream in ('wait','low','high'), 'foreign sample stream')
        t,j,fee = sample(self.e,self.group,self.lane,self.rep,step,self.menu(state),
                         (state.score,state.count),self.stream)
        self.proposals.append([self.remember(t),j,state.count,state.score,fee])
        return t,j,fee
