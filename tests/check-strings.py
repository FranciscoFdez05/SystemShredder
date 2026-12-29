"""Comprueba que cada texto visible en español tenga traducción en strings.inc.

Uso: python tests/check-strings.py     (termina con 1 si falta o sobra alguno)
"""
import glob, os, re, sys

SRC = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "src")
LIT = r'L?"(?:[^"\\\n]|\\.)*"'
GROUP = re.compile(r'%s(?:\s*%s)*' % (LIT, LIT))
SPEC = re.compile(r'%[-0-9.*]*(?:h|l|ll)?[a-zA-Z%]')


def join(group):
    return "".join(p.lstrip("L")[1:-1] for p in re.findall(LIT, group))


def read(path):
    with open(path, encoding="utf-8") as f:
        return f.read()


def strip(code, keep_directives=False):
    """Quita comentarios (respetando cadenas) y directivas del preprocesador."""
    pat = r'("(?:[^"\\\n]|\\.)*"|\'(?:[^\'\\\n]|\\.)*\')|/\*.*?\*/|//[^\n]*'
    code = re.sub(pat, lambda m: m.group(1) or " ", code, flags=re.S)
    return code if keep_directives else re.sub(r'^\s*#.*$', "", code, flags=re.M)


# Texto visible: con palabras y espacios, o letras propias del español.
def visible(s):
    return bool(re.search(r"[áéíóúñ¿¡ÁÉÍÓÚÑ]", s) or re.search(r"[a-zA-Z]{3,}[.:,)]? [(a-zA-Z%]", s)
                or re.fullmatch(r"[A-Z][a-záéíóúñ]{3,}(\.\.\.)?", s))


table = {}
bad = []
for es, en in re.findall(r'^S\((".*?")\s*,\s*(".*")\)$', read(os.path.join(SRC, "strings.inc")), flags=re.M):
    es, en = join(es), join(en)
    if es in table:
        bad.append("repetido: " + es)
    if SPEC.findall(es) != SPEC.findall(en):
        bad.append("formatos distintos: %s | %s" % (es, en))
    table[es] = en

used = set()
IGNORE = ("Software\\\\", "SYSTEM\\\\", "\\nUso: ", "\\nUsage: ", "System", "Shell", "C:", "%System", "%Program",
          "Local\\\\", "ForceTool", "Francisco", "Zone", "Publisher", "Position", "Multi", "Uninstall", "Install",
          "Display", "Friendly", "Path", "Icon", "Environment", "  +", "\\\\shell", "Take", "Terminate", "Create",
          "HostUrl", "Player", "Single", "Segoe", "%llu %s", "    PID", "• %s", "Directory", "Sub", "explorer")
for path in glob.glob(os.path.join(SRC, "*.c")) + glob.glob(os.path.join(SRC, "*.rc")):
    if path.endswith("lang.c"):
        continue
    code = strip(read(path), path.endswith(".rc"))
    if path.endswith(".rc"):
        code = code.split("LANGUAGE")[0]
        code = code[code.index("#define HASH_ROW"):]
    for m in GROUP.finditer(code):
        s = join(m.group())
        used.add(s)
        if s not in table and visible(s) and not s.startswith(IGNORE):
            bad.append("sin traducir (%s): %s" % (os.path.basename(path), s))
bad += ["sobra: " + s for s in table if s not in used]
print("\n".join(sorted(set(bad))) or "%d textos traducidos." % len(table))
sys.exit(bool(bad))
