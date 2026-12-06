#!/usr/bin/env python3
"""Compare two CvGameCoreDLL.dll files function by function.

Usage: python3 -I tools/compare-dll.py <our.dll> <reference.dll> [report.txt]
Needs: pip install pefile capstone

For every function both DLLs export by name, it disassembles the code and compares
the instructions used, ignoring addresses and instruction order (the compiler reorders
freely). Functions that come out different are where the two sources differ, or where
the compiler made different choices. Export names cover only about 2,400 of the DLL's
functions; a full match of every function needs Ghidra (see the recovery plan).
"""
import collections, sys
import pefile
from capstone import Cs, CS_ARCH_X86, CS_MODE_32

md = Cs(CS_ARCH_X86, CS_MODE_32)

def exports(pe):
    return {s.name.decode(): s.address for s in pe.DIRECTORY_ENTRY_EXPORT.symbols if s.name}

def shape(pe, rva, maxlen=4000):
    data = pe.get_data(rva, maxlen)
    ops = []
    for ins in md.disasm(data, rva):
        ops.append(ins.mnemonic)
        if ins.mnemonic == 'ret':  # end of function: ret followed by padding
            nxt = data[ins.address - rva + ins.size: ins.address - rva + ins.size + 1]
            if not nxt or nxt in (b'\xcc', b'\x90'):
                break
    return sorted(ops)

def main():
    a, b = pefile.PE(sys.argv[1]), pefile.PE(sys.argv[2])
    ea, eb = exports(a), exports(b)
    common = sorted(set(ea) & set(eb))
    diff = [n for n in common if shape(a, ea[n]) != shape(b, eb[n])]
    print(f"common exported functions: {len(common)}, same: {len(common) - len(diff)} "
          f"({100 * (len(common) - len(diff)) // max(len(common), 1)}%), different: {len(diff)}")
    print(f"only in {sys.argv[1]}: {len(set(ea) - set(eb))}, only in {sys.argv[2]}: {len(set(eb) - set(ea))}")
    by_class = collections.Counter(n.split('@')[1] if '@@' in n else '(free functions)' for n in diff)
    print("different, by class:", ", ".join(f"{k} {v}" for k, v in by_class.most_common(12)))
    if len(sys.argv) > 3:
        with open(sys.argv[3], 'w') as f:
            f.write("# different\n" + "\n".join(diff))
            f.write(f"\n# only in {sys.argv[1]}\n" + "\n".join(sorted(set(ea) - set(eb))))
            f.write(f"\n# only in {sys.argv[2]}\n" + "\n".join(sorted(set(eb) - set(ea))) + "\n")

if __name__ == '__main__':
    main()
