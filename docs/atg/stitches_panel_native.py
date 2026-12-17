"""Use the prior audited purchase routine with the release that added final proofs."""

from stitches_panel_plan import install
from turns_panel_native import Cashier as PriorCashier


class Cashier(PriorCashier):
    def __init__(self, d, spec, offers, cpu, check, subdir):
        super().__init__(d, spec, offers, cpu, check, subdir)
        self.loc.path = install(d)
