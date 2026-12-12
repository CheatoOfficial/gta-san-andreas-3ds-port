"""Follow a chain of translated thunks to the function that actually does the work."""
import re, glob, sys

TRANS = r'C:\Users\GigaChad\Documents\ChatGPT\projects-pc\gta-sa-new3ds-experiment\sa-sles52541-v201-work\phase6psp\trans'
_cache = {}


def load():
    for f in glob.glob(TRANS + r'\*.c'):
        t = open(f, encoding='utf-8', errors='replace').read()
        _cache[f] = t


def find(addr):
    pat = re.compile(r'^[A-Za-z_][\w \*]*\bfn_' + addr + r'\s*\([^;]*\)\s*$', re.M)
    for f, t in _cache.items():
        m = pat.search(t)
        if m:
            return f, m.start()
    return None, None


def body(addr):
    f, start = find(addr)
    if start is None:
        return None, None
    t = _cache[f]
    i = t.index('{', start)
    depth, j = 0, i
    while j < len(t):
        c = t[j]
        if c == '{':
            depth += 1
        elif c == '}':
            depth -= 1
            if depth == 0:
                break
        j += 1
    return t[start:j + 1], f


def main():
    addr = sys.argv[1]
    load()
    seen = set()
    for hop in range(12):
        if addr in seen:
            print('  (cycle)')
            break
        seen.add(addr)
        b, f = body(addr)
        if b is None:
            print(f'  fn_{addr}: not found')
            break
        calls = [x for x in re.findall(r'\bfn_([0-9a-f]{8})\s*\(', b) if x != addr]
        lines = b.count('\n')
        print(f'  hop {hop}: fn_{addr} in {f}: {len(b)} B, {lines} lines, {len(calls)} calls -> {sorted(set(calls))}')
        if lines <= 8 and len(set(calls)) == 1:
            addr = calls[0]
            continue
        break


main()
