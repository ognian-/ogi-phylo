#!/usr/bin/env python3
"""Root-only completed query archive -> failed-prefix -> donor-free retry."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import tempfile


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--fixture', type=Path, required=True)
    args = parser.parse_args()
    directory = Path(tempfile.mkdtemp(prefix='ogi-app369-query-'))

    def child(label, *arguments):
        folder = directory / label
        folder.mkdir()
        argv = [str(args.fixture), *map(str, arguments)]
        (folder / 'argv.json').write_text(json.dumps(argv) + '\n')
        with (folder / 'stdout').open('w') as out, (folder / 'stderr').open('w') as err:
            result = subprocess.run(argv, stdout=out, stderr=err, timeout=900)
        output, error = (folder / 'stdout').read_text(), (folder / 'stderr').read_text()
        assert result.returncode == 0, (label, result.returncode, output, error)
        rows = [json.loads(line) for line in output.splitlines() if line.startswith('{')]
        assert len(rows) == 1 and rows[0]['status'] == 'PASS', (label, output, error)
        return rows[0]

    try:
        produced = child('producer', '--produce', directory)
        assert produced['query_attempts'] > 0 and produced['legacy_retired'] == 1
        assert not list(directory.glob('*.pb')), 'no donor/carrier source survives the producer'
        checkpoint = directory / 'query.local'
        digest = hashlib.sha256(checkpoint.read_bytes()).hexdigest()
        first = child('short-restore', '--failed-restore', directory, 0)
        second = child('short-restore-again', '--failed-restore', directory, first['extra_P'])
        assert 0 < first['extra_P'] < second['extra_P']
        resumed = child('fresh-retry', '--consume', directory, second['extra_P'])
        assert resumed['extra_P'] == second['extra_P'] + resumed['restore_work']
        assert resumed['restored_P'] == produced['P_spent'] + resumed['extra_P']
        assert resumed['restored_W'] == produced['W_spent']
        assert resumed['query_attempts'] == produced['query_attempts']
        assert resumed['continued_attempts'] == resumed['query_attempts'] + 1
        assert resumed['continued_loci'] == produced['loci']
        assert resumed['next_rng'] == produced['next_rng']
        assert all(row['active_mappings'] == 0 for row in (produced, first, second, resumed))
        assert hashlib.sha256(checkpoint.read_bytes()).hexdigest() == digest
        # The separate compatibility process starts from an independently
        # encoded bounded v1 archive and must import empty/unbound query state.
        old = child('bounded-v1-import', '--consume-v1', directory)
        assert old['query_attempts'] == 0 and old['query_bound'] == 0
        assert old['W_spent'] == old['saved_W']
        assert old['P_spent'] == old['saved_P'] + old['restore_work']
    except BaseException:
        print('app369_fresh_process_failure_artifacts=' + str(directory), flush=True)
        raise
    print(json.dumps(dict(status='PASS', children=5, artifacts=str(directory),
                          checkpoint_sha256=digest, same_checkpoint_extra_P=second['extra_P'],
                          completed_query_donor_free_restore=True)))


if __name__ == '__main__':
    main()
