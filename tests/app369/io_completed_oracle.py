"""Completed independent raw-mask/PB/four-state helpers for the App369 CLI client.

The import is performed only when Root executes the harness, never by its author.
"""
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'app368'))
from io_cli_oracle import decode, one, rows, score, values  # noqa: E402
