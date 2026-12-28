#!/usr/bin/env python3
import os, re, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from fp2glsl import translate

FSH = "/tmp/fsh"


RAMP_RE = re.compile(r"texture\(g_normal, (\(\([A-Z0-9]+\)\.[xyzw]+\)\.xy|\([A-Z0-9]+\)\.xy)\)")

def body_of(var_file, fname, smp_map, ramp=False):
    src = translate(os.path.join(FSH, var_file))
    lines = src.split("\n")
    a = lines.index("void main() {")
    body = lines[a + 1:-1]
    out = []
    for l in body:
        l = re.sub(r"o_color = (.*);", r"return \1;", l)
        for k, v in smp_map.items():
            l = re.sub(r"\bs%d\b" % k, v, l)
        l = ENV_RE.sub(r"_fenv(\1)", l)
        if ramp: l = RAMP_RE.sub(r"texture(g_normal, _fr(\1))", l)
        out.append(l)
    return "vec4 %s() {\n%s\n}\n" % (fname, "\n".join(out))


STAGE_SMP = {0: "g_diffuse", 1: "g_mask", 2: "g_normal", 3: "g_specular", 5: "g_envmap", 7: "g_diffuse"}
ENV_RE = re.compile(r"texture\(g_envmap, \(([A-Z0-9]+)\)\.xyz\)")
CHARA_SMP = {0: "g_diffuse", 2: "g_normal", 3: "g_specular", 7: "g_diffuse"}

GLOBALS = """// layout(binding = 4) uniform sampler2D g_fenv2d;
uniform sampler2D g_fenv2d;
vec2 _fr(vec2 c) { return int(g_light_env_proj_position.w + 0.5) == 100 ? vec2(c.x, 1.0 - c.y) : c; }
vec4 _fenv(vec4 c) { return bitfieldExtract(g_shader_flags.w, 30, 1) == 1 ? texture(g_fenv2d, c.xy) : texture(g_envmap, c.xyz); }
vec4 v_col0, v_col1, v_tex0, v_tex1, v_tex2, v_tex3, v_tex4, v_tex5, v_tex6, v_tex7, v_tex8, v_tex9;
float v_fog;
vec4 u_env[32];
vec4 u_local[8];
vec4 u_mat_diffuse, u_mat_ambient, u_mat_specular, u_mat_emission, u_mat_shininess;
vec4 _nrm(vec4 v) { float d = dot(v.xyz, v.xyz); return d > 0.0 ? vec4(v.xyz * inversesqrt(d), v.z * inversesqrt(d)) : vec4(0.0); }
vec4 _divsq(vec4 a, float b) { return mix(a * inversesqrt(abs(b)), vec4(0.0), equal(a, vec4(0.0))); }
"""


def stage_main(L):
    funcs = []
    sel = []
    for d4 in (0, 1, 2):
        for d5 in (0, 1):
            for d7 in (0, 1):
                var = "%d000%d%d0%d00" % (L, d4, d5, d7)
                path = "stage_blinn.%s.fp" % var
                if not os.path.exists(os.path.join(FSH, path)):
                    alt = "%d000%d%d0%d00" % (L, d4, 0, d7)
                    if os.path.exists(os.path.join(FSH, "stage_blinn.%s.fp" % alt)): path = "stage_blinn.%s.fp" % alt
                    else: continue
                fn = "F_stage_%d_%d_%d_%d" % (L, d4, d5, d7)
                funcs.append(body_of(path, fn, STAGE_SMP))
                sel.append("    if (d4 == %d && d5 == %d && d7 == %d) o = %s();" % (d4, d5, d7, fn))
    main = """void main() {
    vec4 sdiff = vec4(1.0), sspec = vec4(1.0);
    v_col0 = vec4(1.0); v_col1 = vec4(0.0);
    v_tex0 = vec4(mobileVarying3.xy, 0.0, 1.0);
    v_tex1 = vec4(mobileVarying3.zw, 0.0, 1.0);
    v_tex2 = vec4(0.0); v_tex3 = vec4(0.0); v_tex4 = vec4(0.0); v_tex7 = vec4(0.0);
    v_tex5 = vec4(mobileVarying0, 0.0);
    v_tex6 = vec4(mobileVarying4, 0.0);
    v_tex8 = mobileVarying7;
    v_tex9 = vec4((SHADER_FLAGS_FOG == 2 || SHADER_FLAGS_FOG == 3) ? g_fog_height_color.rgb : g_fog_depth_color.rgb, 0.0);
    v_fog = mobileVarying5.w;
    for (int i = 0; i < 32; ++i) u_env[i] = vec4(0.0);
    u_env[8] = vec4(1.0);
    u_env[15] = vec4(normalize(g_light_stage_dir.xyz), 0.0);
    u_env[16] = g_light_env_stage_diffuse * sdiff.x;
    u_env[17] = g_light_env_stage_specular * sspec.x;
    u_env[18] = g_light_env_reflect_ambient;
    float fm1 = g_fresnel_coefficients.x / 0.0984;
    if (fm1 < -0.5) fm1 = 6.0; // fresnel 0: F takes a scene default [GUESS: 7]
    u_local[0] = vec4(fm1 * 0.11875, 0.05, fm1, 1.0);
    for (int i = 1; i < 8; ++i) u_local[i] = vec4(0.0);
    u_mat_diffuse = vec4(g_material_state_diffuse.rgb * g_material_state_diffuse.rgb, g_material_state_diffuse.a);
    u_mat_ambient = vec4(g_material_state_ambient.rgb * g_material_state_ambient.rgb, g_material_state_ambient.a);
    u_mat_specular = vec4(g_material_state_specular.rgb * g_material_state_specular.rgb, g_material_state_specular.w);
    u_mat_emission = vec4(g_material_state_emission.rgb, 1.0);
    u_mat_shininess = vec4(g_shininess.x, (g_shininess.x + 9.0) / 9.0, 0.0, 1.0);
    int d4 = int(SHADER_FLAGS_TEX_COLOR), d5 = int(SHADER_FLAGS_TEX_SPECULAR), d7 = int(SHADER_FLAGS_TEX_ENVMAP);
    vec4 o = vec4(0.0);
%s
    int fdbg = int(g_light_env_proj_position.w + 0.5);
    if (fdbg == 5) o = vec4(pow(texture(g_diffuse, v_tex0.xy).rgb, vec3(2.0)), 1.0);
    if (fdbg == 15) { vec3 n = normalize(v_tex5.xyz), e = normalize(v_tex6.xyz); o = vec4(pow(_fenv(vec4(2.0 * dot(n, e) * n - e, 0.0)).rgb, vec3(2.0)), 1.0); }
    if (fdbg == 16) o = vec4(vec3(v_fog * v_fog), 1.0);
    if (fdbg == 17) o = vec4(u_env[17].rgb * u_env[17].rgb * 0.25, 1.0);
    if (fdbg == 4) o = vec4(pow(texture(g_specular, v_tex0.xy).rgb, vec3(2.0)), 1.0);
    if (fdbg == 6) o = vec4(pow(texture(g_normal, v_tex0.xy).rgb, vec3(2.0)), 1.0);
    if (fdbg == 7) o = vec4(pow(normalize(v_tex5.xyz) * 0.5 + 0.5, vec3(2.0)), 1.0);
    if (fdbg == 8) o = vec4(vec3(pow(clamp(dot(normalize(v_tex5.xyz), normalize(u_env[11].xyz)) * 0.5 + 0.5, 0.0, 1.0), 2.0)), 1.0);
    if (fdbg == 9) o = vec4(vec3(pow(clamp(dot(normalize(v_tex5.xyz), normalize(v_tex6.xyz)), 0.0, 1.0), 2.0)), 1.0);
    if (fdbg == 10) o = vec4(vec3(pow(texture(g_specular, v_tex0.xy).a, 2.0)), 1.0);
    if (fdbg == 11) o = vec4(pow(u_env[19].rgb * 0.5, vec3(2.0)), 1.0);
    result.rgb = sqrt(max(o.rgb, vec3(0.0)));
    result.a = o.a;
    #if ALPHA_TEST_DEF
        if (result.a < min(g_max_alpha.z, 0.5))
            discard;
    #endif
}
""" % "\n".join(sel)
    return GLOBALS + "\n".join(funcs) + main


def chara_main():
    funcs = [body_of("chara.000000.fp", "F_chara_0", CHARA_SMP, True), body_of("chara.000100.fp", "F_chara_tc", CHARA_SMP, True)]
    main = """void main() {
    v_col0 = vec4(1.0); v_col1 = vec4(0.0);
    v_tex0 = vec4(mobileVarying3.xy, 0.0, 1.0);
    v_tex1 = vec4(0.0); v_tex2 = vec4(0.0); v_tex3 = vec4(0.0); v_tex4 = vec4(0.0); v_tex7 = vec4(0.0);
    v_tex5 = vec4(mobileVarying0, 0.0);
    v_tex6 = vec4(mobileVarying4, 0.0);
    v_tex8 = vec4(1.0);
    v_tex9 = vec4(0.0);
    v_fog = 0.0; // F characters: no texture-driven chara fog
    for (int i = 0; i < 32; ++i) u_env[i] = vec4(0.0);
    u_env[11] = vec4(normalize(g_chara_f_dir.xyz), 0.0);
    u_env[12] = g_chara_f_diffuse;
    u_env[13] = g_npr_cloth_spec_color;
    u_env[14] = vec4(g_chara_f_ambient.rgb * 1.2, g_chara_f_ambient.a); // EBOOT 0x33ac78: light 0 ambient x1.2
    u_env[19] = g_light_env_proj_specular;
    u_env[22] = vec4(g_chara_tc_param.xyz, 0.0);
    { int fd = int(g_light_env_proj_position.w + 0.5); if (fd == 12 || fd == 14) u_env[19] = vec4(0.0); if (fd == 13 || fd == 14) u_env[13] = vec4(0.0); }
    for (int i = 0; i < 8; ++i) u_local[i] = vec4(0.0);
    u_mat_diffuse = vec4(g_material_state_diffuse.rgb * g_material_state_diffuse.rgb, g_material_state_diffuse.a);
    u_mat_ambient = vec4(g_material_state_ambient.rgb * g_material_state_ambient.rgb, g_material_state_ambient.a);
    u_mat_specular = vec4(g_material_state_specular.rgb * g_material_state_specular.rgb, g_material_state_specular.w);
    u_mat_emission = vec4(g_material_state_emission.rgb, 1.0);
    u_mat_shininess = vec4(g_shininess.x, (g_shininess.x + 9.0) / 9.0, 0.0, 1.0);
    vec4 o = (g_chara_tc_param.w > 0.5) ? F_chara_tc() : F_chara_0();
    int fdbg = int(g_light_env_proj_position.w + 0.5);
    if (fdbg == 5) o = vec4(pow(texture(g_diffuse, v_tex0.xy).rgb, vec3(2.0)), 1.0);
    if (fdbg == 15) { vec3 n = normalize(v_tex5.xyz), e = normalize(v_tex6.xyz); o = vec4(pow(_fenv(vec4(2.0 * dot(n, e) * n - e, 0.0)).rgb, vec3(2.0)), 1.0); }
    if (fdbg == 16) o = vec4(vec3(v_fog * v_fog), 1.0);
    if (fdbg == 17) o = vec4(u_env[17].rgb * u_env[17].rgb * 0.25, 1.0);
    if (fdbg == 4) o = vec4(pow(texture(g_specular, v_tex0.xy).rgb, vec3(2.0)), 1.0);
    if (fdbg == 6) o = vec4(pow(texture(g_normal, v_tex0.xy).rgb, vec3(2.0)), 1.0);
    if (fdbg == 7) o = vec4(pow(normalize(v_tex5.xyz) * 0.5 + 0.5, vec3(2.0)), 1.0);
    if (fdbg == 8) o = vec4(vec3(pow(clamp(dot(normalize(v_tex5.xyz), normalize(u_env[11].xyz)) * 0.5 + 0.5, 0.0, 1.0), 2.0)), 1.0);
    if (fdbg == 9) o = vec4(vec3(pow(clamp(dot(normalize(v_tex5.xyz), normalize(v_tex6.xyz)), 0.0, 1.0), 2.0)), 1.0);
    if (fdbg == 10) o = vec4(vec3(pow(texture(g_specular, v_tex0.xy).a, 2.0)), 1.0);
    if (fdbg == 11) o = vec4(pow(u_env[19].rgb * 0.5, vec3(2.0)), 1.0);
    #if ALPHA_TEST_DEF
        if (o.a < min(g_max_alpha.z, 0.5))
            discard;
    #endif
    result.rgb = sqrt(max(o.rgb, vec3(0.0)));
    if (SHADER_FLAGS_CHARA_COLOR == 1) result.rgb = apply_chara_color(result.rgb);
    result.a = get_max_alpha(o.a);
}
"""
    return GLOBALS + "\n".join(funcs) + main


if __name__ == "__main__":
    out = ["// Generated by gen_fmains.py from Project DIVA F's PS3 fragment programs (RPCS3 decompiler rules)."]
    for L in (0, 1, 2):
        out.append('static const char kFStageMain%d[] = R"FSG(%s)FSG";' % (L, stage_main(L)))
    out.append('static const char kFCharaMainT[] = R"FCT(%s)FCT";' % chara_main())
    open(sys.argv[1], "w").write("\n".join(out) + "\n")
    print("wrote", sys.argv[1])
