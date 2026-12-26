"""Bypass the outer digest to test the mathematical checker on damaged data."""
from pathlib import Path
import subprocess as sp
import sys


def test(tool, packet):
    text = packet.read_text()
    lines = text.splitlines()
    index = {}
    for i, line in enumerate(lines):
        index.setdefault(line.split()[0], []).append(i)
    passed = 0

    def reject(why, tag, change, row=0):
        nonlocal passed
        i = index[tag][row]
        fields = lines[i].split()
        change(fields)
        damaged = lines.copy()
        damaged[i] = ' '.join(fields)
        r = sp.run([tool], input='\n'.join(damaged)+'\n', capture_output=True, text=True)
        if r.returncode != 1 or r.stderr != f'd10 verification failed: {why}\n':
            raise ValueError(f'{tag} expected {why}, got {r.returncode} {r.stderr}')
        passed += 1

    def set_field(i, value):
        return lambda fields: fields.__setitem__(i, value)

    def increment(i):
        return lambda fields: fields.__setitem__(i, str(int(fields[i])+1))

    def flatten(fields):
        fields[2::2] = ['1'] * (len(fields)//2)
        fields[2] = '2000000000'

    def repeat(tag):
        initial = lines[index[tag][0]].split()
        return lambda fields: fields.__setitem__(slice(None), initial)

    a = lines[index['column'][0]].split()
    b = lines[index['column'][1]].split()
    if a[2] == b[2]:
        raise ValueError('test needs two distinct binary variables')
    unit = lines[index['copies'][0]].split()
    single = next(i for i, c in zip(unit[1::2], unit[2::2], strict=True) if c == '1')
    reject('repeated owner', 'copies', set_field(3, unit[1]))
    reject('bad mask', 'column', set_field(3, '1'+a[3][1:]))
    reject('wrong column owner', 'column', set_field(2, b[2]))
    reject('integer outside range', 'row', set_field(1, '-1'))
    reject('wrong witness score', 'witness', increment(3))
    reject('violated unconditional row', 'witness',
           lambda f: f.__setitem__(slice(1, None), ['1', single, '253']))
    reject('witnesses must isolate two different tests', 'witness', repeat('witness'), 1)
    reject('foreign or repeated condition', 'exclude', increment(2))
    reject('foreign or repeated condition', 'exclude', repeat('exclude'), 1)
    reject('integer outside range', 'packing', set_field(2, '0'))
    reject('integer outside range', 'packing', set_field(2, '2147483648'))
    reject('repeated row', 'packing', lambda f: f.__setitem__(3, f[1]))
    reject('insufficient packing', 'packing', flatten)
    reject('repeated price address', 'price', lambda f: f.__setitem__(1, f[2]))
    reject('unequal free weights', 'price', set_field(8, '0'))
    reject('trailing data', 'end', lambda f: f.append('unread'))
    print(passed, 'damaged packets rejected for their stated reasons')


if __name__ == '__main__':
    test(*[Path(name).resolve() for name in sys.argv[1:]])
