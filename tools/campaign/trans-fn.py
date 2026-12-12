"""Extract one translated function body from the converter's C output and report its shape."""
import re, sys, glob

addr = sys.argv[1]
path = sys.argv[2]
text = open(path, encoding='utf-8', errors='replace').read()

m = re.search(r'\bfn_' + addr + r'\s*\([^)]*\)\s*\{', text)
if not m:
    print('not found')
    sys.exit(1)
start = m.start()
i = text.index('{', m.start())
depth = 0
j = i
while j < len(text):
    c = text[j]
    if c == '{':
        depth += 1
    elif c == '}':
        depth -= 1
        if depth == 0:
            break
    j += 1
body = text[start:j + 1]
print(f'fn_{addr}: {len(body)} bytes, {body.count(chr(10))} lines')
# crude cost signals
signals = {
    'guest reads (gw/gptr)': len(re.findall(r'\b(gw|gh|gb|gptr)\s*\(', body)),
    'guest writes (sw/sh/sb/swc)': len(re.findall(r'\b(sw|sh|sb|swc1|swc2)\s*\(', body)),
    'float multiplies': len(re.findall(r'\*', body)),
    'loops (for/while)': len(re.findall(r'\b(for|while)\s*\(', body)),
    'calls': len(re.findall(r'\bfn_[0-9a-f]{8}\s*\(', body)),
    'if statements': len(re.findall(r'\bif\s*\(', body)),
}
for k, v in signals.items():
    print(f'  {k}: {v}')
print('--- first 40 lines ---')
for line in body.splitlines()[:40]:
    print('  ' + line[:150])
