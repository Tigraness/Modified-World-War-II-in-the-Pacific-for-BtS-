"""Prints every define in GlobalDefinesAlt.xml as one NAME = value line, with its comment above it."""
import os, re
REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
s = open(REPO + '/Assets/XML/GlobalDefinesAlt.xml', encoding='utf-8', errors='replace').read()
s = s[s.index('<Civ4Defines'):]
for m in re.finditer(r'<!--(.*?)-->|<DefineName>(.*?)</DefineName>\s*<\w+>(.*?)</\w+>', s, re.S):
    if m.group(1) is not None: print('\n# ' + ' '.join(m.group(1).split()))
    else: print(m.group(2) + ' = ' + m.group(3).strip())
