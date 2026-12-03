"""Current-generation grammar port pricing on the resident chart owner."""

from .machine import MachineError
from .owner import CHART, Refusal, ResidentOwner, tagged


class TargetOwner(ResidentOwner):
    def price_port(self, parent, clade, work):
        """Price the existing Source parses through one concrete group.

        Coordinates refer to this Source's native saved node and edge labels.
        The resulting numerical price speaks only for this through-port family.
        The controller independently resolves the portable target's named cover.
        """
        maximum = (1 << 64) - 1
        if any(type(value) is not int or not 0 <= value < maximum for value in (parent, clade, work)) or not work:
            raise ValueError("port coordinates and positive finite work must fit uint64")
        marker = self._begin_operation()
        state = self.status()
        detail = {"port": {"parent": parent, "clade": clade}, "work_requested": work,
                  "quote": None, "price_kind": None, "through_total": None}
        if state["chart_state"] != "exact":
            pending = state["chart_state"] in ("pending", "paused")
            return self._receipt(marker, "port-quote", "pended" if pending else "refused",
                                 reason="current Source chart is not exact", **detail)
        slot, generation = self.source_handle
        try:
            reply = self._rpc(f"chart_port_quote({CHART},{slot},{generation},{parent},{clade},{work});")
            quote = tagged(reply, "chart_port_quote", CHART)
            if not quote or (quote.get("source_slot"), quote.get("source_generation")) != (slot, generation):
                self._unknown("native port quote did not bind the current Source")
            if (quote.get("port_parent"), quote.get("port_clade")) != (parent, clade):
                self._unknown("native port quote did not bind the requested group")
            if quote.get("bound_scope") != "current_source_through_port" or not 0 <= quote["work"] <= work:
                self._unknown("invalid native port price scope or charge")
            detail["quote"] = quote
            if not reply.ok:
                return self._receipt(marker, "port-quote", "refused", reason=quote.get("stop"), **detail)
            if reply.committed != 1 or quote.get("accepted") != 1:
                self._unknown("native port quote has no committed response")
            exact = quote.get("exact") == 1
            available = quote.get("through_available") == 1
            if exact and (not available or quote.get("outside_complete") != 1 or quote.get("inside_complete") != 1
                          or quote.get("stop") != "none"):
                self._unknown("exact native price lacks the complete inside and outside census")
            if available:
                total = quote["through_total"]
                if total < state["exact_total"]:
                    self._unknown("native through-port price is below the current Source optimum")
                detail.update(price_kind="exact" if exact else "attained_upper", through_total=total)
            return self._receipt(marker, "port-quote", "exact" if exact else "incomplete", **detail)
        except Refusal as error:
            return self._receipt(marker, "port-quote", "refused", reason=str(error), **detail)
        except (MachineError, OSError, KeyError, ValueError) as error:
            self.lost = True
            return self._receipt(marker, "port-quote", "indeterminate", reason=str(error), **detail)
