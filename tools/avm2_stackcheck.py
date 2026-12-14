"""Einfache AVM2-Stapelpruefung (Scaleform prueft Bytecode NICHT, Fehler = Absturz).

Simuliert die Operanden-Stapeltiefe ueber alle Pfade (Spruenge, lookupswitch) und meldet Unterlauf,
uneinheitliche Tiefen an Sprungzielen und Ueberschreitung von max_stack.
Unterstuetzt nur Mehrfachnamen ohne Laufzeit-Teile (QName/Multiname) - fuer RTQName etc. -> Fehler.
"""
import sys

sys.path.insert(0, r"C:\Users\DEIN_NAME\Desktop\NSUNS4 Engine\work")
from avm2abc import OPS, R  # noqa: E402

# (pop, push) fuer Befehle ohne Argument-abhaengige Wirkung
FIXED = {
    "nop": (0, 0), "label": (0, 0), "pushscope": (1, 0), "popscope": (0, 0), "pop": (1, 0), "dup": (1, 2),
    "swap": (2, 2), "pushnull": (0, 1), "pushundefined": (0, 1), "pushtrue": (0, 1), "pushfalse": (0, 1),
    "pushnan": (0, 1), "pushbyte": (0, 1), "pushshort": (0, 1), "pushstring": (0, 1), "pushint": (0, 1),
    "pushuint": (0, 1), "pushdouble": (0, 1), "getlocal_0": (0, 1), "getlocal_1": (0, 1), "getlocal_2": (0, 1),
    "getlocal_3": (0, 1), "getlocal": (0, 1), "setlocal_0": (1, 0), "setlocal_1": (1, 0), "setlocal_2": (1, 0),
    "setlocal_3": (1, 0), "setlocal": (1, 0), "kill": (0, 0), "getlex": (0, 1), "findpropstrict": (0, 1),
    "findproperty": (0, 1), "getproperty": (1, 1), "setproperty": (2, 0), "initproperty": (2, 0),
    "coerce_s": (1, 1), "coerce_a": (1, 1), "coerce": (1, 1), "convert_i": (1, 1), "convert_u": (1, 1),
    "convert_d": (1, 1), "convert_b": (1, 1), "convert_s": (1, 1), "astypelate": (2, 1), "not": (1, 1),
    "increment": (1, 1), "decrement": (1, 1), "increment_i": (1, 1), "decrement_i": (1, 1), "negate": (1, 1),
    "add": (2, 1), "add_i": (2, 1), "subtract": (2, 1), "subtract_i": (2, 1), "multiply": (2, 1),
    "divide": (2, 1), "modulo": (2, 1), "bitand": (2, 1), "bitor": (2, 1), "equals": (2, 1),
    "strictequals": (2, 1), "lessthan": (2, 1), "lessequals": (2, 1), "greaterthan": (2, 1),
    "greaterequals": (2, 1), "returnvalue": (1, 0), "returnvoid": (0, 0), "jump": (0, 0),
    "iftrue": (1, 0), "iffalse": (1, 0), "ifeq": (2, 0), "ifne": (2, 0), "iflt": (2, 0), "ifle": (2, 0),
    "ifgt": (2, 0), "ifge": (2, 0), "ifstricteq": (2, 0), "ifstrictne": (2, 0), "ifnlt": (2, 0),
    "ifnle": (2, 0), "ifngt": (2, 0), "ifnge": (2, 0), "lookupswitch": (1, 0), "getscopeobject": (0, 1),
    "newfunction": (0, 1), "getslot": (1, 1), "setslot": (2, 0), "debugline": (0, 0), "debugfile": (0, 0),
    "debug": (0, 0), "typeof": (1, 1), "istypelate": (2, 1), "throw": (1, 0),
    "getsuper": (1, 1), "setsuper": (2, 0), "in": (2, 1), "instanceof": (2, 1), "istype": (1, 1),
    "astype": (1, 1), "hasnext2": (0, 1), "nextname": (2, 1), "nextvalue": (2, 1), "getglobalscope": (0, 1),
    "pushwith": (1, 0), "newclass": (1, 1), "newactivation": (0, 1), "bitxor": (2, 1), "bitnot": (1, 1),
    "lshift": (2, 1), "rshift": (2, 1), "urshift": (2, 1), "multiply_i": (2, 1), "negate_i": (1, 1),
    "deleteproperty": (1, 1), "coerce_b": (1, 1), "coerce_d": (1, 1), "coerce_i": (1, 1), "coerce_u": (1, 1),
    "coerce_o": (1, 1), "convert_o": (1, 1), "esc_xelem": (1, 1), "esc_xattr": (1, 1), "checkfilter": (1, 1),
    "pushnamespace": (0, 1), "getouterscope": (0, 1), "dxns": (0, 0), "dxnslate": (1, 0),
    "getdescendants": (1, 1), "newcatch": (0, 1), "inclocal": (0, 0), "inclocal_i": (0, 0),
    "declocal": (0, 0), "declocal_i": (0, 0),
}
CALLS = {"callproperty": 1, "callpropvoid": 0, "callproplex": 1, "callsuper": 1, "callsupervoid": 0,
         "constructprop": 1}
END = {"returnvalue", "returnvoid", "throw", "jump", "lookupswitch"}


def decode(code):
    r = R(code)
    out = []
    while r.p < len(code):
        pos = r.p
        op = r.u8()
        name, kinds = OPS[op]
        args = []
        if kinds == "LS":
            base = pos
            d = r.s24(); n = r.u30()
            args = [base + d] + [base + r.s24() for _ in range(n + 1)]
        else:
            for k in kinds.split():
                if k == "u8":
                    args.append(r.u8())
                elif k == "s24":
                    v = r.s24(); args.append(r.p + v)
                else:
                    args.append(r.u30())
        out.append((pos, name, args, r.p))
    return out


def effect(name, args):
    if name in CALLS:
        return args[1] + 1, CALLS[name]
    if name in ("newarray",):
        return args[0], 1
    if name == "newobject":
        return 2 * args[0], 1
    if name == "constructsuper":
        return args[0] + 1, 0
    if name == "applytype":
        return args[0] + 1, 1
    if name in ("construct",):
        return args[0] + 1, 1
    if name in ("call",):
        return args[0] + 2, 1
    if name not in FIXED:
        raise KeyError(f"unbekannter Befehl {name}")
    return FIXED[name]


def check(code, max_stack, entry=0, start=0, label=""):
    """Prueft alle von 'start' erreichbaren Pfade. Liefert Liste von Fehlern."""
    ins = decode(code)
    at = {p: (n, a, nx) for p, n, a, nx in ins}
    depth = {start: entry}
    work = [start]
    errors = []
    while work:
        p = work.pop()
        d = depth[p]
        while True:
            if p not in at:
                errors.append(f"{label}: Sprung mitten in Befehl {p}")
                break
            n, a, nx = at[p]
            pop, push = effect(n, a)
            if d < pop:
                errors.append(f"{label}: Unterlauf bei {p} {n} (Tiefe {d}, braucht {pop})")
                break
            d = d - pop + push
            if d > max_stack:
                errors.append(f"{label}: max_stack {max_stack} ueberschritten bei {p} {n} ({d})")
            targets = []
            if n == "lookupswitch":
                targets = a
            elif n.startswith("if") or n == "jump":
                targets = [a[0]]
            for t in targets:
                if t in depth:
                    if depth[t] != d:
                        errors.append(f"{label}: Tiefe am Ziel {t} uneinheitlich ({depth[t]} / {d})")
                else:
                    depth[t] = d
                    work.append(t)
            if n in END:
                break
            p = nx
            if p in depth:
                if depth[p] != d:
                    errors.append(f"{label}: Tiefe bei {p} uneinheitlich ({depth[p]} / {d})")
                break
            depth[p] = d
    return errors
