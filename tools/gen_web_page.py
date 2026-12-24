#!/usr/bin/env python3
import base64, json, os, re

here = os.path.dirname(os.path.abspath(__file__))
src = os.path.join(here, '..', 'source')
html = open(os.path.join(src, 'web_page.html'), encoding='utf-8').read()
fd = open(os.path.join(src, 'font_data.h')).read()

def arr(name):
    m = re.search(r'%s\[\d+\]\s*=\s*\{(.*?)\};' % re.escape(name), fd, re.S)
    return m.group(1)

def font(prefix, fname):
    bits = [int(x) for x in re.findall(r'\d+', arr('k_%s_bits' % prefix))]
    g = [int(x) for x in re.findall(r'-?\d+', arr('k_%s_glyphs' % prefix))]
    m = re.search(r'%s\s*=\s*\{\s*(\d+),\s*(\d+)' % fname, fd)
    return {'a': int(m.group(1)), 'h': int(m.group(2)), 'g': g, 'b': base64.b64encode(bytes(bits)).decode()}

fonts = json.dumps({'s': font('small', 'FONT_SMALL'), 'b': font('body', 'FONT_BODY')}, separators=(',', ':'))
a, rest = html.split('/*DATA*/', 1)
if '/*FONT*/' in rest:
    b, c = rest.split('/*FONT*/', 1)
else:
    b, c, fonts = rest, '', ''

def cstr(name, s):
    out = ['static const char %s[] =' % name]
    data = s.encode('utf-8')
    for i in range(0, len(data), 96):
        chunk = data[i:i + 96]
        esc = ''.join('\\"' if ch == 34 else '\\\\' if ch == 92 else '\\n' if ch == 10 else chr(ch) if 32 <= ch < 127 else '\\%03o' % ch for ch in chunk)
        out.append('    "%s"' % esc)
    if len(out) == 1: out.append('    ""')
    out[-1] += ';'
    return '\n'.join(out) + '\n'

with open(os.path.join(src, 'web_page_data.h'), 'w') as f:
    f.write(cstr('k_page_a', a) + cstr('k_page_b', b) + cstr('k_page_font', fonts) + cstr('k_page_c', c))
print('web_page_data.h: %d bytes of page' % (len(a) + len(b) + len(c) + len(fonts)))
