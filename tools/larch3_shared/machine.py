"""Bounded client for the Larch3 machine-session protocol."""

from dataclasses import asdict, dataclass
import hashlib
import json
import math
import os
from pathlib import Path
import re
import selectors
import signal
import subprocess
from threading import Lock
from time import monotonic, monotonic_ns, sleep


_U64 = (1 << 64) - 1
_HEADER_LIMIT = 512
_READ_CHUNK = 65536
_READY = re.compile(rb"session protocol=1 max_source_bytes=([0-9]+) max_commands=([0-9]+) "
                    rb"data_chunk_bytes=4096 id_rule=increasing\n")
_DATA = re.compile(rb"data ([0-9]+) ([0-9]+)\n")
_DONE = re.compile(rb"done id=([0-9]+) ok=([01]) fatal=([01]) committed_commands=([0-9]+) "
                    rb"code=([0-9]+) offset=([0-9]+) quit=([01]) phase=([a-z_]+)\n")
_PHASES = {"complete", "id", "begin", "append", "refine", "output_setup", "dispatch", "header", "payload"}


class MachineError(RuntimeError):
    """Transport failure. The request effect is indeterminate if a request was sent."""

    def __init__(self, message, receipt=None):
        super().__init__(message)
        self.receipt = receipt


@dataclass(frozen=True)
class MachineResponse:
    request_id: int
    ok: bool
    fatal: bool
    committed: int
    code: int
    offset: int
    quit: bool
    phase: str
    output: str
    receipt: Path

    @property
    def committed_commands(self):
        return self.committed


def _write_json(path, value):
    with path.open("x", encoding="utf-8") as stream:
        json.dump(value, stream, indent=2, allow_nan=False)
        stream.write("\n")


def _positive_seconds(value):
    if not math.isfinite(value) or value <= 0:
        raise ValueError("machine-session timeout must be finite and positive")
    return value


class MachineSession:
    """A single-writer owner transport with an independently bounded host watchdog."""

    def __init__(self, binary, directory, *, cpus, options=None, timeout=30.0,
                 max_response=16 << 20, max_request=1 << 20, memory_bytes=None):
        self.binary = Path(binary).resolve(strict=True)
        self.directory = Path(directory).resolve()
        self.cpus = tuple(cpus)
        if (not self.cpus or len(set(self.cpus)) != len(self.cpus) or
                not set(self.cpus) <= os.sched_getaffinity(0)):
            raise ValueError("invalid machine-session CPU assignment")
        self.timeout = _positive_seconds(timeout)
        if type(max_response) is not int or max_response < 1 or type(max_request) is not int or max_request < 1:
            raise ValueError("machine-session byte bounds must be positive integers")
        if memory_bytes is not None and (type(memory_bytes) is not int or not 0 < memory_bytes < _U64):
            raise ValueError("machine-session address-space limit must be a positive finite byte count")
        self.memory_bytes = memory_bytes
        self.max_response, self.max_request = max_response, max_request
        options = {"workers": 1, **(options or {})}
        if type(options["workers"]) is not int or not 1 <= options["workers"] <= len(self.cpus):
            raise ValueError("machine-session workers exceed CPU assignment")
        self.argv = ["taskset", "-c", ",".join(map(str, self.cpus))]
        if memory_bytes is not None:
            self.argv.extend(("prlimit", f"--as={memory_bytes}", "--"))
        self.argv.extend((str(self.binary), "--machine-session"))
        for name, value in options.items():
            if not re.fullmatch(r"[a-z][a-z0-9-]*", name):
                raise ValueError(f"invalid machine-session option name {name!r}")
            self.argv.extend((f"--{name}", str(value)))
        self.receipt = self.directory / "SESSION.json"
        self.process = None
        self._child = None
        self._selector = None
        self._wire = None
        self._started_ns = None
        self._request_id = 0
        self._ready = None
        self._buffer = bytearray()
        self._requests = []
        self._lock = Lock()
        self._closed = self._poisoned = self._ended = False

    def __enter__(self):
        if self._started_ns is not None or self._closed:
            raise ValueError("machine-session instance cannot be opened twice")
        self.directory.mkdir(parents=True, exist_ok=True)
        plan = self.directory / "PLAN.json"
        with self.binary.open("rb") as binary:
            pin = {"path": str(self.binary), "bytes": os.fstat(binary.fileno()).st_size,
                   "sha256": hashlib.file_digest(binary, "sha256").hexdigest()}
        _write_json(plan, {"argv": self.argv, "cpus": self.cpus, "timeout_s": self.timeout,
                           "max_response_bytes": self.max_response, "max_request_bytes": self.max_request,
                           "host_memory_bytes": self.memory_bytes,
                           "binary": pin})
        self._started_ns = monotonic_ns()
        deadline = monotonic() + self.timeout
        try:
            self._wire = (self.directory / "stdout.frames").open("xb")
            with (self.directory / "stderr").open("xb") as err:
                self._child = subprocess.Popen(self.argv, cwd=self.directory, stdin=subprocess.PIPE,
                                               stdout=subprocess.PIPE, stderr=err, bufsize=0,
                                               start_new_session=True)
            os.set_blocking(self._child.stdin.fileno(), False)
            os.set_blocking(self._child.stdout.fileno(), False)
            self._selector = selectors.DefaultSelector()
            self._selector.register(self._child.stdout, selectors.EVENT_READ)
            line = self._line(deadline)
            match = _READY.fullmatch(line)
            if match is None:
                raise MachineError(f"invalid Larch3 readiness record {line!r}")
            self._ready = tuple(map(int, match.groups()))
            if any(n < 1 or n > _U64 for n in self._ready):
                raise MachineError("invalid Larch3 readiness limits")
        except BaseException:
            self._poisoned = True
            self.close()
            raise
        return self

    def _remaining(self, deadline):
        remaining = deadline - monotonic()
        if remaining <= 0:
            raise MachineError("machine-session I/O deadline expired")
        return remaining

    def _pump(self, deadline):
        for key, event in self._selector.select(self._remaining(deadline)):
            if event == selectors.EVENT_READ:
                try:
                    chunk = os.read(key.fd, _READ_CHUNK)
                except BlockingIOError:
                    continue
                if not chunk:
                    raise MachineError("Larch3 closed stdout before a complete response")
                self._wire.write(chunk)
                self._buffer.extend(chunk)
                if len(self._buffer) > _READ_CHUNK + 4096:
                    raise MachineError("unconsumed machine-session stream exceeds its buffer bound")

    def _take(self, count, deadline):
        while len(self._buffer) < count:
            self._pump(deadline)
        data = self._buffer[:count]
        del self._buffer[:count]
        return bytes(data)

    def _line(self, deadline):
        while True:
            self._remaining(deadline)
            offset = self._buffer.find(b"\n", 0, _HEADER_LIMIT)
            if offset >= 0:
                return self._take(offset + 1, deadline)
            if len(self._buffer) >= _HEADER_LIMIT:
                raise MachineError("overlong machine-session control record")
            self._pump(deadline)

    def _send(self, packet, deadline):
        stdin = self._child.stdin
        cursor = memoryview(packet)
        self._selector.register(stdin, selectors.EVENT_WRITE)
        try:
            while cursor:
                self._remaining(deadline)
                try:
                    written = os.write(stdin.fileno(), cursor)
                except BlockingIOError:
                    self._pump(deadline)
                else:
                    if written <= 0:
                        raise MachineError("Larch3 accepted no request bytes")
                    cursor = cursor[written:]
        finally:
            self._selector.unregister(stdin)

    def _payload(self, commands):
        source_limit, command_limit = self._ready
        source_limit = min(self.max_request, source_limit)
        commands = (commands,) if isinstance(commands, str) else commands
        data = bytearray()
        for index, command in enumerate(commands):
            if index >= command_limit or len(command) > source_limit - len(data):
                raise ValueError("machine-session request exceeds negotiated bounds")
            data.extend(command.encode("utf-8"))
            if not data.endswith(b"\n"):
                data.append(10)
            if len(data) > source_limit:
                raise ValueError("machine-session request exceeds negotiated bytes")
        return bytes(data or b"\n")

    def _receive(self, identity, deadline, output, receipt):
        body = bytearray()
        while True:
            line = self._line(deadline)
            match = _DATA.fullmatch(line)
            if match:
                request_id, count = map(int, match.groups())
                if request_id != identity or not 1 <= count <= 4096 or len(body) + count > self.max_response:
                    raise MachineError("machine-session data frame exceeds its request or response bounds")
                chunk = self._take(count, deadline)
                output.write(chunk)
                body.extend(chunk)
                continue
            match = _DONE.fullmatch(line)
            if match is None:
                raise MachineError(f"unexpected machine-session control record {line!r}")
            fields = match.groups()
            request_id, ok, fatal, committed, code, offset, quit_session = map(int, fields[:7])
            phase = fields[7].decode("ascii")
            if (request_id != identity or phase not in _PHASES or max(committed, code, offset) > _U64 or
                    (ok and (fatal or code or offset or phase != "complete")) or
                    (not ok and not code)):
                raise MachineError("invalid machine-session completion record")
            return MachineResponse(request_id, bool(ok), bool(fatal), committed, code, offset,
                                   bool(quit_session), phase, body.decode("utf-8", "surrogateescape"), receipt)

    def request(self, commands, *, timeout=None):
        if not self._lock.acquire(blocking=False):
            raise ValueError("machine-session already has an in-flight request")
        try:
            return self._request(commands, self.timeout if timeout is None else _positive_seconds(timeout))
        finally:
            self._lock.release()

    def _request(self, commands, timeout):
        if self._closed or self._poisoned or self._ended or self._ready is None or self._request_id > _U64:
            raise MachineError("machine-session is unavailable")
        payload = self._payload(commands)
        identity = self._request_id
        self._request_id += 1
        prefix = self.directory / f"{identity:04d}"
        packet = f"request {identity} {len(payload)}\n".encode("ascii") + payload
        request_path, output_path, receipt = (prefix.with_suffix(ext) for ext in (".request", ".output", ".json"))
        with request_path.open("xb") as request:
            request.write(packet)
        deadline = monotonic() + timeout
        started = monotonic_ns()
        wire_start = self._wire.tell() - len(self._buffer)
        result = None
        error = None
        sent = False
        try:
            with output_path.open("xb") as output:
                self._send(packet, deadline)
                sent = True
                result = self._receive(identity, deadline, output, receipt)
                self._ended = result.fatal or result.quit
        except BaseException as exc:
            self._poisoned = True
            error = exc
        ended = monotonic_ns()
        summary = asdict(result) if result is not None else {"request_id": identity}
        summary.pop("output", None)
        summary.pop("receipt", None)
        summary.update({"status": "indeterminate" if error else "complete" if result.ok else "native_error",
                        "error": str(error) if error else None, "timeout_s": timeout, "request_fully_sent": sent,
                        "request": str(request_path), "output": str(output_path),
                        "wire_offset_start": wire_start,
                        "wire_offset_end": self._wire.tell() - (0 if error else len(self._buffer)),
                        "start_monotonic_ns": started, "end_monotonic_ns": ended})
        try:
            self._wire.flush()
            _write_json(receipt, summary)
        except OSError as exc:
            self._poisoned = True
            raise MachineError("machine-session request evidence could not be saved") from exc
        self._requests.append(str(receipt))
        if error:
            if isinstance(error, (OSError, MachineError)):
                raise MachineError(str(error), receipt) from error
            raise error
        return result

    def _wait(self, seconds):
        deadline = monotonic() + seconds
        while True:
            pid, status, usage = os.wait4(self._child.pid, os.WNOHANG)
            if pid:
                return status, usage
            if monotonic() >= deadline:
                return None
            sleep(0.01)

    def _stop(self, sig):
        try:
            os.killpg(self._child.pid, sig)
        except ProcessLookupError:
            pass

    def close(self):
        if not self._lock.acquire(blocking=False):
            raise ValueError("cannot close a machine-session with an in-flight request")
        try:
            return self._close()
        finally:
            self._lock.release()

    def _close(self):
        if self._closed:
            return self.receipt if self._started_ns is not None else None
        self._closed = True
        if self._child is not None:
            self._child.stdin.close()
            waited = self._wait(0.1 if self._poisoned else 1.0)
            if waited is None:
                self._stop(signal.SIGTERM)
                waited = self._wait(1.0)
            if waited is None:
                self._stop(signal.SIGKILL)
                _, status, usage = os.wait4(self._child.pid, 0)
            else:
                status, usage = waited
            self._child.returncode = os.waitstatus_to_exitcode(status)
            ended = monotonic_ns()
            self.process = {"returncode": self._child.returncode, "start_monotonic_ns": self._started_ns,
                            "end_monotonic_ns": ended, "wall_s": (ended - self._started_ns) / 1e9,
                            "user_s": usage.ru_utime, "system_s": usage.ru_stime,
                            "peak_rss_kib": usage.ru_maxrss}
            if self._wire is not None:
                while True:
                    try:
                        chunk = os.read(self._child.stdout.fileno(), _READ_CHUNK)
                    except BlockingIOError:
                        break
                    if not chunk:
                        break
                    self._wire.write(chunk)
            self._child.stdout.close()
        if self._selector is not None:
            self._selector.close()
        if self._wire is not None:
            self._wire.close()
        if self._started_ns is not None:
            _write_json(self.receipt, {"plan": str(self.directory / "PLAN.json"), "requests": self._requests,
                                      "stdout": str(self.directory / "stdout.frames"),
                                      "stderr": str(self.directory / "stderr"), "process": self.process,
                                      "ready": self._ready, "poisoned": self._poisoned})
            return self.receipt
        return None

    def __exit__(self, *_):
        self.close()
