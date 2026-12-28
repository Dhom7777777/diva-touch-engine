#!/usr/bin/env python3
import struct, sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from rsxdis import load, bits, FP_OPS, INPUTS

IN_EXPR = {"WPOS": "gl_FragCoord", "COL0": "v_col0", "COL1": "v_col1", "FOGC": "vec4(v_fog)",
           **{f"TEX{i}": f"v_tex{i}" for i in range(10)}, "SSA": "vec4(gl_FrontFacing ? 1.0 : -1.0)"}
SC = {1: "2.0", 2: "4.0", 3: "8.0", 5: "0.5", 6: "0.25", 7: "0.125"}


def f32(w):
    return struct.unpack("<f", struct.pack("<I", w))[0]


def glf(x):
    if x != x: return "0.0"
    if x in (float("inf"), float("-inf")): return "1e30" if x > 0 else "-1e30"
    s = repr(float(x))
    return s if ("e" in s or "." in s) else s + ".0"


def uni_for(name):
    if name.startswith("program_env["): return "u_env[" + name[12:]
    if name.startswith("program_local["): return "u_local[" + name[14:]
    if name.startswith("state_material_"): return "u_mat_" + name[15:]
    return "u_" + "".join(c if c.isalnum() else "_" for c in name)


def translate(path):
    d = open(path, "rb").read()
    prof, params, ucode, prog = load(d)
    if prof != 7004: return None
    outH0 = prog[29] if len(prog) > 29 else 0
    const_names = {}
    named = {}
    for p in params:
        for off in p["embedded"]:
            const_names[off] = p["name"]
            named[p["name"]] = p
    samplers = {}
    for p in params:
        if p["type"].startswith("sampler"):
            unit = int(p["semantic"][7:]) if p["semantic"].startswith("TEXUNIT") else p["resIndex"]
            samplers[unit] = "Cube" if "CUBE" in p["type"] else "2D"
    words = [struct.unpack(">I", ucode[i:i + 4])[0] for i in range(0, len(ucode), 4)]
    W = lambda w: ((w << 16) | (w >> 16)) & 0xFFFFFFFF
    body = []
    used_tex = set()
    ends = {}
    elses = {}
    i = 0
    ind = "    "
    while i + 4 <= len(words):
        pc = i * 4
        for _ in range(ends.pop(pc, 0)): ind = ind[:-4]; body.append(ind + "}")
        if elses.pop(pc, False): body.append(ind[:-4] + "} else {")
        dst, s0, s1, s2 = (W(x) for x in words[i:i + 4])
        op = bits(dst, 24, 6) | (bits(s1, 31, 1) << 6)
        name = FP_OPS[op] if op < len(FP_OPS) else "OP%02x" % op
        attr = bits(dst, 13, 4)
        has_const = False

        def src(v, which):
            nonlocal has_const
            rt = bits(v, 0, 2)
            if rt == 0:
                r = ("H" if bits(v, 8, 1) else "R") + str(bits(v, 2, 6))
            elif rt == 1:
                nm = INPUTS[attr] if attr < len(INPUTS) else "TEX0"
                r = IN_EXPR.get(nm, "vec4(0.0)")
                if nm.startswith("TEX"): used_tex.add(int(nm[3:]))
            elif rt == 2:
                has_const = True
                cname = const_names.get(pc + 16)
                if cname:
                    r = uni_for(cname)
                else:
                    cw = [W(x) for x in words[i + 4:i + 8]]
                    r = "vec4(%s)" % ", ".join(glf(f32(c)) for c in cw)
            else:
                r = "vec4(0.0)"
            sw = "".join("xyzw"[bits(v, 9 + 2 * k, 2)] for k in range(4))
            if sw != "xyzw": r = "(%s).%s" % (r, sw)
            absb = bits(v, 29, 1) if which == 0 else bits(v, 18, 1)
            if absb: r = "abs(%s)" % r
            if bits(v, 17, 1): r = "(-%s)" % r
            return r

        a = [src(s0, 0), src(s1, 1), src(s2, 2)]
        tn = bits(dst, 17, 4)
        smp = "s%d" % tn
        e = None
        if name in ("NOP", "FENCT", "FENCB"):
            pass
        elif name == "MOV": e = a[0]
        elif name == "MUL": e = "(%s * %s)" % (a[0], a[1])
        elif name == "ADD": e = "(%s + %s)" % (a[0], a[1])
        elif name == "MAD": e = "(%s * %s + %s)" % (a[0], a[1], a[2])
        elif name == "DP3": e = "vec4(dot((%s).xyz, (%s).xyz))" % (a[0], a[1])
        elif name == "DP4": e = "vec4(dot(%s, %s))" % (a[0], a[1])
        elif name == "DP2": e = "vec4(dot((%s).xy, (%s).xy))" % (a[0], a[1])
        elif name == "DP2A": e = "vec4(dot((%s).xy, (%s).xy) + (%s).z)" % (a[0], a[1], a[2])
        elif name == "MIN": e = "min(%s, %s)" % (a[0], a[1])
        elif name == "MAX": e = "max(%s, %s)" % (a[0], a[1])
        elif name in ("SLT", "SGE", "SLE", "SGT", "SNE", "SEQ"):
            fn = {"SLT": "lessThan", "SGE": "greaterThanEqual", "SLE": "lessThanEqual", "SGT": "greaterThan",
                  "SNE": "notEqual", "SEQ": "equal"}[name]
            e = "vec4(%s(%s, %s))" % (fn, a[0], a[1])
        elif name == "SFL": e = "vec4(0.0)"
        elif name == "STR": e = "vec4(1.0)"
        elif name == "FRC": e = "fract(%s)" % a[0]
        elif name == "FLR": e = "floor(%s)" % a[0]
        elif name == "RCP": e = "vec4(1.0 / (%s).x)" % a[0]
        elif name == "RSQ": e = "vec4(inversesqrt(abs((%s).x)))" % a[0]
        elif name == "EX2": e = "vec4(exp2((%s).x))" % a[0]
        elif name == "LG2": e = "vec4(log2((%s).x))" % a[0]
        elif name == "POW": e = "vec4(pow((%s).x, (%s).x))" % (a[0], a[1])
        elif name == "COS": e = "vec4(cos((%s).x))" % a[0]
        elif name == "SIN": e = "vec4(sin((%s).x))" % a[0]
        elif name == "NRM": e = "_nrm(%s)" % a[0]
        elif name == "DIV": e = "(%s / (%s).x)" % (a[0], a[1])
        elif name == "DIVSQ": e = "_divsq(%s, (%s).x)" % (a[0], a[1])
        elif name == "LRP": e = "mix(%s, %s, %s)" % (a[2], a[1], a[0])
        elif name == "DDX": e = "dFdx(%s)" % a[0]
        elif name == "DDY": e = "dFdy(%s)" % a[0]
        elif name in ("TEX", "TXP", "TXL", "TXB", "TXD"):
            kind = samplers.get(tn, "2D")
            samplers.setdefault(tn, kind)
            if kind == "Cube":
                e = "texture(%s, (%s).xyz)" % (smp, a[0])
            elif name == "TXP":
                e = "texture(%s, (%s).xy / (%s).w)" % (smp, a[0], a[0])
            elif name == "TXL":
                e = "textureLod(%s, (%s).xy, (%s).w)" % (smp, a[0], a[0])
            elif name == "TXB":
                e = "texture(%s, (%s).xy, (%s).w)" % (smp, a[0], a[0])
            else:
                e = "texture(%s, (%s).xy)" % (smp, a[0])
        elif name == "KIL":
            pass
        elif name == "IFE":
            pass
        else:
            e = "vec4(0.0) /* unsupported %s */" % name

        lt, eq, gr = bits(s0, 18, 1), bits(s0, 19, 1), bits(s0, 20, 1)
        ccr = "CC1" if bits(s0, 31, 1) else "CC0"
        csw = "".join("xyzw"[bits(s0, 21 + 2 * k, 2)] for k in range(4))
        def cmp(comp):
            c = "%s.%s" % (ccr, csw[comp])
            if lt and eq and gr: return None
            if not (lt or eq or gr): return "false"
            parts = []
            if lt: parts.append("%s < 0.0" % c)
            if eq: parts.append("%s == 0.0" % c)
            if gr: parts.append("%s > 0.0" % c)
            return "(" + " || ".join(parts) + ")"
        if name == "KIL":
            cs = [cmp(k) for k in range(4)]
            body.append(ind + ("discard;" if cs[0] is None else "if (%s) discard;" % " || ".join(cs)))
        elif name == "IFE":
            cs = cmp(0)
            body.append(ind + "if (%s) {" % (cs or "true"))
            ind += "    "
            else_pc = (s1 & 0x7FFFFFFF) << 2
            end_pc = s2 << 2
            if else_pc != end_pc: elses[else_pc] = True
            ends[end_pc] = ends.get(end_pc, 0) + 1
        elif e is not None:
            sc = bits(s1, 28, 3)
            if sc in SC: e = "(%s * %s)" % (e, SC[sc])
            if bits(dst, 31, 1): e = "clamp(%s, 0.0, 1.0)" % e
            body.append(ind + "t = %s;" % e)
            nodst = bits(dst, 30, 1)
            ri = bits(dst, 1, 6)
            dreg = None if nodst or ri == 63 else ("H" if bits(dst, 7, 1) else "R") + str(ri)
            mask = [k for k in range(4) if bits(dst, 9 + k, 1)]
            for k in mask:
                c = "xyzw"[k]
                cnd = cmp(k)
                stmts = []
                if dreg: stmts.append("%s.%s = t.%s;" % (dreg, c, c))
                if bits(dst, 8, 1): stmts.append("%s.%s = t.%s;" % ("CC1" if bits(s0, 30, 1) else "CC0", c, c))
                if not stmts: continue
                if cnd is None: body.append(ind + " ".join(stmts))
                else: body.append(ind + "if %s { %s }" % (cnd, " ".join(stmts)))
        i += 8 if has_const else 4
        if bits(dst, 0, 1):
            break
    while ind != "    ":
        ind = ind[:-4]; body.append(ind + "}")
    regs = sorted(set(w for line in body for w in __import__("re").findall(r"\b([RH]\d+)\b", line)) | {"R0", "H0"})
    out = ["#version 300 es", "precision highp float;", "precision highp int;"]
    out += ["in vec4 v_col0;", "in vec4 v_col1;", "in float v_fog;"] + ["in vec4 v_tex%d;" % k for k in range(10)]
    out += ["uniform vec4 u_env[64];", "uniform vec4 u_local[64];"]
    for m in ("diffuse", "ambient", "specular", "emission", "shininess"):
        out.append("uniform vec4 u_mat_%s;" % m)
    for nm in sorted(named):
        u = uni_for(nm)
        if not (u.startswith("u_env[") or u.startswith("u_local[") or u.startswith("u_mat_")):
            out.append("uniform vec4 %s; // %s default=%s" % (u, nm, named[nm].get("default")))
    for unit in sorted(samplers):
        out.append("uniform sampler%s s%d;" % (samplers[unit], unit))
    out += ["out vec4 o_color;",
            "vec4 _nrm(vec4 v) { float d = dot(v.xyz, v.xyz); return d > 0.0 ? vec4(v.xyz * inversesqrt(d), v.z * inversesqrt(d)) : vec4(0.0); }",
            "vec4 _divsq(vec4 a, float b) { return mix(a * inversesqrt(abs(b)), vec4(0.0), equal(a, vec4(0.0))); }",
            "void main() {",
            "    vec4 t = vec4(0.0); vec4 CC0 = vec4(0.0); vec4 CC1 = vec4(0.0);",
            "    vec4 " + ", ".join("%s = vec4(0.0)" % r for r in regs) + ";"]
    out += body
    out += ["    o_color = %s;" % ("H0" if outH0 else "R0"), "}"]
    return "\n".join(out)


if __name__ == "__main__":
    src = translate(sys.argv[1])
    print(src if src else "// not a fragment program")
