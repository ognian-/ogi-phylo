#!/usr/bin/env python3
"""Independent machine-session consumer controls; Root alone runs the executable."""
import argparse
import hashlib
import io
import json
import os
from pathlib import Path
import re
import selectors
import signal
import subprocess
import sys
import time

U64 = (1 << 64) - 1
CONTROL_LIMIT = 512
RESPONSE_LIMIT = 16 << 20
READY = re.compile(rb"session protocol=1 max_source_bytes=([0-9]+) max_commands=([0-9]+) data_chunk_bytes=4096 id_rule=increasing\n")
DATA = re.compile(rb"data ([0-9]+) ([0-9]+)\n")
DONE = re.compile(rb"done id=([0-9]+) ok=([01]) fatal=([01]) committed_commands=([0-9]+) code=([0-9]+) offset=([0-9]+) quit=([01]) phase=([a-z_]+)\n")
FATAL = re.compile(rb"fatal code=([0-9]+) offset=([0-9]+) phase=([a-z_]+)\n")
PHASES = {"complete", "id", "begin", "append", "refine", "output_setup", "dispatch", "header", "payload"}
_launching = False
_cleaning = False
_deferred_signal = None


class Failure(RuntimeError):
    pass


def require(condition, message):
    if not condition:
        raise Failure(message)


def interrupted(number, _frame):
    global _deferred_signal
    if _launching or _cleaning:
        _deferred_signal = number
    else:
        raise Failure("interrupted by signal %d" % number)


def response(read_line, read_exact, request_id):
    """Interpret control lines only BETWEEN exact-sized data bodies."""
    body = bytearray()
    frames = 0
    while True:
        line = read_line()
        match = DATA.fullmatch(line)
        if match:
            identity, count = map(int, match.groups())
            require(identity == request_id and 1 <= count <= 4096, "invalid data header")
            require(len(body) + count <= RESPONSE_LIMIT, "host response safety bound exceeded")
            body.extend(read_exact(count))
            frames += 1
            continue
        match = DONE.fullmatch(line)
        require(match is not None, "expected data/done control line, got %r" % line)
        values = match.groups()
        record = dict(zip(("id", "ok", "fatal", "committed", "code", "offset", "quit"), map(int, values[:7])))
        record["phase"] = values[7].decode("ascii")
        require(record["id"] == request_id and record["id"] <= U64, "completion ID mismatch")
        require(record["committed"] <= U64 and record["offset"] <= U64 and 0 <= record["code"] <= 6, "invalid completion integer")
        require(record["phase"] in PHASES, "unknown completion phase")
        return record, bytes(body), frames


def done(result, *, ok, committed, phase=None, fatal=False, quit=False):
    record, body, _frames = result
    require(record["ok"] == int(ok) and record["fatal"] == int(fatal), "wrong success/fatal: %r" % record)
    require(record["committed"] == committed and record["quit"] == int(quit), "wrong request prefix/quit: %r" % record)
    if ok:
        require(record["code"] == 0 and record["offset"] == 0 and record["phase"] == "complete", "success error fields: %r" % record)
    else:
        require(record["code"] != 0, "failure without error code")
    if phase is not None:
        require(record["phase"] == phase, "wrong failure phase: %r" % record)
    return body


def quoted(path):
    value = os.fspath(path)
    require(not any(c in value for c in ('"', "\\", "\n", "\r", "\x00")), "test path requires unsupported quoting")
    return '"' + value + '"'


class Session:
    def __init__(self, context, name, extra=(), *, machine=True):
        self.context, self.name = context, name
        self.command = [context.executable, *(["--machine-session"] if machine else []), "--workers", "1", *map(str, extra)]
        self.p = None
        self.selector = selectors.DefaultSelector()
        self.buffer = bytearray()
        self.eof = {"stdout": False, "stderr": False}
        self.logs = {}
        self.events = []
        self.closed_input = False

    def __enter__(self):
        global _launching, _deferred_signal
        try:
            for stream in ("stdout", "stderr"):
                self.logs[stream] = open(self.context.directory / (self.name + "." + stream), "xb")
            _launching = True
            try:
                self.p = subprocess.Popen(self.command, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                          stderr=subprocess.PIPE, bufsize=0, start_new_session=True)
            finally:
                _launching = False
            if _deferred_signal is not None:
                number, _deferred_signal = _deferred_signal, None
                raise Failure("interrupted during spawn by signal %d" % number)
            for label in ("stdin", "stdout", "stderr"):
                os.set_blocking(getattr(self.p, label).fileno(), False)
            self.selector.register(self.p.stdout, selectors.EVENT_READ, "stdout")
            self.selector.register(self.p.stderr, selectors.EVENT_READ, "stderr")
            return self
        except BaseException:
            self.cleanup()
            raise

    def deadline(self):
        return time.monotonic() + self.context.timeout

    @staticmethod
    def remaining(end):
        left = end - time.monotonic()
        require(left > 0, "host I/O deadline expired")
        return left

    def pump(self, end, writing=False):
        if writing:
            self.selector.register(self.p.stdin, selectors.EVENT_WRITE, "stdin")
        try:
            events = self.selector.select(self.remaining(end))
            require(events, "host selector deadline expired")
            for key, _mask in events:
                label = key.data
                if label == "stdin":
                    continue
                try:
                    chunk = os.read(key.fd, 65536)
                except BlockingIOError:
                    continue
                if not chunk:
                    self.eof[label] = True
                    self.selector.unregister(key.fileobj)
                else:
                    self.logs[label].write(chunk)
                    if label == "stdout":
                        self.buffer.extend(chunk)
                        require(len(self.buffer) <= RESPONSE_LIMIT + CONTROL_LIMIT, "unconsumed stdout safety bound")
        finally:
            if writing:
                self.selector.unregister(self.p.stdin)

    def write(self, data, end=None, fragmented=False):
        require(not self.closed_input, "write after input close")
        end = self.deadline() if end is None else end
        sizes = (1, 2, 1, 3, 5, 8, 13) if fragmented else (len(data) or 1,)
        at = step = 0
        while at < len(data):
            stop = min(len(data), at + sizes[step % len(sizes)])
            while at < stop:
                try:
                    count = os.write(self.p.stdin.fileno(), data[at:stop])
                    require(count > 0, "zero stdin write")
                    at += count
                except BlockingIOError:
                    self.pump(end, writing=True)
            step += 1

    def exact(self, count, end):
        while len(self.buffer) < count:
            require(not self.eof["stdout"], "truncated frame body")
            self.pump(end)
        value = bytes(self.buffer[:count])
        del self.buffer[:count]
        return value

    def line(self, end):
        while True:
            at = self.buffer.find(b"\n")
            if at >= 0:
                require(at + 1 <= CONTROL_LIMIT, "overlong response control line")
                return self.exact(at + 1, end)
            require(len(self.buffer) < CONTROL_LIMIT and not self.eof["stdout"], "truncated/overlong control line")
            self.pump(end)

    def ready(self):
        line = self.line(self.deadline())
        match = READY.fullmatch(line)
        require(match is not None, "missing readiness: %r" % line)
        source, commands = map(int, match.groups())
        require(0 < source <= U64 and 0 < commands <= (1 << 32)-1, "invalid advertised limits")
        self.events.append({"ready_source": source, "ready_commands": commands})
        return source, commands

    def receive(self, request_id, end=None):
        end = self.deadline() if end is None else end
        result = response(lambda: self.line(end), lambda n: self.exact(n, end), request_id)
        record, body, frames = result
        self.events.append({**record, "data_bytes": len(body), "frames": frames,
                            "data_sha256": hashlib.sha256(body).hexdigest()})
        return result

    def request(self, request_id, payload, fragmented=False):
        require(0 <= request_id <= U64 and isinstance(payload, bytes), "invalid authored request")
        end = self.deadline()
        self.write(("request %d %d\n" % (request_id, len(payload))).encode("ascii") + payload, end, fragmented)
        return self.receive(request_id, end)

    def close_input(self):
        if not self.closed_input:
            self.closed_input = True
            try:
                self.p.stdin.close()
            except BrokenPipeError:
                pass

    def finish(self, expected="zero"):
        self.close_input()
        end = self.deadline()
        while not all(self.eof.values()):
            self.pump(end)
        try:
            code = self.p.wait(timeout=self.remaining(end))
        except subprocess.TimeoutExpired as error:
            raise Failure("child exit deadline expired") from error
        require(not self.buffer, "trailing stdout/duplicate completion")
        if expected == "zero":
            require(code == 0, "expected clean exit, got %d" % code)
        elif expected == "positive":
            require(code > 0, "expected controlled nonzero exit, got %d" % code)
        else:
            require(code > 0 or code == -signal.SIGPIPE, "unexpected broken-output termination %d" % code)
        self.events.append({"exit": code})
        return code

    def unframed_refusal(self, payload=b"request 0 6\nquit;\n"):
        try:
            self.write(payload)
        except BrokenPipeError:
            pass
        self.close_input()
        end = self.deadline()
        while not all(self.eof.values()):
            self.pump(end)
        output = bytes(self.buffer)
        self.buffer.clear()
        require(not any(READY.fullmatch(line) for line in output.splitlines(keepends=True)), "excluded/invalid CLI entered a session")
        self.finish("positive")

    def legacy_success(self, payload):
        try:
            self.write(payload)
        except BrokenPipeError:
            pass
        self.close_input()
        end = self.deadline()
        while not all(self.eof.values()):
            self.pump(end)
        output = bytes(self.buffer)
        self.buffer.clear()
        require(not any(READY.fullmatch(line) for line in output.splitlines(keepends=True)), "ordinary CLI unexpectedly entered a session")
        self.events.append({"legacy_output_bytes": len(output), "legacy_output_sha256": hashlib.sha256(output).hexdigest()})
        self.finish("zero")
        return output

    def cleanup(self):
        global _cleaning, _deferred_signal
        _cleaning = True
        try:
            if self.p is not None:
                if self.p.poll() is None:
                    try:
                        os.killpg(self.p.pid, signal.SIGKILL)
                    except ProcessLookupError:
                        pass
                try:
                    self.p.wait(timeout=5)
                except subprocess.TimeoutExpired as error:
                    raise Failure("owned child could not be reaped") from error
                for label in ("stdout", "stderr"):
                    stream = getattr(self.p, label)
                    if stream is not None and not stream.closed:
                        while True:
                            try:
                                chunk = os.read(stream.fileno(), 65536)
                            except BlockingIOError:
                                break
                            if not chunk:
                                break
                            self.logs[label].write(chunk)
                for stream in (self.p.stdin, self.p.stdout, self.p.stderr):
                    if stream is not None and not stream.closed:
                        stream.close()
            self.selector.close()
            for stream in self.logs.values():
                stream.close()
            if self.logs:
                with open(self.context.directory / (self.name + ".json"), "x", encoding="utf-8") as stream:
                    json.dump({"argv": self.command, "events": self.events}, stream, indent=2)
                    stream.write("\n")
        finally:
            _cleaning = False
        if _deferred_signal is not None:
            number, _deferred_signal = _deferred_signal, None
            raise Failure("interrupted during cleanup by signal %d" % number)

    def __exit__(self, *_exception):
        self.cleanup()


def decoder_controls():
    payload = bytes(range(256)) + b"\ndata 9 7\n\x00done id=9 ok=0 fatal=1\nsession protocol=1\n"
    terminal = b"done id=9 ok=1 fatal=0 committed_commands=0 code=0 offset=0 quit=0 phase=complete\n"
    cut = 19
    wire = b"data 9 %d\n" % cut + payload[:cut] + b"data 9 %d\n" % (len(payload)-cut) + payload[cut:] + terminal
    stream = io.BytesIO(wire)
    def exact(n):
        value = stream.read(n)
        require(len(value) == n, "toy truncated body")
        return value
    value = response(stream.readline, exact, 9)
    require(done(value, ok=True, committed=0) == payload and value[2] == 2 and not stream.read(), "literal decoder byte/frame control")
    for bad in (b"data 9 0\n", b"data 9 4097\n", b"data 8 1\nx", b"data 9 2\nx"):
        stream = io.BytesIO(bad)
        try:
            response(stream.readline, exact, 9)
        except Failure:
            pass
        else:
            raise Failure("decoder accepted malformed literal control")


def load_usher(context, name):
    return ("load_usher(%s,%s,%s);\n" % (name, quoted(context.mat), quoted(context.reference))).encode("utf-8")


def save(name, path):
    return ("save(%s,%s);\n" % (name, quoted(path))).encode("utf-8")


def native_load(name, path):
    return ("load(%s,%s);\n" % (name, quoted(path))).encode("utf-8")


def resident(context):
    directory = context.directory
    with Session(context, "resident") as session:
        session.ready()
        require(done(session.request(0, b"objects;\n", True), ok=True, committed=1), "objects emitted no framed data")
        help_body = done(session.request(1, b"help;\n", True), ok=True, committed=1)
        require(help_body.count(b"\n") >= 2, "help did not provide multiline framed data")
        done(session.request(2, load_usher(context, "held"), True), ok=True, committed=1)
        rejected = done(session.request(2, b"drop(held);quit;\n"), ok=False, committed=0, phase="id")
        require(not rejected, "duplicate ID emitted command data")
        done(session.request(3, save("held", directory / "after-duplicate.native.pb")), ok=True, committed=1)
        require(not done(session.request(1, b"drop(held);quit;\n"), ok=False, committed=0, phase="id"), "old ID had effects/data")
        done(session.request(4, save("held", directory / "after-out-of-order.native.pb")), ok=True, committed=1)
        require(not done(session.request(5, b"drop(held);@;\n"), ok=False, committed=0, phase="refine"), "syntax error dispatched its valid prefix")
        done(session.request(5, b"drop(held);\n"), ok=False, committed=0, phase="id")
        done(session.request(6, save("held", directory / "after-syntax.native.pb")), ok=True, committed=1)
        done(session.request(7, b"drop(held"), ok=False, committed=0, phase="refine")
        done(session.request(8, save("held", directory / "after-incomplete.native.pb")), ok=True, committed=1)
        raw = b"drop(held);\n@\x00\xff\x80\nrequest 900 6\nquit;\n"
        require(not done(session.request(9, raw, True), ok=False, committed=0), "arbitrary invalid source dispatched a prefix")
        done(session.request(10, save("held", directory / "after-raw.native.pb")), ok=True, committed=1)
        path = directory / "constant.native.pb"
        declaration = ("const local_path = %s;\n" % quoted(path)).encode("utf-8")
        done(session.request(11, declaration + b"save(held,local_path);\n"), ok=True, committed=1)
        done(session.request(12, b"save(held,local_path);\n"), ok=False, committed=0, phase="refine")
        prefix, suffix = directory / "prefix.native.pb", directory / "unexecuted.native.pb"
        payload = save("held", prefix) + b"drop(held);drop(absent_machine_graph);\n" + native_load("unexecuted", prefix) + save("unexecuted", suffix)
        require(done(session.request(13, payload, True), ok=False, committed=2, phase="dispatch"), "runtime prefix emitted no result rows")
        require(prefix.is_file() and prefix.stat().st_size > 0 and not suffix.exists(), "runtime prefix/suffix file effects")
        done(session.request(13, b"quit;\n"), ok=False, committed=0, phase="id")
        done(session.request(14, save("held", directory / "wrong-rollback.native.pb")), ok=False, committed=0, phase="dispatch")
        done(session.request(15, save("unexecuted", directory / "wrong-suffix.native.pb")), ok=False, committed=0, phase="dispatch")
        done(session.request(16, native_load("recovered", prefix) + b"objects;\n"), ok=True, committed=2)
        final = directory / "resident-final.native.pb"
        done(session.request(17, save("recovered", final) + b"objects;\n"), ok=True, committed=2)
        done(session.request(18, b"quit;@;\n"), ok=False, committed=0, phase="refine")
        done(session.request(19, save("recovered", directory / "after-invalid-quit.native.pb")), ok=True, committed=1)
        never = directory / "after-quit.native.pb"
        done(session.request(U64, b"quit;\n" + save("recovered", never)), ok=True, committed=1, quit=True)
        session.finish()
        require(final.is_file() and final.stat().st_size > 0 and not never.exists(), "quit executed its checked suffix")
    require((directory / "resident.stderr").stat().st_size > 0, "errors were not rendered separately to stderr")
    return final


def fresh(context, saved):
    with Session(context, "fresh") as session:
        session.ready()
        done(session.request(0, native_load("reloaded", saved) + b"stats(reloaded);objects;drop(reloaded);\n", True), ok=True, committed=4)
        body = done(session.request(1, b"objects;\n"), ok=True, committed=1)
        require(b"reloaded" not in body, "dropped graph remained in the new process")
        session.finish()


def boundaries(context):
    with Session(context, "source-boundary", ("--max-source-bytes", 64)) as session:
        source, _ = session.ready()
        require(source == 64, "CLI source limit not advertised")
        done(session.request(0, b"objects;".ljust(63, b" ")), ok=True, committed=1)
        done(session.request(1, b"objects;".ljust(63, b" ") + b"\n"), ok=True, committed=1)
        require(not done(session.request(2, b"objects;".ljust(64, b" ")), ok=False, committed=0), "uncounted parser LF dispatched")
        done(session.request(3, b"objects;\n"), ok=True, committed=1)
        done(session.request(4, b""), ok=True, committed=0)
        session.finish()
    with Session(context, "command-boundary", ("--parser-bytes", 128 << 20)) as session:
        _source, commands = session.ready()
        require(commands == 256, "public default command cap changed")
        require(done(session.request(0, b"objects;\n" * commands), ok=True, committed=commands), "command-boundary output empty")
        over_commands = session.request(1, b"objects;\n" * (commands + 1))
        require(not done(over_commands, ok=False, committed=0), "over-command-cap prefix dispatched")
        require(over_commands[0]["phase"] in ("append", "refine"), "command-cap rejection outside source construction/refinement")
        done(session.request(2, b"objects;\n"), ok=True, committed=1)
        session.finish()


def transport(context):
    with Session(context, "empty-eof") as session:
        session.ready()
        session.finish()
    with Session(context, "leading-zero-header") as session:
        session.ready()
        header = b"request 0 0\n"
        header = b"request " + b"0" * (64-len(header)) + b"0 0\n"
        require(len(header) == 64, "bad authored exact header")
        session.write(header, fragmented=True)
        done(session.receive(0), ok=True, committed=0)
        payload = b"objects;\n"
        session.write(b"request 0001 0009\n" + payload + ("request %d 9\n" % U64).encode("ascii") + payload, fragmented=True)
        done(session.receive(1), ok=True, committed=1)
        done(session.receive(U64), ok=True, committed=1)
        session.finish()
    bad_headers = [b"request -1 0\n", b"request +1 0\n", b"request 0\t0\n", b"request 0 0\r\n", b"request 0 0 \n",
                   b"request 18446744073709551616 0\n", b"request 0 18446744073709551616\n", b"wrong 0 0\n", b"\n",
                   b"request " + b"0" * 53 + b"0 0\n"]
    require(len(bad_headers[-1]) == 65, "bad authored overlong header")
    for number, header in enumerate(bad_headers):
        with Session(context, "header-%02d" % number) as session:
            session.ready()
            session.write(header)
            match = FATAL.fullmatch(session.line(session.deadline()))
            require(match is not None and 0 < int(match[1]) <= 6 and int(match[2]) <= U64 and match[3] == b"header", "malformed header was not fatal/header")
            session.finish("positive")
    with Session(context, "truncated-header") as session:
        session.ready()
        session.write(b"request 7 0")
        session.close_input()
        match = FATAL.fullmatch(session.line(session.deadline()))
        require(match is not None and 0 < int(match[1]) <= 6 and int(match[2]) <= U64 and match[3] == b"header", "truncated header not fatal")
        session.finish("positive")
    with Session(context, "truncated-payload") as session:
        session.ready()
        session.write(b"request 7 9\nobj")
        session.close_input()
        require(not done(session.receive(7), ok=False, fatal=True, committed=0, phase="payload"), "truncated payload dispatched")
        session.finish("positive")
    for number, declared in enumerate((65, U64)):
        with Session(context, "oversized-%d" % number, ("--max-source-bytes", 64)) as session:
            require(session.ready()[0] == 64, "oversize setup")
            session.write(("request 7 %d\n" % declared).encode("ascii"))
            require(not done(session.receive(7), ok=False, fatal=True, committed=0), "oversized declaration dispatched")
            session.finish("positive")


def exclusions(context):
    script = context.directory / "legacy-valid.script"
    with open(script, "xb") as stream:
        stream.write(b"objects;\n")
    prefix = context.directory / "forbidden-capture"
    submission = ("--script", script, "--script-mode", "submission")
    variants = (
        ("script", ("--script", script), False),
        ("lines", ("--script-mode", "lines"), False),
        ("submission", submission, False),
        ("check", (*submission, "--check"), True),
        ("stay", (*submission, "--stay"), False),
        ("capture", ("--spr-publication-prefix", prefix, "--spr-publication-bytes", 8 << 20,
                     "--spr-publication-count", 1), False),
    )
    legacy_stdin = b"objects;\nquit;\n"
    for name, extra, silent in variants:
        # Clash first: the SAME prefix/path is still fresh when used below.
        # A wrong legacy fallback receives valid legacy input and must succeed.
        with Session(context, "excluded-" + name, extra) as session:
            session.unframed_refusal(legacy_stdin)
        if name == "capture":
            require(not list(context.directory.glob("forbidden-capture*")), "capture clash had publication effects")
        with Session(context, "legacy-" + name, extra, machine=False) as session:
            output = session.legacy_success(legacy_stdin)
            require(not output if silent else bool(output), "legacy counterpart output contract: " + name)
    for number, extra in enumerate((("--max-source-bytes", 0), ("--parser-bytes", 0))):
        with Session(context, "excluded-zero-cap-%d" % number, extra) as session:
            session.unframed_refusal()


def tiny_parser_budget(context):
    forbidden = context.directory / "after-tiny-parser.native.pb"
    with Session(context, "tiny-parser", ("--parser-bytes", 1)) as session:
        end = session.deadline()
        while b"\n" not in session.buffer and not session.eof["stdout"]:
            session.pump(end)
        if session.buffer:
            line = session.line(end)
            if READY.fullmatch(line):
                payload = load_usher(context, "budgeted") + save("budgeted", forbidden)
                result = session.request(0, payload)
                record = result[0]
                require(not done(result, ok=False, committed=0, fatal=bool(record["fatal"])), "tiny parser dispatched data")
                require(record["code"] == 4, "tiny parser did not report resource_limit")
                session.finish("positive" if record["fatal"] else "zero")
            else:
                if line.startswith(b"fatal "):
                    match = FATAL.fullmatch(line)
                    require(match is not None and 0 < int(match[1]) <= 6 and int(match[2]) <= U64 and match[3] == b"startup", "invalid startup fatal")
                session.unframed_refusal(b"")
        else:
            session.unframed_refusal(b"")
        require(not forbidden.exists(), "parser budget refusal had application publication effects")


def broken_output(context, saved):
    forbidden = context.directory / "after-broken-output.native.pb"
    with Session(context, "broken-output") as session:
        session.ready()
        done(session.request(0, native_load("held", saved)), ok=True, committed=1)
        session.selector.unregister(session.p.stdout)
        session.p.stdout.close()
        session.eof["stdout"] = True
        payload = b"objects;\n" + save("held", forbidden)
        try:
            session.write(("request 1 %d\n" % len(payload)).encode("ascii") + payload)
        except BrokenPipeError:
            pass
        session.finish("pipe")
        require(not forbidden.exists(), "commands continued after objects output-error boundary")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--executable", required=True)
    parser.add_argument("--owned-directory", type=Path, required=True)
    parser.add_argument("--mat", type=Path, required=True)
    parser.add_argument("--reference", type=Path, required=True)
    parser.add_argument("--io-timeout", type=float, default=60.0)
    context = parser.parse_args()
    require(sys.platform.startswith("linux") and context.io_timeout > 0, "Linux and positive host deadline required")
    context.directory, context.timeout = context.owned_directory, context.io_timeout
    require(context.mat.is_file() and context.reference.is_file(), "declared input files missing")
    inputs = json.loads(Path(__file__).with_name("INPUTS.json").read_text(encoding="utf-8"))
    for key in ("mat", "reference"):
        digest = hashlib.sha256()
        count = 0
        with open(getattr(context, key), "rb") as stream:
            for chunk in iter(lambda: stream.read(65536), b""):
                digest.update(chunk)
                count += len(chunk)
        require(digest.hexdigest() == inputs[key]["sha256"] and count == inputs[key]["bytes"], "declared input identity mismatch: " + key)
    context.directory.mkdir(parents=True, exist_ok=False)
    prior = {number: signal.signal(number, interrupted) for number in (signal.SIGINT, signal.SIGTERM)}
    try:
        decoder_controls()
        saved = resident(context)
        fresh(context, saved)
        boundaries(context)
        transport(context)
        exclusions(context)
        tiny_parser_budget(context)
        broken_output(context, saved)
        with open(context.directory / "PASS.json", "x", encoding="utf-8") as stream:
            json.dump({"protocol": 1, "passed": True, "scientific_score_claim": False}, stream)
            stream.write("\n")
    finally:
        for number, handler in prior.items():
            signal.signal(number, handler)


if __name__ == "__main__":
    main()
