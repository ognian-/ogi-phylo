"""Challenge the d10 balance checker without altering any archived file."""
from argparse import ArgumentParser
from pathlib import Path
from tempfile import TemporaryDirectory

from a26_balance import check_balance, check_refresh


def swap_parents(lines):
    rows = [line.split('\t') for line in lines]
    a = rows[1]
    b = next(row for row in rows[2:] if row[:2]==a[:2] and row[3]!=a[3])
    a[3],b[3] = b[3],a[3]
    return ['\t'.join(row) for row in rows]


def reverse_sign(lines):
    fields = lines[1].split('\t')
    fields[3] = str(-int(fields[3]))
    lines[1] = '\t'.join(fields)
    return lines


def challenge(proof, data):
    proof = proof.resolve()
    check_balance(proof,data)
    with TemporaryDirectory() as scratch:
        target = Path(scratch)/'proof'
        for folder in (proof,proof.parent/'modes'):
            copy = target.parent/folder.name
            copy.mkdir()
            for f in folder.glob('*.tsv'):
                (copy/f.name).symlink_to(f)
        (target/'refresh').mkdir()
        for f in (proof/'refresh').glob('*.tsv'):
            (target/'refresh'/f.name).symlink_to(f)
        for name,change,reason in (
            ('d10-frontier.tsv',lambda s:s[:-1],'wrong sequence'),
            ('portfolio.tsv',lambda s:s+[s[-1]],'duplicate'),
            ('../modes/excluded.tsv',lambda s:s[:-1],'unmatched exclusion'),
            ('origins-18.tsv',swap_parents,'wrong leaf scope'),
            ('filters.tsv',reverse_sign,'incorrect signed count'),
            ('refresh/order.tsv',lambda s:[s[0],s[2],s[1],*s[3:]],'stale refresh priority'),
            ('refresh/acquired.tsv',lambda s:s+[s[-1]],'surplus operation'),
            ('refresh/filters.tsv',reverse_sign,'incorrect signed count')
        ):
            link = target/name
            source = link.resolve(strict=True)
            lines = source.read_text().splitlines()
            link.unlink()
            link.write_text('\n'.join(change(lines))+'\n')
            try:
                (check_refresh if name.startswith('refresh/') else check_balance)(target,data)
            except ValueError as exc:
                if not str(exc).startswith(reason):
                    raise
                print('rejected',name,reason)
            else:
                raise AssertionError('accepted damaged '+name)
            link.unlink()
            link.symlink_to(source)


if __name__=='__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('proof',type=Path)
    parser.add_argument('data',type=Path)
    args = parser.parse_args()
    challenge(args.proof,args.data)
