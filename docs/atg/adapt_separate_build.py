"""Link the research driver against a public build of Larch3."""

import argparse
import json
import shlex
import subprocess
from pathlib import Path


def build(base, runner):
    commands = json.loads((base / "compile_commands.json").read_text())
    cmd = shlex.split(
        next(
            c["command"]
            for c in commands
            if c["file"].endswith("topology_certify_shape_search.cpp")
        )
    )
    source = (
        Path(__file__).resolve().with_suffix(".cpp").with_name("adapt_separate.cpp")
    )
    runner.parent.mkdir(parents=True, exist_ok=True)
    subprocess.run(
        [
            *cmd[: cmd.index("-o")],
            "-I" + str(source.parents[2] / "src"),
            source,
            base / "liblarch3_runtime.a",
            base / "liblarch3_core.a",
            base / "libogi/common/libogi_io.a",
            base / "libogi/common/libogi_memory.a",
            "-Wl,--gc-sections",
            "-nodefaultlibs",
            "-lgcc",
            "-lc",
            "-o",
            runner,
        ],
        check=True,
        cwd=base,
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("public_build", type=Path)
    cli.add_argument("runner", type=Path)
    args = cli.parse_args()
    build(args.public_build.resolve(), args.runner.resolve())
