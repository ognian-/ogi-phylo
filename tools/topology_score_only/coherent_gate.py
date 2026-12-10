"""Check surviving joins against a complete coherent outside bank."""

from pruning import _attachment, _attachment_base


class CoherentCell:
    """Prepare one complete bank only after the relaxed gate lets a pair through."""

    def __init__(self, gate, region, subset):
        self.gate = gate
        self.region = region
        self.subset = subset
        self.rows = None
        self.fetched = False

    def accepts(self, left, right, inside_cost):
        if not self.fetched:
            self.rows = self.region.message(self.subset)
            self.fetched = True
        return self.gate.accepts(left, right, inside_cost, self.rows)


class CoherentGate:
    def __init__(self, all_sites, cutoff, probe_cap=None):
        if probe_cap is not None and probe_cap < 0:
            raise ValueError('negative coherent row probe cap')
        self.all_sites = all_sites
        self.cutoff = cutoff
        self.probe_cap = probe_cap
        self.queries = 0
        self.rejected = 0
        self.matched = 0
        self.probes = 0
        self.scalar_stops = 0
        self.unavailable = 0
        self.capped = 0

    def accepts(self, left, right, inside_cost, ordered_rows):
        """Keep a join if a coherent row reaches the inclusive cutoff.

        The inside cost is the sum of child costs before joining. Banks are
        complete sequences of (base, four_bitplanes) in nondecreasing base
        order. Pass None for an incomplete or unavailable bank. The gate
        also keeps a pair when it cannot finish checking the bank under the
        separate probe cap.
        """
        self.queries += 1
        if ordered_rows is None:
            self.unavailable += 1
            return True
        remaining = self.cutoff - inside_cost
        base = None
        for cost, masks in ordered_rows:
            if cost > remaining:
                self.scalar_stops += 1
                break
            if self.probe_cap is not None and self.probes >= self.probe_cap:
                self.capped += 1
                return True
            self.probes += 1
            if base is None:
                base = _attachment_base(left, right)
            if _attachment(self.all_sites, base, masks) <= remaining - cost:
                self.matched += 1
                return True
        self.rejected += 1
        return False

    def metrics(self):
        return dict(coherent_pair_queries=self.queries, coherent_pair_rejected=self.rejected,
                    coherent_pair_matched=self.matched, coherent_row_probes=self.probes,
                    coherent_scalar_stops=self.scalar_stops, coherent_unavailable_fallback=self.unavailable,
                    coherent_cap_fallback=self.capped, coherent_probe_cap=self.probe_cap)
