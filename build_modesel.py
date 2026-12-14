"""Baut modesel.gfx (Connections-Hauptmenue) mit dem neuen Punkt "Ninja Heroes".

Reihenfolge (Hoch/Runter): Geschichte(0) -> Besondere Geschichte(1) -> Ninja Heroes(NH) -> Freier Kampf(2)
                           -> Online-Kampf(3) -> Sammlung(4) -> wieder Geschichte
NH = 20 als m_select-Wert im Flash (5 ist schon NET_FES!). Die EXE bekommt ueber SetSelectModeBack 20;
die DLL rechnet das auf Hintergrund-Index 5 (STAGE_MODESEL_ADV) um.

Aenderungen (ActionScript-Bytecode, Klasse script.modesel.all_nut):
  - neue Methoden NhNav(cur, dir) und NhOk()
  - onEnterFrameCtrl: Hoch/Runter-Rechnung -> NhNav (gleich lang, Rest nop)
                      OK-Taste: m_inputPad.GetKeyInputBtn_Ok() -> NhOk() (bei NH = 0, OK tut nichts)
  - ChangeGameModeLabel: bei NH Logo-Frame LOGO_FRAME zeigen
  - SetUpScrollHelp: bei NH Lauftext SCROLL_KEY
Nutzung: python build_modesel.py [--noop]
"""
import os
import shutil
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, r"C:\Users\DEIN_NAME\Desktop\NSUNS4 Engine\work")
from avm2abc import ABC, OPS, R  # noqa: E402
from build_start_change import Asm  # noqa: E402
from gfxinfo import header, tags  # noqa: E402

GAME_GFX = r"D:\SteamLibrary\steamapps\common\NARUTO X BORUTO Ultimate Ninja STORM CONNECTIONS\data\ui\flash\OTHER\modesel\modesel.gfx"
ORIG = os.path.join(HERE, "original", "modesel.gfx")
OUT = os.path.join(HERE, "build", "ui", "flash", "OTHER", "modesel", "modesel.gfx")

NH = 20
LOGO_FRAME = "ult_adv"        # vorerst: gruenes Storm-4-"Abenteuer"-Logo (natives Frame in modesel_txt)
SCROLL_KEY = "Eptext_03"      # nativer Text: "Ein Spiel namens "Ninja Heroes" ..."
NH_OK_BLOCKED = False         # False: OK laeuft den normalen Bestaetigen-Weg, die DLL leitet um

M_ONENTER, M_LABEL, M_SCROLL = 381, 382, 399

# Opcodes
GETLOCAL0, GETLOCAL1, GETLOCAL2, GETLOCAL3, SETLOCAL3 = 0xd0, 0xd1, 0xd2, 0xd3, 0xd7
PUSHSCOPE, NOP, RETURNVOID, RETURNVALUE = 0x30, 0x02, 0x47, 0x48
GETPROP, SETPROP, CALLPROP, CALLPROPVOID, GETLEX = 0x66, 0x61, 0x46, 0x4f, 0x60
PUSHTRUE, PUSHFALSE, IFNE, IFGE, JUMP = 0x26, 0x27, 0x14, 0x18, 0x10
ADD_I, INCREMENT_I, DECREMENT_I, MODULO, CONVERT_I, PUSHBYTE, INITPROP = 0xc5, 0xc0, 0xc1, 0xa4, 0x73, 0x24, 0x68


def u30(v):
    out = bytearray()
    while True:
        b = v & 0x7f
        v >>= 7
        out.append(b | (0x80 if v else 0))
        if not v:
            return bytes(out)


def mn_operands(a, code):
    """{Kurzname: Multiname-Index} aller mn-Operanden einer Methode."""
    r = R(code)
    found = {}
    while r.p < len(code):
        op = r.u8()
        name, kinds = OPS[op]
        if kinds == "LS":
            r.s24(); n = r.u30(); [r.s24() for _ in range(n + 1)]
            continue
        for k in kinds.split():
            if k == "u8":
                r.u8()
            elif k == "s24":
                r.s24()
            else:
                v = r.u30()
                if k == "mn":
                    found.setdefault(a.mn(v).split("::")[-1], v)
    return found


def add_method(a, cls_traits, name, code, max_stack, locals_, template_body, nparams):
    a.methods.append(dict(ret=0, params=[0] * nparams, name=0, flags=0, opts=None, pnames=None))
    mi = len(a.methods) - 1
    a.bodies.append(dict(method=mi, max_stack=max_stack, locals=locals_, init_scope=template_body["init_scope"],
                         max_scope=template_body["max_scope"], code=code, exc=[], traits=[]))
    a.mns.append((0x07, (1, a.string_index(name))))       # QName im selben Namensraum wie die anderen Methoden
    mni = len(a.mns) - 1
    cls_traits.append(dict(name=mni, kind=0x01, data=dict(disp=0, method=mi), meta=None))
    return mni


def replace_same_len(code, pos, old, new):
    assert code[pos:pos + len(old)] == old, (pos, code[pos:pos + len(old)].hex(" "), old.hex(" "))
    assert len(new) <= len(old)
    return code[:pos] + new + bytes([NOP]) * (len(old) - len(new)) + code[pos + len(old):]


def prefix(body, block, max_stack):
    code = body["code"]
    assert code[:2] == bytes([GETLOCAL0, PUSHSCOPE]) and not body["exc"]
    body["code"] = code[:2] + block + code[2:]
    body["max_stack"] = max(body["max_stack"], max_stack)


def patch_abc(a):
    inst = next(i for i in a.instances if a.mn(i["name"]) == "script.modesel::all_nut")
    b_enter, b_label, b_scroll = a.body_of(M_ONENTER), a.body_of(M_LABEL), a.body_of(M_SCROLL)
    M = {}
    for b in (b_enter, b_label, b_scroll):
        for k, v in mn_operands(a, b["code"]).items():
            M.setdefault(k, v)
    need = ["m_select", "m_inputPad", "GetKeyInputBtn_Ok", "all_modesel", "all_modesel_b", "mc_mode",
            "gotoAndStop", "visible", "m_isSelectedR2b", "ExternalInterface", "call"]
    missing = [n for n in need if n not in M]
    assert not missing, missing

    # ---- NhNav(cur, dir): Position in [0,1,NH,2,3,4] um dir verschieben
    s = Asm(a)
    s.op(GETLOCAL0).op(PUSHSCOPE)
    s.op(GETLOCAL1).pushbyte(NH).branch(IFNE, "l1").pushbyte(2).op(SETLOCAL3).branch(JUMP, "l3")
    s.label("l1").op(GETLOCAL1).pushbyte(2).branch(IFGE, "l2").op(GETLOCAL1).op(SETLOCAL3).branch(JUMP, "l3")
    s.label("l2").op(GETLOCAL1).op(INCREMENT_I).op(SETLOCAL3)
    s.label("l3").op(GETLOCAL3).op(GETLOCAL2).op(ADD_I).pushbyte(6).op(ADD_I).pushbyte(6).op(MODULO)
    s.op(CONVERT_I).op(SETLOCAL3)
    s.op(GETLOCAL3).pushbyte(2).branch(IFNE, "l4").pushbyte(NH).op(RETURNVALUE)
    s.label("l4").op(GETLOCAL3).pushbyte(2).branch(IFGE, "l5").op(GETLOCAL3).op(RETURNVALUE)
    s.label("l5").op(GETLOCAL3).op(DECREMENT_I).op(RETURNVALUE)
    mn_nav = add_method(a, inst["traits"], "NhNav", s.bytes(), 3, 4, b_label, 2)

    # ---- NhOk(): bei NH 0, sonst m_inputPad.GetKeyInputBtn_Ok()
    s = Asm(a)
    s.op(GETLOCAL0).op(PUSHSCOPE)
    if NH_OK_BLOCKED:
        s.op(GETLOCAL0).op(GETPROP, M["m_select"]).pushbyte(NH).branch(IFNE, "ok").pushbyte(0).op(RETURNVALUE)
        s.label("ok")
    s.op(GETLOCAL0).op(GETPROP, M["m_inputPad"]).op(CALLPROP, M["GetKeyInputBtn_Ok"], 0).op(RETURNVALUE)
    mn_ok = add_method(a, inst["traits"], "NhOk", s.bytes(), 2, 1, b_label, 0)

    # ---- onEnterFrameCtrl: Hoch / Runter / OK
    code = b_enter["code"]
    ms, mx = u30(M["m_select"]), u30(mn_operands(a, code)["SELECT_GAME_MODE_SELECT_MAX"])
    head = bytes([GETLOCAL0, GETLOCAL0, GETPROP]) + ms
    tail = bytes([INITPROP]) + ms
    up_old = head + bytes([GETLEX]) + mx + bytes([0xa0, 0x93, GETLEX]) + mx + bytes([MODULO]) + tail
    down_old = head + bytes([GETLEX]) + mx + bytes([0xa0, PUSHBYTE, 1, 0xa0, GETLEX]) + mx + bytes([MODULO]) + tail
    # Stapel: [this (Ziel fuer initproperty), this (Empfaenger), m_select, dir] -> callproperty -> [this, neu]
    nav = lambda d: (bytes([GETLOCAL0, GETLOCAL0, GETLOCAL0, GETPROP]) + ms  # noqa: E731
                     + bytes([PUSHBYTE, d & 0xff, CALLPROP]) + u30(mn_nav) + bytes([2]) + tail)
    assert code.count(up_old) == 1 and code.count(down_old) == 1
    code = replace_same_len(code, code.index(up_old), up_old, nav(-1))
    code = replace_same_len(code, code.index(down_old), down_old, nav(1))
    ok_old = bytes([GETLOCAL0, GETPROP]) + u30(M["m_inputPad"]) + bytes([CALLPROP]) + u30(M["GetKeyInputBtn_Ok"]) + b"\0"
    assert code.count(ok_old) == 1, code.count(ok_old)
    code = replace_same_len(code, code.index(ok_old), ok_old, bytes([GETLOCAL0, CALLPROP]) + u30(mn_ok) + b"\0")
    b_enter["code"] = code
    b_enter["max_stack"] = max(b_enter["max_stack"], 4)  # this, this, m_select, dir

    # ---- ChangeGameModeLabel(i): NH -> Logo-Frame
    s = Asm(a)
    s.op(GETLOCAL1).pushbyte(NH).branch(IFNE, "skip")
    s.op(GETLOCAL0).op(PUSHFALSE).op(SETPROP, M["m_isSelectedR2b"])
    s.op(GETLOCAL0).op(GETPROP, M["all_modesel"]).op(GETPROP, M["mc_mode"]).pushstring(LOGO_FRAME)
    s.op(CALLPROPVOID, M["gotoAndStop"], 1)
    s.op(GETLOCAL0).op(GETPROP, M["all_modesel"]).op(PUSHTRUE).op(SETPROP, M["visible"])
    s.op(GETLOCAL0).op(GETPROP, M["all_modesel_b"]).op(PUSHFALSE).op(SETPROP, M["visible"])
    s.op(RETURNVOID).label("skip")
    prefix(b_label, s.bytes(), 2)

    # ---- SetUpScrollHelp: NH -> nativer Lauftext
    s = Asm(a)
    s.op(GETLOCAL0).op(GETPROP, M["m_select"]).pushbyte(NH).branch(IFNE, "skip")
    s.op(GETLEX, M["ExternalInterface"]).pushstring("SetScrollHelpId").pushstring(SCROLL_KEY)
    s.op(CALLPROPVOID, M["call"], 2).op(RETURNVOID).label("skip")
    prefix(b_scroll, s.bytes(), 3)


def main():
    os.makedirs(os.path.dirname(ORIG), exist_ok=True)
    if not os.path.exists(ORIG):
        shutil.copy2(GAME_GFX, ORIG)
    d = open(ORIG, "rb").read()
    assert d[:3] == b"GFX"
    _, p = header(d)
    out = bytearray(d[:p])
    pos = p
    for code, q, ln in tags(d, p, len(d)):
        if code == 82:
            payload = d[q:q + ln]
            name_end = payload.index(b"\0", 4)
            pre, abc_bytes = payload[:name_end + 1], payload[name_end + 1:]
            a = ABC.parse(abc_bytes)
            assert a.serialize() == abc_bytes
            if "--noop" not in sys.argv:
                patch_abc(a)
            new = a.serialize()
            assert ABC.parse(new).serialize() == new
            payload = pre + new
            out += struct.pack("<HI", (code << 6) | 0x3f, len(payload)) + payload
        else:
            out += d[pos:q + ln]
        pos = q + ln
    out += d[pos:]
    struct.pack_into("<I", out, 4, len(out))
    if "--noop" in sys.argv:
        assert bytes(out) == d, "Noop-Build nicht identisch"
        print("noop identisch")
        return
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    open(OUT, "wb").write(out)
    print("ok", len(d), "->", len(out))


if __name__ == "__main__":
    main()
