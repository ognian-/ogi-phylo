"""Replay verified joint-run receipts and independently reconstruct the interval.

Use a trusted Larch3 executable. Only the data files are read from a run.
Each verification uses a new process and private copies. Ordinary receipts
use a generated script. G4 receipts use the native joint verifier. A quartet
extension must pass both native checks and contributes one maximum bound.
Shared snapshots are checked for transport integrity. File hashes alone grant
no score, chart completion, language inclusion or lower bound.
"""

import argparse
import hashlib
import json
import os
import re
import shutil
import stat
import subprocess
import sys
import tempfile
from contextlib import contextmanager
from pathlib import Path

SCOPE = "all_topologies"
SCORING = "unit_free_internal_fixed_reference_ua"
PINS = ("observations_sha256", "reference_sha256")
MAX_UINT = (1 << 64) - 1
READ_FLAGS = os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK
COMMIT_NUMBERS = ("epoch", "generation", "total", "ua", "nodes", "edges")
COMMIT_FILES = ("source.pb", "witness.pb", "trace.jsonl")
COMMIT_BYTES = 512 << 20
QUARTET_FORMAT = "g4-quartet-v1"
G4_FORMATS = ("g4-v1", QUARTET_FORMAT)
QUARTET_FILE = "quartet.txt"
QUARTET_BYTES = 8 << 20


def require(condition, reason):
    if not condition:
        raise ValueError(reason)


@contextmanager
def directory(name, parent=None):
    """Keep the parent directory pinned while opening individual files."""
    fd = os.open(name, READ_FLAGS | os.O_DIRECTORY, dir_fd=parent)
    try:
        yield fd
    finally:
        os.close(fd)


def regular(parent, name):
    fd = os.open(name, READ_FLAGS, dir_fd=parent)
    if not stat.S_ISREG(os.fstat(fd).st_mode):
        os.close(fd)
        raise ValueError(f"{name} must be a regular file")
    return os.fdopen(fd, "rb")


def require_absent(parent, name, reason):
    try:
        os.stat(name, dir_fd=parent, follow_symlinks=False)
    except FileNotFoundError:
        return
    raise ValueError(reason)


def stage(parent, path, optional=False, limit=None):
    """Hash precisely the bytes supplied to the subprocess."""
    try:
        source = regular(parent, path.name)
    except FileNotFoundError:
        if optional:
            return None
        raise
    digest = hashlib.sha256()
    with source, path.open("xb") as target:
        while chunk := source.read(1 << 20):
            if limit is not None:
                require(target.tell() + len(chunk) <= limit, "oversized joint input")
            target.write(chunk)
            digest.update(chunk)
    return digest.hexdigest()


def unique(pairs):
    result = {}
    for key, value in pairs:
        require(key not in result, f"duplicate field {key!r}")
        result[key] = value
    return result


def metadata(raw):
    def invalid(value):
        raise ValueError(f"invalid JSON number {value}")

    result = json.loads(raw, object_pairs_hook=unique, parse_constant=invalid)
    require(isinstance(result, dict), "expected a JSON object")
    return result


def identity(fields):
    result = tuple(fields[k] for k in PINS)
    for pin in result:
        require(
            isinstance(pin, str) and re.fullmatch("[0-9a-f]{64}", pin),
            "invalid observation or reference pin",
        )
    return result


def score(value):
    require(
        value is None or (type(value) is int and 0 <= value <= MAX_UINT),
        "expected a score or null",
    )
    return value


def proof_name(value):
    require(
        isinstance(value, str) and re.fullmatch("proof-[0-9]{6}", value),
        "invalid proof directory name",
    )
    return value


def unsigned(value):
    require(type(value) is int and 0 <= value <= MAX_UINT, "expected a uint64")
    return value


def snapshot_fields(entry, restoring=False):
    """Project a commit event or result onto the transport fields."""
    snapshot = "import" if restoring else entry["snapshot"]
    require(
        restoring
        or isinstance(snapshot, str)
        and re.fullmatch("(?:grammar|search)-[0-9]{6}", snapshot),
        "invalid grammar snapshot name",
    )
    fields = {"snapshot": snapshot}
    for k in COMMIT_NUMBERS:
        fields[k] = unsigned(entry[k])
    require(
        fields["ua"] <= fields["total"]
        and fields["nodes"] >= 2
        and fields["edges"] >= fields["nodes"] - 1,
        "invalid grammar commit dimensions",
    )
    for k in ("source_sha256", "witness_sha256", "trace_sha256", "commit_sha256"):
        fields[k] = entry[k]
    return fields


def snapshot_hash(owner, name):
    digest = hashlib.sha256()
    size = 0
    with regular(owner, name) as f:
        while chunk := f.read(1 << 20):
            size += len(chunk)
            require(size <= COMMIT_BYTES, f"oversized snapshot member {name}")
            digest.update(chunk)
    require(size, f"empty snapshot member {name}")
    return digest.hexdigest()


def check_snapshot(run, row):
    name = row["snapshot"]
    with directory(name, run) as owner:
        numbers = " ".join(str(row[k]) for k in COMMIT_NUMBERS)
        envelope = f"LARCH3-G1 {numbers}\n".encode("ascii")
        for member in COMMIT_FILES:
            digest = snapshot_hash(owner, member)
            key = member.split(".")[0] + "_sha256"
            require(digest == row[key], f"{name} disagrees with {key}")
            envelope += digest.encode("ascii") + b"\n"
        # The checksum covers the first four lines, including the final LF.
        checksum = hashlib.sha256(envelope).hexdigest()
        require(checksum == row["commit_sha256"], f"wrong commit digest for {name}")
        with regular(owner, "COMMIT.txt") as stream:
            require(
                stream.read(513) == envelope + checksum.encode("ascii") + b"\n",
                f"noncanonical or stale grammar manifest for {name}",
            )


class OnlineWork:
    """Reconcile the optional native budget from charged events and file sizes.

    These are consistency checks on reported work. Proof and literal validation
    do not derive any mathematical conclusions from timing or work counters.
    """

    def __init__(self, settings, summary):
        self.limit = unsigned(settings["online_work"])
        require(self.limit == unsigned(summary["online_work"]), "online cap mismatch")
        self.caps = {
            "profile": self.limit // 6,
            "chart": self.limit // 12,
            "membership": self.limit // 24,
            "publication": self.limit // 48,
            "trace": self.limit // 96,
            "proof": unsigned(settings["proof_total_work"]),
            "verify": unsigned(settings["verify_total_work"]),
        }
        for kind in ("profile", "chart", "membership", "publication", "trace"):
            key = "intake" if kind == "profile" else kind
            require(
                self.caps[kind] == unsigned(settings[key + "_reserve"]),
                "changed work reserve",
            )
        self.caps["producer"] = unsigned(settings["producer_limit"])
        require(
            all(self.caps.values()) and sum(self.caps.values()) == self.limit,
            "online work reservations do not balance",
        )
        self.used = dict.fromkeys(self.caps, 0)
        self.tbr = settings.get("construct") == "tbr"
        require(
            self.tbr == ("construction_paid" in summary)
            and (self.tbr or "construct" not in settings),
            "unexpected online constructor",
        )
        self.grant = self.pass_number = 0
        if self.tbr:
            self.remaining = unsigned(settings["construct_work"])
            self.caps["construction"] = self.used["construction"] = 0
        self.steps = []
        self.attempted = 0
        if "final_proofs" in settings:
            plan = settings["final_proofs"]
            require(
                isinstance(plan, str) and len(plan) <= 207, "invalid final proof list"
            )
            for item in plan.split(","):
                require(
                    re.fullmatch(r"[1-9][0-9]{0,11}/[1-9][0-9]{0,11}", item),
                    "invalid proof step",
                )
                self.steps.append(tuple(map(int, item.split("/"))))
            require(
                len(self.steps) <= 8 and settings["unguided"] is True,
                "invalid final proof settings",
            )
            for index, key in enumerate(("proof", "verify")):
                grants = [s[index] for s in self.steps]
                require(
                    sum(grants) == self.caps[key]
                    and max(grants) == unsigned(settings[key + "_work"]),
                    "final proof cap mismatch",
                )
            self.winner = unsigned(summary["best_checked"]["candidate"])
        self.jobs = self.searches = 0
        self.rounds = unsigned(settings["rounds"])
        self.release = settings.get("online_release", False)
        self.first_intakes = unsigned(settings.get("tbr_first_intakes", 0))
        require(
            "tbr_first_intakes" not in settings
            or (self.tbr and self.release and self.first_intakes == 3),
            "invalid TBR intake reserve",
        )
        self.regions = settings.get("online_regions", False)
        self.coordinate = settings.get("coordinate_donors")
        self.coordinate_limit = unsigned(settings.get("coordinate_work", 0))
        self.coordinated = None
        self.start = self.last_intake = None
        self.transferred = False
        require(
            type(self.regions) is bool
            and type(self.release) is bool
            and (not self.release or self.regions),
            "invalid regional budget policy",
        )

    def transfer(self, row):
        require(
            self.release
            and not self.transferred
            and self.start is None
            and self.last_intake is not None
            and self.searches < self.rounds
            and unsigned(row["last_intake"]) == self.last_intake
            and unsigned(row["jobs"]) == self.jobs
            and unsigned(row["searches"]) == self.searches,
            "unexpected work transfer",
        )
        pool = self.caps["profile"] + self.caps["producer"]
        free = self.caps["producer"] - self.used["producer"]
        next_cap = min(
            self.caps["profile"] + free // 2,
            self.used["profile"]
            + self.last_intake
            * max(
                self.rounds - self.searches + 1,
                self.first_intakes if not self.searches else 0,
            ),
        )
        require(
            next_cap != self.caps["profile"]
            and unsigned(row["intake_reserve"]) == next_cap
            and unsigned(row["producer_limit"]) == pool - next_cap,
            "invalid work transfer",
        )
        self.caps.update(profile=next_cap, producer=pool - next_cap)
        self.transferred = True

    def audit_jobs(self, run, row):
        jobs = self.jobs
        producer = self.used["producer"]
        publication = self.used["publication"]
        with (
            directory(f"search-{self.searches:06d}", run) as owner,
            regular(owner, "LEDGER.jsonl") as stream,
        ):
            for line in stream:
                job = metadata(line)
                if job["event"] != "enrichment-job":
                    continue
                remaining = self.caps["producer"] - producer
                allowance = unsigned(job["allowance"])
                work = unsigned(job["work"])
                require(
                    work <= allowance <= remaining and allowance,
                    "producer grant exceeded",
                )
                if job["kind"] == "regional":
                    require(allowance == remaining // 2, "regional grant mismatch")
                if job["kind"] == "exchange":
                    require(
                        allowance == min(remaining, 60_000_000_000),
                        "exchange grant mismatch",
                    )
                producer += work
                publication += unsigned(job["publication_work"])
                jobs += 1
        require(
            jobs == row["jobs"]
            and producer == row["producer_work"]
            and publication == row["publication_work"],
            "online job totals mismatch",
        )

    def files(self, run, name, restore=False):
        with directory(name, run) as owner:
            for leaf in (*COMMIT_FILES, "COMMIT.txt") if restore else COMMIT_FILES:
                with regular(owner, leaf) as f:
                    self.used["profile"] += os.fstat(f.fileno()).st_size

    def observe(self, run, row):
        event = row["event"]
        if self.grant:
            require(event == "construct", "missing TBR charge")
        if self.attempted:
            require(event == "proof", "unexpected operation after final proof")
        if event == "tbr-reserve":
            require(
                self.tbr
                and not self.searches
                and self.last_intake is not None
                and self.start is None
                and unsigned(row["pass"]) == self.pass_number
                and self.remaining,
                "unexpected TBR reservation",
            )
            free = self.caps["producer"] - self.used["producer"]
            room = self.caps["profile"] - self.used["profile"]
            delta = max(0, 3 * self.last_intake - room)
            fit = (
                (not delta or self.release) and delta <= free // 2 and free > delta + 1
            )
            self.grant = min(self.remaining, free - delta - 1) if fit else 0
            require(
                unsigned(row["transfer"]) == (delta if fit else 0)
                and unsigned(row["grant"]) == self.grant,
                "invalid TBR reservation",
            )
            if fit:
                self.caps["profile"] += delta
                self.caps["producer"] -= delta
            else:
                self.remaining = 0
        elif event == "construct":
            work = unsigned(row["work"])
            require(
                self.tbr
                and self.grant
                and work <= self.grant
                and row["pass"] == self.pass_number,
                "unfunded TBR scan",
            )
            self.grant = 0
            self.remaining -= work
            self.pass_number += 1
            self.caps["producer"] -= work
            self.caps["construction"] += work
            self.used["construction"] += work
        elif event == "online-transfer":
            self.transfer(row)
        elif event == "search":
            self.searches += 1
        elif event == "restore":
            self.files(run, "import", True)
        elif event == "cursor-init":
            self.used["membership"] += unsigned(row["membership_work"])
        elif event == "coordinate":
            work = unsigned(row["work"])
            require(
                self.release
                and self.coordinate is not None
                and self.coordinate == row["mode"]
                and self.coordinated is None
                and 0 < work <= self.coordinate_limit,
                "unexpected donor coordination",
            )
            self.coordinated = work
            self.used["profile"] += work
        elif event == "profile":
            if row["kind"] == "checked":
                self.start = self.used["profile"]
            self.used["profile"] += unsigned(row["work"])
        elif event == "proof":
            if self.steps:
                require(self.attempted < len(self.steps), "too many final attempts")
                p, v = self.steps[self.attempted]
                require(
                    row["reason"] == "final"
                    and unsigned(row["final_step"]) == self.attempted
                    and unsigned(row["candidate"]) == self.winner
                    and unsigned(row["work"]) <= unsigned(row["proof_allowance"]) == p
                    and unsigned(row["verify_work"])
                    <= unsigned(row["verify_allowance"])
                    == v
                    and unsigned(row["guide_work"]) == 0,
                    "invalid final proof attempt",
                )
                self.attempted += 1
            else:
                require("final_step" not in row, "undeclared final attempt")
            self.used["proof"] += unsigned(row["work"]) + unsigned(row["guide_work"])
            self.used["verify"] += unsigned(row["verify_work"])
        elif event in ("commit", "pending"):
            if event == "commit":
                self.files(run, snapshot_fields(row)["snapshot"])
            require(self.start is not None, "checkpoint without literal intake")
            self.last_intake = self.used["profile"] - self.start
            self.start = None
            self.transferred = False
            if self.regions and row["reason"] == "search":
                self.audit_jobs(run, row)
            for part in ("producer", "publication", "chart", "membership", "trace"):
                value = unsigned(row[part + "_work"])
                require(value >= self.used[part], "decreasing online work")
                self.used[part] = value
            require(unsigned(row["jobs"]) >= self.jobs, "decreasing online job count")
            self.jobs = row["jobs"]
            require(
                unsigned(row["online_used"]) == sum(self.used.values())
                and all(v <= self.caps[k] for k, v in self.used.items()),
                "online checkpoint charge mismatch",
            )

    def finish(self, summary):
        require(
            not self.grant
            and self.used.get("construction", 0)
            == unsigned(summary.get("construction_paid", 0)),
            "TBR work mismatch",
        )
        if self.steps:
            require(
                self.attempted == unsigned(summary["attempts"])
                and (
                    self.attempted == len(self.steps)
                    or summary["stop"] in ("optimum", "deadline")
                ),
                "incomplete final proof sequence",
            )
        require(
            (self.coordinate is None) == (self.coordinated is None)
            and (self.coordinated or 0) == unsigned(summary.get("coordinate_work", 0)),
            "coordinated donor cost mismatch",
        )
        for k, v in self.used.items():
            require(v <= self.caps[k], f"overspent {k} work")
        for part in ("profile", "proof", "verify"):
            key = part if part == "profile" else "fresh_" + part
            extra = (self.coordinated or 0) if part == "profile" else 0
            require(
                self.used[part] == unsigned(summary[key + "_work"]) + extra,
                "work mismatch",
            )
        require(
            unsigned(summary["online_used"]) == sum(self.used.values()),
            "online work mismatch",
        )


class Reconnections:
    """Check proposal accounting. Only proof replay grants a global endpoint."""

    def __init__(self, settings):
        self.enabled = settings.get("construct") == "tbr"
        require(self.enabled == ("tbr_positions" in settings), "ambiguous TBR mode")
        for flag in ("tbr_reuse", "tbr_smaller"):
            if flag in settings:
                require(self.enabled and settings[flag] is True, "invalid TBR setting")
        self.reuse = settings.get("tbr_reuse", False)
        self.storage = 0
        if self.enabled:
            self.work = unsigned(settings["construct_work"])
            self.limit = unsigned(settings["construct_passes"])
            self.width = unsigned(settings["tbr_positions"])
            require(
                settings["shared_grammar"] is True
                and self.work
                and 1 <= self.limit <= 16,
                "invalid TBR budget",
            )
            self.turn = 0
            self.previous = None
            self.terminal = None

    def observe(self, row, current):
        if row["event"] == "profile" and row["kind"] == "construct" and self.enabled:
            require(
                self.terminal == unsigned(row["total"]) and row["tree"] is True,
                "TBR owner mismatch",
            )
            self.terminal = None
        if row["event"] != "construct":
            return
        require((row["policy"] == "tbr") == self.enabled, "unexpected TBR setting")
        if not self.enabled:
            return
        require(
            all(
                (k in row) == self.reuse
                for k in ("bank_bytes", "bank_probes", "bank_hits", "reused")
            ),
            "inconsistent TBR message bank",
        )
        if self.reuse:
            size = unsigned(row["bank_bytes"])
            hits = unsigned(row["bank_hits"])
            reused = unsigned(row["reused"])
            require(
                self.storage <= size <= 64 * 1024**2
                and hits <= unsigned(row["bank_probes"])
                and hits <= reused <= unsigned(row["messages"])
                and (not reused or (self.storage and self.turn)),
                "invalid TBR reuse",
            )
            self.storage = size
        require(
            current
            and row["snapshot"] == current["snapshot"]
            and self.previous != row["snapshot"]
            and self.terminal is None
            and unsigned(row["pass"]) == self.turn < self.limit
            and unsigned(row["remaining"]) + unsigned(row["work"]) == self.work,
            "invalid TBR pass or work balance",
        )
        self.turn += 1
        self.work = row["remaining"]
        self.previous = row["snapshot"]
        if row["status"] != "offered":
            self.limit = self.turn
        if row["status"] == "limit" or row["reason"] == "shape":
            require(
                (row["status"], row["reason"])
                in (("limit", "resource"), ("skip", "shape")),
                "invalid TBR stop",
            )
            return
        cuts = unsigned(row["cuts"])
        if self.reuse and reused:
            require(
                reused == hits + (cuts + 3) // 2 and hits <= 2 * cuts - (cuts + 3) // 2,
                "invalid TBR component count",
            )
        require(
            cuts >= 3
            and cuts % 2 == 1
            and unsigned(row["messages"]) == 2 * cuts
            and unsigned(row["expanded"]) <= cuts
            and unsigned(row["evaluated"]) == unsigned(row["offers"])
            and unsigned(row["pairs"])
            == row["evaluated"] + unsigned(row["pruned"]) + unsigned(row["skipped"])
            and (self.width or not row["skipped"]),
            "invalid TBR scan",
        )
        end, start, literal = (
            unsigned(row[k]) for k in ("terminal", "start", "literal")
        )
        require(
            end <= start <= literal == current["total"]
            and (row["status"], row["reason"])
            == (("offered", "strict") if end < literal else ("skip", "no_gain")),
            "invalid TBR price",
        )
        cut, a, b = (unsigned(row[k]) for k in ("cut", "first", "second"))
        moved = [i for i in [a, b] if i != MAX_UINT]
        require(
            row["both"] is (len(moved) == 2)
            and (
                (end == start and cut == MAX_UINT and not moved)
                or (
                    end < start
                    and moved
                    and row["evaluated"]
                    and cut < cuts
                    and max(moved) < cuts
                    and len({cut, *moved}) == len(moved) + 1
                )
            ),
            "invalid TBR attachment",
        )
        if end < literal:
            self.terminal = end


class Cursors:
    """Audit the alternating producer histories without granting proof credit."""

    def __init__(self, settings):
        self.count = unsigned(settings.get("cursors", 0))
        require(self.count <= 2, "too many cursors")
        # Older ledgers always alternated and have no slice price summary.
        self.explicit = "cursor_policy" in settings
        self.policy = settings.get("cursor_policy", "alternate")
        self.plan = settings.get("cursor_plan")
        require(
            self.policy in ("alternate", "race", "gain", "plan", "forecast", "horizon")
            and (not self.explicit or self.count > 0)
            and (self.policy == "alternate" or self.count == 2),
            "invalid cursor policy",
        )
        if self.policy == "plan":
            require(
                isinstance(self.plan, str)
                and len(self.plan) == unsigned(settings["rounds"])
                and re.fullmatch("[01]+", self.plan),
                "invalid cursor plan",
            )
        else:
            require("cursor_plan" not in settings, "unexpected cursor plan")
        self.probes = [[], []]
        self.review = unsigned(settings.get("cursor_review", 0))
        if "cursor_review" in settings:
            require(
                self.policy in ("forecast", "horizon")
                and 0 < self.review < unsigned(settings["rounds"]) - 2,
                "invalid cursor review period",
            )
        self.tail = None
        self.margin = None
        if self.policy == "forecast":
            model = settings.get("cursor_model")
            require(
                unsigned(settings["slice_jobs"]) == 2
                and unsigned(settings["rounds"]) >= 3
                and isinstance(model, str)
                and re.fullmatch(r"v1(?:,-?[0-9]+){12}", model),
                "invalid cursor forecast",
            )
            self.weights = list(map(int, model.split(",")[1:]))
            require(max(map(abs, self.weights)) <= 10**9, "cursor weight out of range")
        else:
            require("cursor_model" not in settings, "unexpected cursor model")
        self.decisions = self.repairs = 0
        self.waiting = self.stopped = self.search_commit = False
        self.last = [0, 0]
        self.threshold = None
        if self.policy == "horizon":
            model = settings["cursor_horizon"]
            self.rounds = unsigned(settings["rounds"])
            require(
                settings["shared_grammar"] is True
                and unsigned(settings["slice_jobs"]) == 2
                and 3 <= self.rounds <= 16
                and isinstance(model, str)
                and len(model) <= 2 + 12 * 216
                and re.fullmatch(r"v1(?:,-?[0-9]+){216}", model),
                "invalid horizon model",
            )
            self.weights = list(map(int, model.split(",")[1:]))
            require(max(map(abs, self.weights)) <= 10**9, "horizon weight out of range")
            if "cursor_stop" in settings:
                self.threshold = unsigned(settings["cursor_stop"])
                require(self.threshold <= 10**18, "invalid cursor stop threshold")
        else:
            require(
                not {"cursor_horizon", "cursor_stop"}.intersection(settings),
                "unexpected horizon options",
            )
        self.gains = [0] * self.count
        self.scores = []
        self.paths = []
        self.profile = None
        self.revisions = [0] * self.count
        self.jobs = self.slices = 0

    def reassess(self):
        return bool(
            self.review and self.slices > 2 and (self.slices - 2) % self.review == 0
        )

    def forecast(self, side, total, age, bin_index):
        scale = 10**6
        pair = side, 1 - side
        values = [
            1,
            side,
            total,
            *(self.scores[i] - total for i in pair),
            *(age[i] for i in pair),
            *(value for i in pair for job in self.probes[i] for value in job),
        ]
        features = [min(scale, max(-scale, value)) for value in values]

        def dot(offset):
            start = (2 * bin_index + offset) * 27
            weights = self.weights[start : start + 27]
            return max(0, sum(w * v for w, v in zip(weights, features, strict=True)))

        probability, size = min(scale, dot(0)), dot(1)
        return probability, size, probability * size // scale

    def decision(self, entry, current):
        require(
            self.policy == "horizon"
            and not self.stopped
            and not self.waiting
            and not self.search_commit
            and not self.repairs
            and (self.slices == 2 or self.reassess())
            and self.slices < self.rounds,
            "unexpected cursor decision",
        )
        total = current["total"] if current else 0
        jobs = 2 * (self.rounds - self.slices)
        bins = 2, 4, 6, 12
        bucket = max(i for i, count in enumerate(bins) if count <= jobs)
        ages = [self.slices - end for end in self.last]
        complete = current is not None and all(len(p) == 2 for p in self.probes)
        require(
            unsigned(entry["searches"]) == self.slices
            and unsigned(entry["jobs"]) == jobs
            and unsigned(entry["horizon"]) == bins[bucket]
            and entry["snapshot"] == (current["snapshot"] if current else "")
            and unsigned(entry["total"]) == total
            and entry["complete"] is complete,
            "cursor decision basis mismatch",
        )
        gains = []
        for i in range(2):
            p, size, gain = (
                self.forecast(i, total, ages, bucket) if complete else (0, 0, 0)
            )
            require(
                unsigned(entry[f"age{i}"]) == ages[i]
                and unsigned(entry[f"probability{i}"]) == p
                and unsigned(entry[f"size{i}"]) == size
                and unsigned(entry[f"return{i}"]) == gain,
                "cursor gain prediction mismatch",
            )
            gains.append(gain)
        self.tail = min(range(2), key=lambda i: (-gains[i], self.scores[i], i))
        self.stopped = (
            complete and self.threshold is not None and max(gains) <= self.threshold
        )
        require(
            unsigned(entry["cursor"]) == self.tail and entry["stop"] is self.stopped,
            "cursor decision mismatch",
        )
        self.decisions += 1
        self.waiting = not self.stopped

    def finish(self, summary):
        if self.policy != "horizon":
            require(
                not {"cursor_decisions", "cursor_stopped"}.intersection(summary)
                and summary.get("stop") != "cursor_stop",
                "unexpected cursor stopping record",
            )
            return
        require(
            not self.waiting
            and not self.search_commit
            and unsigned(summary["cursor_decisions"]) == self.decisions
            and summary["cursor_stopped"] is self.stopped
            and unsigned(summary["searches"]) == self.slices + self.repairs
            and (summary["stop"] != "round_limit" or summary["searches"] == self.rounds)
            and (summary["stop"] != "optimum" or summary["globally_optimal"] is True)
            and (
                summary["stop"] in ("cursor_stop", "deadline", "optimum")
                if self.stopped
                else summary["stop"] != "cursor_stop"
            ),
            "inconsistent cursor stopping record",
        )

    def choose(self):
        if self.policy == "plan":
            require(self.slices < len(self.plan), "cursor plan exhausted")
            return int(self.plan[self.slices])
        if self.policy == "alternate" or self.slices < self.count:
            return self.slices % self.count
        if self.policy == "race":
            return int(self.scores[1] < self.scores[0])
        if self.policy == "horizon":
            require(self.tail is not None, "missing cursor forecast")
            return self.tail
        if self.policy == "forecast":
            if self.tail is None or self.reassess():
                # The last paid slice at each position may have a different age.
                a, b = self.probes
                self.margin = 0
                if len(a) == len(b) == 2:
                    diff = [self.scores[0] - self.scores[1]]
                    for j in range(5):
                        diff.extend(x[j] - y[j] for x, y in zip(a, b, strict=True))
                    self.margin = self.weights[0] + sum(
                        w * max(-(10**6), min(10**6, d))
                        for w, d in zip(self.weights[1:], diff, strict=True)
                    )
                self.tail = int((self.margin or self.scores[0] - self.scores[1]) > 0)
            return self.tail
        quotes = [
            max(0, score - gain)
            for score, gain in zip(self.scores, self.gains, strict=True)
        ]
        return int(quotes[1] < quotes[0])

    def observe(self, run, entry, current=None):
        if entry["event"] == "cursor-decision":
            self.decision(entry, current)
            return
        if self.policy == "horizon":
            if entry["event"] in ("commit", "pending") and entry["reason"] == "search":
                require(
                    not self.search_commit
                    and not self.stopped
                    and not self.repairs
                    and self.slices < self.rounds
                    and entry["snapshot"] == f"search-{self.slices:06d}"
                    and self.waiting == (self.slices == 2 or self.reassess()),
                    "missing or late cursor decision",
                )
                self.search_commit = True
            if entry["event"] == "search":
                require(
                    not self.stopped and not self.repairs and self.slices < self.rounds,
                    "search after cursor stop or final slice",
                )
                if entry["literal_repair"] is True:
                    require(
                        not self.waiting and not self.search_commit,
                        "unexpected cursor repair",
                    )
                    self.repairs += 1
                else:
                    require(
                        entry["literal_repair"] is False and self.search_commit,
                        "missing cursor settlement",
                    )
                    self.search_commit = self.waiting = False
        if entry["event"] == "profile" and entry["kind"] == "cursor":
            require(
                self.profile is None and entry["tree"] is True, "invalid cursor profile"
            )
            self.profile = entry
        if entry["event"] == "cursor-init":
            i = len(self.scores)
            p = self.profile
            require(
                unsigned(entry["index"]) == i < self.count
                and p is not None
                and unsigned(entry["candidate"]) == p.get("duplicate", p["index"])
                and unsigned(entry["total"]) == p["total"]
                and unsigned(entry["actual_ua"]) == p["actual_ua"]
                and not self.slices
                and unsigned(entry["membership_work"]) > 0,
                "invalid cursor initialization",
            )
            self.scores.append(unsigned(entry["total"]))
            self.paths.append(p["file"])
            self.profile = None
        if entry["event"] != "search" or entry.get("literal_repair"):
            return
        if not self.count:
            require("cursor" not in entry, "undeclared cursor")
            return
        require(len(self.scores) == self.count, "missing cursor initialization")
        i = self.choose()
        if self.review:
            require(
                entry.get("cursor_reassessed") is self.reassess(),
                "cursor review mismatch",
            )
        else:
            require("cursor_reassessed" not in entry, "unexpected cursor review")
        if self.margin is not None:
            require(
                unsigned(entry["cursor_margin"]) == abs(self.margin)
                and entry.get("cursor_negative") is (self.margin < 0),
                "cursor forecast mismatch",
            )
        else:
            require(
                "cursor_margin" not in entry and "cursor_negative" not in entry,
                "unexpected cursor forecast",
            )
        probing = self.policy in ("forecast", "horizon") and (
            self.slices < 2 or self.review
        )
        probe = []
        name = f"search-{self.slices:06d}"
        require(
            unsigned(entry["cursor"]) == i
            and entry["dir"] == name
            and entry["qualified"] is False,
            "cursor slice mismatch",
        )
        self.slices += 1
        self.last[i] = self.slices
        # A local step follows the strict best admitted offer. Check the
        # paths as labels only. Never open a path taken from a job log.
        score = self.scores[i]
        before = score
        path = self.paths[i]
        pending = False
        snapshot = False
        with directory(name, run) as owner, regular(owner, "LEDGER.jsonl") as stream:
            for line in stream:
                require(not snapshot, "unexpected event after cursor snapshot")
                row = metadata(line)
                if row["event"] == "enrichment-offer":
                    if (
                        (row["admitted"] or row["unchanged"])
                        and row["settled"]
                        and unsigned(row["TOTAL"]) < score
                    ):
                        score = row["TOTAL"]
                        path = row["path"]
                        self.revisions[i] += 1
                elif row["event"] == "enrichment-job":
                    require(
                        not pending and unsigned(row["input_TOTAL"]) == self.scores[i],
                        "cursor input mismatch",
                    )
                    self.jobs += 1
                    pending = True
                    if probing:
                        repair = tuple(
                            unsigned(row.get(field, 0))
                            for field in (
                                "repair_strict",
                                "repair_open",
                                "repair_quotes",
                                "debit",
                            )
                        )
                elif row["event"] == "cursor":
                    changed = score < self.scores[i]
                    require(
                        pending
                        and unsigned(row["index"]) == i
                        and unsigned(row["job"]) == self.jobs
                        and unsigned(row["before"]) == self.scores[i]
                        and unsigned(row["after"]) == score
                        and row["advanced"] is changed
                        and unsigned(row["revision"]) == self.revisions[i]
                        and path == row["path"],
                        "cursor transition mismatch",
                    )
                    if probing:
                        probe.append((self.scores[i] - score, *repair))
                    self.scores[i] = score
                    self.paths[i] = path = row["path"]
                    pending = False
                elif row["event"] == "plateau-snapshot":
                    require(
                        unsigned(row["jobs"]) == self.jobs, "cursor job count mismatch"
                    )
                    snapshot = True
        require(snapshot and not pending, "missing cursor transition or snapshot")
        if probing:
            require(len(probe) <= 2, "excess cursor probe jobs")
            self.probes[i] = probe
        self.gains[i] = before - self.scores[i]
        if self.explicit:
            require(
                unsigned(entry["cursor_before"]) == before
                and unsigned(entry["cursor_after"]) == self.scores[i]
                and unsigned(entry["cursor_gain"]) == self.gains[i],
                "cursor slice price mismatch",
            )


def check_compaction(entry, enabled):
    """Audit the policy flags. Only native replay can establish an endpoint."""
    if not enabled or entry.get("format") in G4_FORMATS:
        require(
            not {"compact_proofs", "compact_status"}.intersection(entry),
            "unexpected compact proof policy",
        )
        return
    status = entry["compact_status"]
    prior = entry.get("reason") == "prior"
    refresh = entry.get("refresh", False)
    require(
        entry["compact_proofs"] is True
        and status in ("prior", "refresh", "compact", "full")
        and (status == "prior") == prior
        and type(refresh) is bool
        and (status == "refresh") == refresh
        and "compact_cover" not in entry,
        "invalid compact proof status",
    )
    if status != "compact":
        require(
            not any(key.startswith("omitted_") for key in entry),
            "unexpected bank omissions",
        )
        return
    counts = [
        unsigned(entry["omitted_" + family])
        for family in ("blocks", "weights", "cutoffs", "clauses")
    ]
    require(
        any(counts[:3]) and (not counts[3] or counts[0]),
        "missing omitted proof bank",
    )
    structural = unsigned(entry["omitted_structural_lower"])
    weighted = unsigned(entry["omitted_weighted_lower"])
    if entry["verified"]:
        require(
            unsigned(entry["version"]) == 2
            and max(structural, weighted) < unsigned(entry["lower_bound"]),
            "omitted bank not dominated by the independent floor",
        )


def check_compact_header(header):
    require(
        header["proof_version"] == "2"
        and header["incumbent"] == "witness"
        and header["witness_pin_available"] == "1"
        and header["ua_available"] == "1"
        and header["lower_phase"] in ("cheap", "blocks")
        and header["plan_available"] == "0"
        and header["refinement_rows"] == header["reprice_rows"] == "0",
        "unsupported compact proof dependencies",
    )
    for key, value in header.items():
        if key.startswith(("structural_", "weight_", "weighted_")):
            absent = "1" if key.endswith("_denominator") else "0"
            require(value == absent, f"compact proof still claims {key}")
    if header["lower_phase"] == "cheap":
        extra = max(int(header["pair_count"]), int(header["cover_floor"]))
        require(
            int(header["distinct_floor"]) + extra == int(header["lower_bound"]),
            "insufficient independent cheap floor",
        )


def records(run):
    with regular(run, "RESULT.json") as f:
        summary = metadata(f.read())
    require(summary["controller"] == "joint", "expected a joint run")
    names = summary["proofs"]
    require(isinstance(names, list), "expected a proof list")
    names = [proof_name(name) for name in names]
    require(len(names) == len(set(names)), "duplicate proof in RESULT.json")
    settings = summary.get("settings", {})
    require(isinstance(settings, dict), "invalid joint settings")
    require(
        "final_proofs" not in settings or "online_work" in settings,
        "unmetered final proofs",
    )
    shared = settings.get("shared_grammar", False)
    require(type(shared) is bool, "invalid shared grammar flag")
    compact = settings.get("compact_proofs", False)
    require(
        type(compact) is bool
        and (not compact or (shared and not settings.get("proof_compact"))),
        "invalid compact proof settings",
    )
    verified = {}
    attempts = set()
    snapshots = set()
    bindings = {}
    current = restored = None
    budget = None
    cursors = Cursors(settings)
    reconnect = Reconnections(settings)
    if (
        "online_work" in settings
        or "online_work" in summary
        or "online_used" in summary
    ):
        require(shared, "online budget without shared grammar")
        budget = OnlineWork(settings, summary)
    with regular(run, "LEDGER.jsonl") as stream:
        for line in stream:
            entry = metadata(line)
            cursors.observe(run, entry, current)
            reconnect.observe(entry, current)
            if budget:
                budget.observe(run, entry)
            if entry["event"] == "restore":
                require(
                    shared and restored is None and current is None,
                    "unexpected grammar restore",
                )
                restored = snapshot_fields(entry, restoring=True)
                check_snapshot(run, restored)
                continue
            if entry["event"] == "commit":
                require(shared, "commit without shared grammar")
                row = snapshot_fields(entry)
                require(row["snapshot"] not in snapshots, "duplicate grammar snapshot")
                if current is not None:
                    require(
                        row["epoch"] == current["epoch"]
                        and row["generation"] >= current["generation"]
                        and row["total"] <= current["total"],
                        "inconsistent grammar commit order",
                    )
                elif restored:
                    # The cold chart can resolve a tie with a different UA.
                    require(
                        row["epoch"] == restored["epoch"] + 1
                        and all(
                            row[k] == restored[k] for k in ("nodes", "edges", "total")
                        ),
                        "first grammar commit differs from the restored snapshot",
                    )
                check_snapshot(run, row)
                snapshots.add(row["snapshot"])
                current = row
                continue
            if entry["event"] != "proof":
                continue
            name = proof_name(entry["dir"])
            require(name not in attempts, f"repeated ledger entry for {name}")
            attempts.add(name)
            require(
                type(entry["verified"]) is bool, f"invalid verified flag for {name}"
            )
            g4 = entry.get("format") in G4_FORMATS
            check_compaction(entry, compact)
            quartet = entry.get("format") == QUARTET_FORMAT
            if quartet:
                require(
                    entry["reason"] == "prior"
                    and entry["method"] == "shape"
                    and unsigned(entry["version"]) == 1,
                    f"invalid quartet metadata in {name}",
                )
            require(
                ("quartet_lower" in entry) == (quartet and entry["verified"]),
                f"inconsistent quartet field in {name}",
            )
            if g4 and entry.get("reason") == "prior":
                require(
                    not {"snapshot", "epoch", "generation"}.intersection(entry),
                    f"imported G4 proof {name} claims a local grammar binding",
                )
            if entry.get("reason") != "prior" and (
                g4 or current or "snapshot" in entry
            ):
                require(
                    current
                    and entry["snapshot"] == current["snapshot"]
                    and unsigned(entry["epoch"]) == current["epoch"]
                    and unsigned(entry["generation"]) == current["generation"],
                    f"{name} does not cite its current grammar snapshot",
                )
                if entry["verified"]:
                    bindings[name] = current
                else:
                    # A stop while staging can precede publication of source.pb.
                    with directory(name, run) as owner:
                        try:
                            source = snapshot_hash(owner, "source.pb")
                        except FileNotFoundError:
                            require(
                                entry.get("stop")
                                in ("production_deadline", "memory_limit"),
                                f"missing staged source for {name}",
                            )
                        else:
                            require(
                                source == current["source_sha256"],
                                f"stale source for {name}",
                            )
            if entry["verified"]:
                verified[name] = entry
    require(
        len(cursors.scores) == cursors.count and cursors.profile is None,
        "missing cursor initialization",
    )
    cursors.finish(summary)
    if reconnect.enabled:
        require(reconnect.terminal is None, "missing TBR proposal profile")
    if budget:
        budget.finish(summary)
    if "grammar" in summary:
        require(
            snapshot_fields(summary["grammar"]) == current,
            "RESULT.json differs from the last grammar commit",
        )
    else:
        require(current is None, "missing final grammar snapshot")
    require(
        set(names) == verified.keys(),
        "verified proofs differ between RESULT.json and LEDGER.jsonl",
    )
    return summary, verified, bindings, len(snapshots), shared


def fields(path, command):
    # Match the native verifier's LF framing and exact three token blanks.
    # Python's generic splitlines and split accept additional separators.
    result = None
    with path.open("rb") as stream:
        for raw in stream:
            line = raw.removesuffix(b"\n").strip(b" \t\r")
            if not line.startswith(command) or line[
                len(command) : len(command) + 1
            ] not in (b" ", b"\t", b"\r"):
                continue
            tokens = re.split(rb"[ \t\r]+", line)
            if tokens[:2] == [command, b"S"]:
                require(result is None, f"multiple {command.decode()} headers for S")
                result = unique(
                    token.decode("ascii").split("=", 1) for token in tokens[2:]
                )
    require(result is not None, f"missing {command.decode()} header for S")
    return result


def native(folder, options, witness=False, census_work=None):
    args = "S,W" if witness else "S"
    command = b"topology_certify" if census_work is not None else b"topology_verify"
    script = 'load(S,"source.pb");\n'
    if witness:
        script += 'load(W,"witness.pb");\n'
    if census_work is not None:
        script += (
            f"topology_certify(S,{census_work},{options.bytes},{options.millis});\n"
        )
    else:
        script += f'topology_verify({args},"proof.txt",{options.work},{options.bytes},{options.millis});\n'
    (folder / "check.l3").write_text(script, encoding="ascii")
    output = folder / "output.txt"
    with output.open("wb") as stream:
        completed = subprocess.run(
            [options.larch3, "--script-mode", "submission", "--script", "check.l3"],
            cwd=folder,
            stdin=subprocess.DEVNULL,
            stdout=stream,
            stderr=subprocess.PIPE,
            timeout=30 + options.millis / 1000,
            check=False,
        )
    require(
        completed.returncode == 0,
        f"{command.decode()} failed in {folder.name}: {completed.stderr[:300]!r}",
    )
    result = fields(output, command)
    require(result["accepted"] == "1", f"{command.decode()} rejected {folder.name}")
    return result


def provenance(header):
    require(
        header["scope"] == SCOPE and header["scoring"] == SCORING,
        "unsupported proof scope or scoring",
    )
    require(header["identity_available"] == "1", "source identity unavailable")
    return identity(header)


def joint_verify(folder, options, *command):
    completed = subprocess.run(
        [
            options.larch3,
            "joint",
            *command,
            str(options.work),
            str(options.bytes),
            str(options.millis),
        ],
        cwd=folder,
        stdin=subprocess.DEVNULL,
        capture_output=True,
        timeout=30 + options.millis / 1000,
        check=False,
    )
    require(
        completed.returncode == 0,
        f"{command[0]} failed in {folder.name}: {completed.stderr[:300]!r}",
    )
    return completed.stdout


def replay_quartet(folder, entry, prior, options):
    raw = joint_verify(folder, options, "--verify-quartet", ".", QUARTET_FILE)
    # Resource stops can also exit successfully. Require a verified check
    # of this staged sidecar, never a new certificate from discovery.
    match = re.fullmatch(
        rb"quartet status=verified published=0 stop=none((?: [a-z_]+=[0-9]+)+)\n", raw
    )
    require(match, f"unresolved quartet replay in {folder.name}")
    fields = unique(token.split("=") for token in match[1].decode("ascii").split())
    values = {key: unsigned(int(value)) for key, value in fields.items()}
    quartet = unsigned(entry["quartet_lower"])
    require(
        values["prior"] == prior
        and values["quartet"] == quartet
        and values["lower"] == max(prior, quartet)
        and 4 <= values["tips"] <= 7
        and values["denominator"] > 0
        and values["candidate_bytes"] == (folder / QUARTET_FILE).stat().st_size,
        f"inconsistent quartet replay in {folder.name}",
    )
    return values["lower"]


def replay_g4(folder, entry, pins, options):
    """G4 v1 is a separate receipt family from topology_verify v1."""
    name = folder.name
    require(unsigned(entry["version"]) == 1, f"invalid G4 version in {name}")
    method = entry["method"]
    require(method in ("shape", "coverage"), f"invalid G4 method in {name}")
    checked = metadata(joint_verify(folder, options, "--verify-g4", "."))
    require(
        checked["format"] == "g4-v1" and checked["method"] == method,
        f"{name} disagrees with the G4 ledger method",
    )
    require(identity(checked) == pins, f"wrong source identity in {name}")
    lower = unsigned(checked["lower_bound"])
    upper = score(checked["upper_bound"])
    ua = score(checked["actual_ua"])
    if method == "shape":
        require(upper is None and ua is None, f"unexpected attainment in {name}")
    else:
        require(
            upper == lower and ua is not None and ua <= upper,
            f"missing or inconsistent G4 coverage attainment in {name}",
        )
    result = {"format": entry["format"], "method": method, "proof_version": 1}
    if entry["format"] == QUARTET_FORMAT:
        checked["lower_bound"] = replay_quartet(folder, entry, lower, options)
        result.update(prior_lower=lower, quartet_lower=entry["quartet_lower"])
    for key in ("lower_bound", "upper_bound", "actual_ua"):
        require(
            score(entry[key]) == checked[key], f"{name} differs from the ledger's {key}"
        )
        result[key] = checked[key]
    return result


def replay_proof(run, name, entry, pins, options, snapshot=None):
    with directory(name, run) as owner, tempfile.TemporaryDirectory() as tmp:
        folder = Path(tmp) / name
        folder.mkdir()
        g4 = entry.get("format") in G4_FORMATS
        source = stage(owner, folder / "source.pb", limit=COMMIT_BYTES if g4 else None)
        if snapshot:
            require(
                source == snapshot["source_sha256"],
                f"{name} source differs from its grammar snapshot",
            )
        if g4:
            require_absent(owner, "witness.pb", f"unexpected G4 witness in {name}")
            witness = None
        else:
            witness = stage(owner, folder / "witness.pb", optional=True)
        proof = stage(owner, folder / "proof.txt", limit=16384 if g4 else None)
        details = {
            "dir": name,
            "source_file_sha256": source,
            "witness_file_sha256": witness,
            "proof_sha256": proof,
        }
        if entry.get("format") == QUARTET_FORMAT:
            details["quartet_sha256"] = stage(
                owner, folder / QUARTET_FILE, limit=QUARTET_BYTES
            )
        else:
            require_absent(owner, QUARTET_FILE, f"unexpected quartet in {name}")
        if snapshot:
            details["snapshot"] = snapshot["snapshot"]
            details["commit_sha256"] = snapshot["commit_sha256"]
        if g4:
            require(
                entry["reason"] == "prior" or snapshot is not None,
                f"missing G4 grammar binding in {name}",
            )
            details.update(replay_g4(folder, entry, pins, options))
            return details
        header = fields(folder / "proof.txt", b"topology_certify")
        if entry.get("compact_status") == "compact":
            require(witness is not None, "missing compact proof witness")
            check_compact_header(header)
        require(provenance(header) == pins, f"wrong source identity in {name}")
        checked = native(folder, options, witness=witness is not None)
        require(
            checked["status"] == "verified" and checked["stop"] == "none",
            f"unresolved proof {name}",
        )
        for key in (
            "proof_version",
            "lower_available",
            "upper_available",
            "lower_bound",
            "upper_bound",
            "ua_available",
            "actual_ua",
            "globally_optimal",
        ):
            require(checked[key] == header[key], f"{name} replay disagrees with {key}")
        version = int(checked["proof_version"])
        if "version" in entry:
            require(
                score(entry["version"]) == version,
                f"{name} differs from the ledger's proof version",
            )
        details["proof_version"] = version
        for side in ("lower", "upper"):
            key = side + "_bound"
            value = int(checked[key]) if checked[side + "_available"] == "1" else None
            require(
                score(entry[key]) == value, f"{name} differs from the ledger's {key}"
            )
            details[key] = value
        return details


def check_best(run, root, summary, pins, options):
    """Reprofile the exported literal without using it to tighten the interval."""
    best = summary["best_checked"]
    # Older absolute paths can refer to a machine that no longer exists.
    # Never open filenames supplied by the run, including absolute paths.
    require(
        isinstance(best["path"], str) and Path(best["path"]).name == "witness.pb",
        "unexpected exported witness name",
    )
    digest = stage(run, root / "witness.pb", limit=COMMIT_BYTES)
    # The standard profiler counts the literal edge differences. A separate
    # certification could find a better attainment on the very same input.
    command = [
        options.larch3,
        "joint",
        "--source",
        "witness.pb",
        "--out",
        "profile",
        "--rounds",
        "0",
        "--proof-candidates",
        "0",
        "--proof-work",
        "1",
        "--verify-work",
        "1",
        "--seconds",
        str(max(1, (options.millis + 999) // 1000)),
        "--memory-mib",
        str(max(1024, (options.bytes >> 20) + 640)),
    ]
    job = subprocess.run(
        command,
        cwd=root,
        stdin=subprocess.DEVNULL,
        stdout=subprocess.DEVNULL,
        stderr=subprocess.PIPE,
        timeout=30 + options.millis / 1000,
        check=False,
    )
    require(job.returncode in (0, 3), f"literal profiling failed: {job.stderr[:300]!r}")
    profile = metadata((root / "profile" / "RESULT.json").read_bytes())
    require(identity(profile) == pins, "exported witness has a different identity")
    actual = profile["best_checked"]
    for key in ("TOTAL", "actual_UA"):
        require(
            unsigned(best[key]) == actual[key], f"exported witness differs in {key}"
        )
    require(
        best["literal_sha256"] == actual["literal_sha256"],
        "exported witness has a different literal pin",
    )
    return {
        "file_sha256": digest,
        "literal_sha256": actual["literal_sha256"],
        "TOTAL": actual["TOTAL"],
        "actual_UA": actual["actual_UA"],
    }


def replay(options):
    with directory(options.run) as run, tempfile.TemporaryDirectory() as tmp:
        summary, verified, bindings, commits, shared = records(run)
        pins = identity(summary)
        root = Path(tmp)
        source = stage(run, root / "source.pb")
        checked = [
            replay_proof(run, name, verified[name], pins, options, bindings.get(name))
            for name in summary["proofs"]
        ]
        if not any(proof["source_file_sha256"] == source for proof in checked):
            # Imported proofs can certify the same samples on different trees.
            # In that case bind the run's source independently. Only the intake
            # digests are used, so try a modest work limit before the full one.
            initial = min(options.work, 100_000_000)
            census = native(root, options, census_work=initial)
            if census["identity_available"] != "1" and initial < options.work:
                census = native(root, options, census_work=options.work)
            require(provenance(census) == pins, "run source identity differs")
        if shared:
            best = check_best(run, root, summary, pins, options)

    lo = max(
        (x["lower_bound"] for x in checked if x["lower_bound"] is not None),
        default=None,
    )
    hi = min(
        (x["upper_bound"] for x in checked if x["upper_bound"] is not None),
        default=None,
    )
    gap = hi - lo if lo is not None and hi is not None else None
    require(gap is None or gap >= 0, "verified endpoints contradict each other")
    status = "unresolved" if gap is None else "optimal" if gap == 0 else "bounded"
    for key, value in (("lower_bound", lo), ("upper_bound", hi), ("gap", gap)):
        require(
            score(summary[key]) == value, f"RESULT.json disagrees with replayed {key}"
        )
    for side, endpoint in (("lower", lo), ("upper", hi)):
        if side + "_proof" in summary:
            owner = proof_name(summary[side + "_proof"])
            require(
                endpoint is not None
                and owner in verified
                and verified[owner][side + "_bound"] == endpoint,
                f"RESULT.json cites the wrong {side} proof",
            )
    require(summary["status"] == status, "RESULT.json disagrees with replayed status")
    require(
        summary["globally_optimal"] is (gap == 0),
        "RESULT.json disagrees with replayed optimality",
    )
    result = {
        "status": status,
        "lower_bound": lo,
        "upper_bound": hi,
        "gap": gap,
        "globally_optimal": gap == 0,
        "proofs": len(checked),
        "scope": SCOPE,
        "scoring": SCORING,
        "observations_sha256": pins[0],
        "reference_sha256": pins[1],
        "source_file_sha256": source,
        "evidence": checked,
    }
    if shared:
        require(lo is None or lo <= best["TOTAL"], "lower bound exceeds exported TREE")
        if "witness_gap" in summary:
            require(
                score(summary["witness_gap"])
                == (None if hi is None else max(0, best["TOTAL"] - hi)),
                "RESULT.json differs from exported TREE gap",
            )
        result["best_checked"] = best
        result["grammar_commits"] = commits
        if commits:
            result["grammar"] = snapshot_fields(summary["grammar"])
            require(
                best["TOTAL"] <= result["grammar"]["total"],
                "exported TREE exceeds the committed witness",
            )
    return result


def limit(value):
    value = int(value)
    if not 0 < value < MAX_UINT:
        raise argparse.ArgumentTypeError("expected a positive finite integer limit")
    return value


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("run", type=Path, help="joint run directory")
    parser.add_argument("--larch3", default="larch3", help="trusted Larch3 executable")
    parser.add_argument(
        "--work", type=limit, default=120_000_000_000, help="work limit per replay"
    )
    parser.add_argument(
        "--bytes", type=limit, default=4 << 30, help="scratch bytes per replay"
    )
    parser.add_argument(
        "--millis", type=limit, default=120_000, help="milliseconds per replay"
    )
    options = parser.parse_args()
    binary = shutil.which(options.larch3)
    if not binary:
        parser.error("pass --larch3 with the path to a trusted executable")
    options.larch3 = str(Path(binary).resolve())
    try:
        print(json.dumps(replay(options), sort_keys=True))
    except (
        OSError,
        ValueError,
        KeyError,
        TypeError,
        OverflowError,
        RecursionError,
        subprocess.TimeoutExpired,
    ) as exc:
        print(f"joint replay failed: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
