#!/usr/bin/env python3
"""Root-only native epoch producer -> failed debit -> fresh-process retry."""
import argparse
import json
from pathlib import Path
import subprocess
import tempfile


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--fixture', type=Path, required=True)
    args = parser.parse_args()
    directory = Path(tempfile.mkdtemp(prefix='ogi-app368-epoch-'))

    def child(label, *arguments):
        folder = directory / label
        folder.mkdir()
        argv = [str(args.fixture), *map(str, arguments)]
        (folder / 'argv.json').write_text(json.dumps(argv) + '\n')
        with (folder / 'stdout').open('w') as out, (folder / 'stderr').open('w') as err:
            result = subprocess.run(argv, stdout=out, stderr=err, timeout=900)
        output, error = (folder / 'stdout').read_text(), (folder / 'stderr').read_text()
        assert result.returncode == 0, (label, result.returncode, output, error)
        report = [json.loads(line) for line in output.splitlines() if line.startswith('{')]
        assert len(report) == 1 and report[0]['status'] == 'PASS', (label, output, error)
        return report[0]

    try:
        produced = child('produce', '--produce', directory)
        assert produced['legacy_retired'] == 1 and produced['active_mappings'] == 0
        assert not list(directory.glob('*.pb')), 'producer must not leave raw donor/carrier files'
        checkpoint = directory / 'epoch.local'
        pinned = checkpoint.read_bytes()
        failed = child('failed-prefix', '--failed-restore', directory, 0)
        assert failed['extra_P'] > 0 and failed['active_mappings'] == 0
        assert checkpoint.read_bytes() == pinned
        # The exact returned debit crosses a process boundary. A fresh owner
        # has no tombstone from which it could recover this caller-held value.
        restored = child('fresh-retry', '--consume', directory, failed['extra_P'])
        assert restored['extra_P'] == failed['extra_P'] + restored['restore_work']
        assert restored['active_mappings'] == 0 and restored['continued_loci'] > produced['loci']
        assert restored['W_spent'] >= produced['W_spent']
        assert restored['P_spent'] == produced['P_spent'] + restored['extra_P']
        assert checkpoint.read_bytes() == pinned
    except BaseException:
        print('app368_fresh_process_failure_artifacts=' + str(directory), flush=True)
        raise
    print(json.dumps(dict(status='PASS', children=3, artifacts=str(directory),
                          same_checkpoint_extra_P=failed['extra_P'], donor_free_process_restore=True)))


if __name__ == '__main__':
    main()
