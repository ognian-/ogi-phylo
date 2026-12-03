"""One resident Larch3 Source and chart with serial additive adoption."""

from pathlib import Path
from time import monotonic, monotonic_ns

from .machine import MachineError
from .worker import fields, pin, quote, validate_pin, write


SAMPLERS = {
    "minimum": ("sample_min_many", "sample_min_job"),
    "all": ("sample_batch", "sample_job"),
    "rf-min": ("sample_rf_min_many", "sample_rf_min_job"),
    "rf-max": ("sample_rf_max_many", "sample_rf_max_job"),
}
CHART = "shared_chart"
CHECKPOINT = "shared_checkpoint"


class Refusal(Exception):
    """A known non-adoption with the previous native owner still live."""


def tagged(response, command, name):
    prefix = f"{command} {name} "
    relevant = [fields(line) for line in response.output.splitlines() if line.startswith(prefix)]
    if len(relevant) > 1:
        raise MachineError(f"ambiguous native {command} receipt for {name}")
    return relevant[0] if relevant else {}


def handle(value):
    first, second = value.split(":")
    return int(first), int(second)


def score_record(score):
    total, ua = score["TOTAL"], score["actual_UA"]
    if type(total) is not int or type(ua) is not int or not 0 <= ua <= total:
        raise ValueError("expected exact nonnegative TOTAL and actual UA")
    return {"TOTAL": total, "actual_UA": ua}


class ResidentOwner:
    """Use a dedicated idle machine session from one controller thread.

    Only the active Source and its chart survive a successful transaction.
    Verified offers are independently owned TREEs, compatible observations and
    exact scores supplied by the controller's trusted native producer. A distinct
    initial witness supplies a Source bound only with a matching membership receipt.
    An ordinary merger snapshot may omit a nonempty reference ID. Native then
    refuses the extension and this owner preserves the old binding and ID.
    """

    def __init__(self, session, directory, *, max_source_nodes=120_000,
                 max_source_edges=240_000, max_batch=3, max_snapshot_bytes=512 << 20,
                 timeout=60.0, deadline=None):
        caps = (max_source_nodes, max_source_edges, max_snapshot_bytes)
        if not all(type(v) is int and 0 < v < (1 << 64) - 1 for v in caps):
            raise ValueError("Source limits must be finite positive integers")
        if type(max_batch) is not int or not 1 <= max_batch <= 4 or not 0 < timeout < 86400:
            raise ValueError("expected a bounded batch size and machine timeout")
        self.session = session
        self.directory = Path(directory).resolve()
        self.directory.mkdir(parents=True, exist_ok=True)
        self.max_source_nodes, self.max_source_edges, self.max_snapshot_bytes = caps
        self.max_batch, self.timeout, self.deadline = max_batch, timeout, deadline
        self.generation = 0
        self.source = None
        self.source_name = None
        self.source_handle = None
        self.source_shape = None
        self.checked_upper = None
        self.initial_incumbent = None
        self.chart = {}
        self.last_exact = None
        self.admitted = set()
        self.closed = False
        self.lost = False
        self.finish_spent = False
        self.finish_pending = None
        self.finish_result = None
        self.checkpoint_pending = None
        self.checkpoint_result = None
        self.serial = 0
        self.receipts = []

    def _rpc(self, command, *, cleanup=False):
        if self.lost or self.closed:
            raise Refusal("resident owner is unavailable")
        timeout = self.timeout
        if cleanup:
            timeout = min(timeout, 2.0)
        elif self.deadline is not None:
            timeout = min(timeout, self.deadline - monotonic())
            if timeout <= 0:
                raise Refusal("owner deadline reached before request")
        try:
            reply = self.session.request((command,), timeout=timeout)
        except (MachineError, OSError) as error:
            self.lost = True
            if getattr(error, "receipt", None) is not None:
                self.receipts.append(pin(error.receipt))
            raise
        self.receipts.append(pin(reply.receipt))
        if reply.fatal or reply.quit:
            self.lost = True
            raise MachineError("resident operation ended the machine session")
        return reply

    def _issue(self, command, *, cleanup=False):
        result = self._rpc(command, cleanup=cleanup)
        if not result.ok or result.committed != 1:
            raise Refusal(f"native refusal ({result.phase}, code {result.code}): {command.split('(')[0]}")
        return result

    def _unknown(self, reason):
        self.lost = True
        raise MachineError(reason)

    def _chart(self, reply, label, name=CHART, *, source_handle=None):
        info = tagged(reply, label, name)
        expected = self.source_handle if source_handle is None else source_handle
        if not info or (info.get("source_slot"), info.get("source_generation")) != expected:
            self._unknown(f"{label} lost its exact Source binding")
        return info

    def _shape(self, name):
        record = tagged(self._issue(f"stats({name});"), "stats", name)
        if not record or not all(type(record.get(k)) is int and record[k] > 0 for k in ("nodes", "edges")):
            self._unknown("native Source dimensions unavailable")
        return record

    def _limit_shape(self, shape):
        if shape["nodes"] > self.max_source_nodes or shape["edges"] > self.max_source_edges:
            raise Refusal("prospective Source exceeds its node or production limit")

    def _begin_operation(self):
        self.serial += 1
        return self.serial, len(self.receipts), monotonic_ns()

    def _receipt(self, marker, operation, status, **detail):
        seq, begin, start_ns = marker
        output = self.directory / f"{seq:06d}-{operation}.json"
        result = self.status() | {"status": status, "operation": operation, "detail": detail,
                                  "receipts": self.receipts[begin:], "start_monotonic_ns": start_ns,
                                  "end_monotonic_ns": monotonic_ns(), **detail}
        write(output, result)
        result["receipt"] = pin(output)
        return result

    def _chart_state(self):
        if self.lost:
            return "indeterminate"
        if self.closed:
            return "closed"
        if not self.chart:
            return "uninitialized"
        if self.chart.get("cancelled"):
            return "cancelled"
        if self.chart.get("stop") in ("invalid", "unsupported"):
            return self.chart["stop"]
        if all(self.chart.get(key) == 1 for key in ("initialized", "completed", "exact", "terminal")):
            return "exact"
        if self.chart.get("terminal"):
            return "capped"
        if self.chart.get("paused") or self.chart.get("quota_reached"):
            return "paused"
        return "pending"

    def status(self):
        chart_state = self._chart_state()
        trusted = not self.lost
        lower = self.chart.get("family_lower_bound") if (trusted and self.chart.get("family_lower_bound_available")
                 and not self.chart.get("extension_pending")) else None
        upper = self.chart.get("native_upper_bound") if trusted and self.chart.get("native_upper_bound_available") else None
        exact = lower if chart_state == "exact" and upper == lower else None
        checked = self.checked_upper
        if checked is not None:
            checked = checked | {"current_source": self.source if trusted else None}
        return {"status": chart_state, "chart_state": chart_state, "generation": self.generation,
                "source": self.source, "native_source": list(self.source_handle) if self.source_handle else None,
                "source_shape": self.source_shape, "chart": self.chart if trusted else None,
                "native_lower_bound": lower, "native_upper_bound": upper, "exact_total": exact,
                "historical_exact": self.last_exact, "checked_upper_bound": checked,
                "initial_incumbent": self.initial_incumbent,
                "witness": checked["witness"] if checked else None, "score": checked["score"] if checked else None,
                "finish_spent": self.finish_spent, "resident_healthy": trusted and not self.closed}

    def _observe_current(self, info):
        self.chart = info
        status = self.status()
        if status["chart_state"] == "exact":
            total = status["exact_total"]
            if total is None or (self.checked_upper and total > self.checked_upper["score"]["TOTAL"]):
                self._unknown("completed native optimum contradicts its verified feasible bound")
            self.last_exact = {"source": self.source, "generation": self.generation, "TOTAL": total}

    def _promote_bound(self, witness, score, basis):
        if self.checked_upper is None or score["TOTAL"] < self.checked_upper["score"]["TOTAL"]:
            self.checked_upper = {"witness": witness, "score": score, "basis": basis,
                                  "checked_at_generation": self.generation, "source": self.source}

    def open(self, source, *, witness=None, score=None, membership=None):
        if self.source is not None or self.closed or self.lost:
            raise ValueError("resident owner may only be opened once")
        if (witness is None) != (score is None):
            raise ValueError("initial checked witness and score must be provided together")
        source_path = validate_pin(source)
        if witness is not None:
            validate_pin(witness)
            score = score_record(score)
            self.initial_incumbent = {"witness": witness, "score": score}
        if membership is not None and (witness is None or membership.get("contained") is not True or
                membership.get("source_sha256") != source["sha256"] or
                membership.get("witness_sha256") != witness["sha256"]):
            raise ValueError("initial membership proof must bind this exact Source and TREE")
        marker = self._begin_operation()
        name = "shared_source0"
        try:
            if source["bytes"] > self.max_snapshot_bytes:
                raise Refusal("initial Source exceeds serialized limit")
            loaded = tagged(self._issue(f"load({name},{quote(source_path)});"), "loaded", name)
            native_source = handle(loaded["handle"])
            shape = self._shape(name)
            self._limit_shape(shape)
            info = self._chart(self._issue(f"chart_begin({CHART},{name});"), "chart_begin",
                               source_handle=native_source)
            if not info.get("begun"):
                self._unknown("native chart begin did not open its owner")
            self.source, self.source_name, self.source_handle, self.source_shape = source, name, native_source, shape
            if witness is not None and (witness["sha256"] == source["sha256"] or membership is not None):
                self._promote_bound(witness, score, "checked_initial_source_member")
            self._observe_current(info)
            return self._receipt(marker, "open", "opened", initial_membership=membership)
        except Refusal as error:
            if "loaded" in locals() and not self.lost:
                self._release(f"drop({name});")
            return self._receipt(marker, "open", "refused", reason=str(error))
        except (MachineError, OSError, KeyError, ValueError) as error:
            self.lost = True
            return self._receipt(marker, "open", "indeterminate", reason=str(error))

    def _release(self, command):
        try:
            self._issue(command, cleanup=True)
        except (Refusal, MachineError, OSError):
            self.lost = True

    def _current_chart_status(self):
        note = self._issue(f"chart_status({CHART});", cleanup=True)
        return self._chart(note, "chart_status")

    def offer(self, offers):
        """Serially stage and adopt a single checked literal batch, or refuse it."""
        if isinstance(offers, dict):
            offers = (offers,)
        offers = tuple(offers)
        marker = self._begin_operation()
        if not 1 <= len(offers) <= self.max_batch:
            return self._receipt(marker, "offer", "refused", accepted=False, reason="batch exceeds offer limit")
        if self.finish_spent:
            return self._receipt(marker, "offer", "refused", accepted=False, reason="terminal finish already spent")
        before = self.status()
        if before["chart_state"] != "exact":
            pending = before["chart_state"] in ("pending", "paused")
            return self._receipt(marker, "offer", "pended" if pending else "refused", accepted=False,
                                 reason="admission requires completed retained chart for current Source", offers=offers)
        selected = []
        hashes = self.admitted | {self.source["sha256"]}
        try:
            for item in offers:
                if item.get("verified") is not True:
                    raise Refusal("offer lacks verified owned TREE authority")
                witness = item["witness"]
                validate_pin(witness)
                score = score_record(item["score"])
                if witness["sha256"] not in hashes:
                    hashes.add(witness["sha256"])
                    selected.append({**item, "score": score})
        except (Refusal, ValueError, OSError, KeyError) as error:
            return self._receipt(marker, "offer", "refused", accepted=False, reason=str(error), offers=offers)
        if not selected:
            return self._receipt(marker, "offer", "unchanged", accepted=False, reason="previously known input bytes",
                                 offers=offers)

        old_source = self.source
        old_name = self.source_name
        child = "shared_source" + str((self.generation + 1) % 2)
        staged = self.directory / f"source-{marker[0]:06d}.pb"
        builder, donor_name = "shared_stage", "shared_donor"
        builder_live = donor_live = child_live = accepted = wrote_stage = False
        extension, additions, proposed = {}, [], None
        reason, status = None, "refused"
        try:
            self._issue(f"merger_begin({builder},{old_name});")
            builder_live = True
            for item in selected:
                witness_path = validate_pin(item["witness"])
                self._issue(f"load({donor_name},{quote(witness_path)});")
                donor_live = True
                report = tagged(self._issue(f"merger_add({builder},{donor_name});"), "merger_add", builder)
                if not report.get("added"):
                    raise Refusal("native merger did not ingest the offered TREE")
                additions.append(report)
                self._issue(f"drop({donor_name});")
                donor_live = False
            published = tagged(self._issue(f"merger_publish({child},{builder});"), "merger_publish", child)
            if not published.get("published") or not published.get("validated"):
                raise Refusal("native staged merger did not publish a validated Source")
            child_live = True
            new_handle = handle(published["result"])
            self._issue(f"merger_retire({builder});")
            builder_live = False
            proposed = self._shape(child)
            self._limit_shape(proposed)
            if staged.exists():
                raise Refusal("prospective output path already exists")
            wrote_stage = True
            self._issue(f"save({child},{quote(staged)});")
            child_pin = pin(staged)
            if child_pin["bytes"] > self.max_snapshot_bytes:
                raise Refusal("prospective Source exceeds serialized limit")
            if child_pin["sha256"] == old_source["sha256"]:
                status = "unchanged"
                raise Refusal("canonical union introduces no new Source bytes")
            reply = self._rpc(f"chart_extend({CHART},{child});")
            extension = tagged(reply, "chart_extend", CHART)
            if not reply.ok or not extension.get("extended"):
                current = self._current_chart_status()
                self._observe_current(current)
                if (self.status()["chart_state"] != "exact" or
                        self.status()["exact_total"] != before["exact_total"]):
                    self._unknown("extension refusal did not preserve the current exact certificate")
                raise Refusal("native chart refused additive binding")
            previous = (extension.get("previous_source_slot"), extension.get("previous_source_generation"))
            proposed_handle = (extension.get("proposed_source_slot"), extension.get("proposed_source_generation"))
            actual = (extension.get("source_slot"), extension.get("source_generation"))
            if (reply.committed != 1 or previous != self.source_handle or proposed_handle != new_handle or actual != new_handle or
                    extension.get("update_route") != "incremental"):
                self._unknown("ambiguous native additive adoption")
            self.generation += 1
            self.source, self.source_name, self.source_handle, self.source_shape = child_pin, child, new_handle, proposed
            accepted = True
            child_live = False
            if self.checkpoint_pending is not None:
                self._release(f"drop({CHECKPOINT});")
                self.checkpoint_pending = None
            self.checkpoint_result = None
            for item in selected:
                self.admitted.add(item["witness"]["sha256"])
                self._promote_bound(item["witness"], item["score"], "verified_admitted_tree")
            self._observe_current(extension)
            self._release(f"drop({old_name});")
            status = "admitted"
        except Refusal as error:
            reason = str(error)
        except (MachineError, OSError, KeyError, ValueError) as error:
            self.lost = True
            reason = str(error)
        finally:
            for live, command in ((donor_live, f"drop({donor_name});"),
                                  (builder_live, f"merger_retire({builder});"),
                                  (child_live, f"drop({child});")):
                if live and not self.lost:
                    self._release(command)
            if wrote_stage and not accepted and not self.lost and staged.is_file():
                staged.unlink()
        if self.lost:
            status = "indeterminate"
        return self._receipt(marker, "offer", status, accepted=accepted, reason=reason, offers=offers,
                             selected=selected, previous_source=old_source, staged_shape=proposed,
                             extension=extension, native_additions=additions,
                             staged_file=pin(staged) if wrote_stage and staged.is_file() else None)

    def advance(self, events):
        if type(events) is not int or not 0 < events < (1 << 64) - 1:
            raise ValueError("positive finite retained chart advance quota required")
        marker = self._begin_operation()
        if self._chart_state() not in ("pending", "paused"):
            return self._receipt(marker, "advance", self._chart_state(), events=events)
        try:
            reply = self._rpc(f"chart_advance({CHART},{events});")
            info = tagged(reply, "chart_advance", CHART)
            if not info:
                info = self._current_chart_status()
            elif (info.get("source_slot"), info.get("source_generation")) != self.source_handle:
                self._unknown("chart advance does not belong to current Source")
            self._observe_current(info)
            return self._receipt(marker, "advance", self._chart_state(), events=events)
        except Refusal as error:
            return self._receipt(marker, "advance", "refused", reason=str(error), events=events)
        except (MachineError, OSError, KeyError, ValueError) as error:
            self.lost = True
            return self._receipt(marker, "advance", "indeterminate", reason=str(error), events=events)

    def sample(self, seed, *, domain="minimum", count=1, reference=None, start=0, exact=False,
               expected_signature=None):
        if domain not in SAMPLERS or not 1 <= count <= 4 or (exact and count != 1):
            raise ValueError("unsupported resident sampling request")
        if any(type(i) is not int or not 0 <= i < (1 << 64) for i in (seed, start)) or start + count > (1 << 64):
            raise ValueError("sample IDs and seed must fit uint64")
        marker = self._begin_operation()
        if self.source is None or self.lost or self.closed:
            return self._receipt(marker, "sample", "refused", reason="no live Source", samples=[])
        sampler, label = SAMPLERS[domain]
        ref_name, prefix, assigned = "shared_reference", "shared_draw", "shared_assigned"
        live, samples, reason, status = [], [], None, "refused"
        try:
            ref_arg = ""
            if domain.startswith("rf-"):
                if reference is None:
                    raise Refusal("RF sample needs a pinned reference TREE")
                self._issue(f"load({ref_name},{quote(validate_pin(reference))});")
                live.append(ref_name)
                ref_arg = ref_name + ","
            response = self._issue(f"{sampler}({prefix},{self.source_name},{ref_arg}{seed},{start},{count});")
            live.extend(f"{prefix}_{i}" for i in range(count))
            summary = tagged(response, sampler, prefix)
            if not summary or handle(summary["source"]) != self.source_handle or summary["published"] != count:
                self._unknown("resident sample has no current Source binding")
            rf_rows = [fields(line) for line in response.output.splitlines()
                       if line.startswith(f"sample_rf_score {prefix} ")]
            rf = {item["input"]: item for item in rf_rows}
            if ref_arg and (len(rf_rows) != count or len(rf) != count):
                self._unknown("resident RF draw lacks verified objective rows")
            for i in range(count):
                name = f"{prefix}_{i}"
                info = tagged(response, label, name)
                if info.get("status") != 2 or info["id"] != start + i or not info["validation_leaves"]:
                    self._unknown("resident draw lacks a coherent sample receipt")
                if expected_signature is not None and info["selection_signature"] != expected_signature:
                    raise Refusal("candidate does not match the screened Source selection signature")
                if ref_arg and rf[i]["selected_rf_sum"] != rf[i]["verified_rf_sum"]:
                    self._unknown("resident RF draw and verified objective disagree")
                score = None
                if exact:
                    chosen = tagged(self._issue(f"fitch({assigned},{name});"), "fitch_job", f"{assigned}_0")
                    name = f"{assigned}_0"
                    live.append(name)
                    if (chosen.get("status") != 2 or chosen.get("source") != info["handle"] or
                            chosen.get("score") != chosen.get("validation_score") or
                            chosen.get("ua_score") != chosen.get("validation_ua_score")):
                        self._unknown("native seed assignment and verification disagree")
                    score = score_record({"TOTAL": chosen["score"], "actual_UA": chosen["ua_score"]})
                path = self.directory / f"sample-{marker[0]:06d}-{i}.pb"
                self._issue(f"save({name},{quote(path)});")
                samples.append({"witness": pin(path), "score": score, "verified": exact, "sample_id": info["id"],
                                "selection_signature": info["selection_signature"], "selection": info,
                                "source": self.source, "generation": self.generation,
                                "rf_sum": rf[i]["selected_rf_sum"] if ref_arg else None})
            if exact:
                optimum = self.status()["exact_total"]
                if optimum is not None and score["TOTAL"] < optimum:
                    self._unknown("checked Source sample improves the exact current Source optimum")
                self._promote_bound(samples[0]["witness"], score, "checked_source_sample")
            status = "complete"
        except Refusal as error:
            reason = str(error)
        except (MachineError, OSError, KeyError, ValueError) as error:
            self.lost = True
            reason = str(error)
        finally:
            for name in reversed(live):
                if not self.lost:
                    self._release(f"drop({name});")
        if self.lost:
            status = "indeterminate"
        return self._receipt(marker, "sample", status, reason=reason, exact_requested=exact, domain=domain,
                             seed=seed, start=start, samples=samples if status == "complete" else [])

    def _materialized_score(self, report):
        if (report.get("checked_source_slot"), report.get("checked_source_generation")) != self.source_handle:
            self._unknown("materialized TREE has stale Source authority")
        score = score_record({"TOTAL": report["last_finish_total"], "actual_UA": report["last_finish_actual_ua"]})
        if score["TOTAL"] != self.status()["exact_total"]:
            self._unknown("materialized TREE differs from exact current chart")
        return score

    def checkpoint(self):
        """Publish the current exact chart TREE and preserve terminal finish."""
        if self.checkpoint_result is not None and not self.finish_spent and not self.lost and not self.closed:
            return self.checkpoint_result
        marker = self._begin_operation()
        if self._chart_state() != "exact" or self.finish_spent:
            return self._receipt(marker, "checkpoint", "refused", reason="current exact chart and unspent finish required")
        try:
            if self.checkpoint_pending is None:
                reply = self._rpc(f"chart_checkpoint({CHECKPOINT},{CHART});")
                report = tagged(reply, "chart_checkpoint", CHECKPOINT)
                if not reply.ok or reply.committed != 1:
                    reason = f"native checkpoint refusal ({reply.phase}, code {reply.code})"
                    return self._receipt(marker, "checkpoint", "refused", reason=reason, materialized=report)
                if (report.get("source_slot"), report.get("source_generation")) != self.source_handle:
                    self._unknown("checkpoint has stale Source authority")
                flags = ("checkpoint_admitted", "exact", "completed", "last_finish_published",
                         "last_finish_verified", "last_finish_source_verified")
                if report.get("finish_attempted") != 0:
                    self._unknown("checkpoint spent terminal finish")
                if not all(report.get(key) == 1 for key in flags):
                    if report.get("last_finish_published"):
                        self._unknown("checkpoint published an unverified chart TREE")
                    return self._receipt(marker, "checkpoint", "refused",
                                         reason="native checkpoint did not publish a checked chart TREE",
                                         materialized=report)
                self.checkpoint_pending = report, self._materialized_score(report)
            report, score = self.checkpoint_pending
            path = self.directory / f"chart-checkpoint-{self.generation:06d}-{marker[0]:06d}.pb"
            self._issue(f"save({CHECKPOINT},{quote(path)});")
            witness = pin(path)
            self.checkpoint_pending = None
            self._promote_bound(witness, score, "checked_chart_checkpoint")
            self._release(f"drop({CHECKPOINT});")
            if not self.lost:
                self._observe_current(self._current_chart_status())
            result = self._receipt(marker, "checkpoint", "checked" if not self.lost else "indeterminate",
                                   witness=witness, score=score, materialized=report)
            self.checkpoint_result = result
            return result
        except Refusal as error:
            return self._receipt(marker, "checkpoint", "refused", reason=str(error))
        except (MachineError, OSError, KeyError, ValueError) as error:
            self.lost = True
            return self._receipt(marker, "checkpoint", "indeterminate", reason=str(error))

    def finish(self):
        if self.finish_result is not None:
            return self.finish_result
        marker = self._begin_operation()
        if self._chart_state() != "exact" or (self.finish_spent and self.finish_pending is None):
            return self._receipt(marker, "finish", "refused", reason="current exact chart and unspent finish required")
        name = "shared_winner"
        try:
            if self.finish_pending is None:
                reply = self._rpc(f"chart_finish({name},{CHART});")
                finish = tagged(reply, "chart_finish", name) or self._current_chart_status()
                self.finish_spent = bool(finish.get("finish_attempted"))
                if not reply.ok or not all(finish.get(k) == 1 for k in
                        ("exact", "completed", "last_finish_published", "last_finish_verified", "last_finish_source_verified")):
                    raise Refusal("native finish did not publish a checked chart TREE")
                self.finish_pending = finish, self._materialized_score(finish)
            finish, score = self.finish_pending
            path = self.directory / f"chart-winner-{self.generation:06d}.pb"
            self._issue(f"save({name},{quote(path)});")
            witness = pin(path)
            self.finish_pending = None
            self._promote_bound(witness, score, "checked_chart_tree")
            self._release(f"drop({name});")
            if not self.lost:
                self._observe_current(self._current_chart_status())
            result = self._receipt(marker, "finish", "checked" if not self.lost else "indeterminate",
                                   witness=witness, score=score, materialized=finish)
            self.finish_result = result
            return result
        except Refusal as error:
            return self._receipt(marker, "finish", "refused", reason=str(error))
        except (MachineError, OSError, KeyError, ValueError) as error:
            self.lost = True
            return self._receipt(marker, "finish", "indeterminate", reason=str(error))

    def close(self):
        if self.closed:
            return self.status()
        marker = self._begin_operation()
        if self.source_name and not self.lost:
            if self.checkpoint_pending is not None:
                self._release(f"drop({CHECKPOINT});")
            if self.finish_pending is not None:
                self._release("drop(shared_winner);")
            self._release(f"chart_end({CHART});")
            if not self.lost:
                self._release(f"drop({self.source_name});")
        self.closed = True
        return self._receipt(marker, "close", self._chart_state())
