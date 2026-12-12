# Unity (jumbo) builds compile up to 16 .cpp files as one translation unit, so
# functions in anonymous namespaces or file-scope statics with the same name in two
# files clash (MSVC C2084). This check lists such names in Living World code.
import re, sys, os, glob, collections
root = sys.argv[1] if len(sys.argv) > 1 else "."
files = sorted(glob.glob(root+'/source/extensions/LivingWorld/*.cpp') + glob.glob(root+'/source/toolsmenu/DebugModules/**/*.cpp', recursive=True))
def strip(s):
    s = re.sub(r'//[^\n]*', '', s)
    s = re.sub(r'/\*.*?\*/', '', s, flags=re.S)
    s = re.sub(r'"(\\.|[^"\\])*"', '""', s)
    return s
defs = collections.defaultdict(set)
for f in files:
    s = strip(open(f, encoding='utf-8', errors='ignore').read())
    for m in re.finditer(r'namespace\s*\{', s):
        i = m.end(); depth = 1; start = i
        while depth and i < len(s):
            if s[i] == '{': depth += 1
            elif s[i] == '}': depth -= 1
            i += 1
        body = s[start:i-1]
        # keep only depth-0 text of the anonymous namespace body
        top = []; d = 0
        for ch in body:
            if ch == '{': d += 1; top.append(' { ')
            elif ch == '}': d -= 1; top.append(' } ')
            elif d == 0: top.append(ch)
        top = ''.join(top)
        for n in re.findall(r'([A-Za-z_]\w*)\s*\([^;{}]*\)\s*(?:const\s*)?(?:noexcept\s*)?(?:->\s*[\w:<>]+\s*)?\{', top):
            if n not in ('if','for','while','switch','return','sizeof'): defs[n].add(os.path.relpath(f, root))
        for n in re.findall(r'(?:struct|class|enum(?:\s+class)?)\s+([A-Za-z_]\w*)\s*[:{]', top):
            defs[n].add(os.path.relpath(f, root))
        for n in re.findall(r'(?:constexpr|const|static|inline)[^;=(){}]*?\b([A-Za-z_]\w*)\s*(?:\[[^\]]*\])?\s*=', top):
            defs[n].add(os.path.relpath(f, root))
    # file-scope static functions
    for n in re.findall(r'^static\s+[\w:<>\*&\s]+?\b([A-Za-z_]\w*)\s*\(', s, flags=re.M):
        defs[n].add(os.path.relpath(f, root)+' (static)')
found = 0
for n, fs in sorted(defs.items()):
    lw = [f for f in fs if 'LivingWorld' in f or 'livingworld' in f.lower()]
    if len(fs) > 1 and lw:
        print(f"Unity-build clash: {n}: " + ", ".join(sorted(fs)))
        found += 1
if found:
    print(f"{found} internal name(s) defined in several files: Unity builds merge .cpp files, rename them.")
    sys.exit(1)
print("No Living World unity-build name clash.")
