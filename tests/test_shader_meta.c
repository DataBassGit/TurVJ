/* Tests for core/shader_meta.c (shader file header, final source) and
 * core/tempo.c (tap tempo). */
#include "core/shader_meta.h"
#include "core/tempo.h"
#include "t.h"

#include <math.h>
#include <string.h>

static int near(double a, double b)
{
    return fabs(a - b) < 1e-4;
}

int main(void)
{
    tv_shader_meta m;
    char err[128];

    const char *good = "// @name Plasma\r\n"
                       "// @type effect\n"
                       "\n"
                       "//   @scale 0.5\n"
                       "// plain comment\n"
                       "// @param speed 0 4 1 Motion speed\n"
                       "// @param hue -1 1 0\n"
                       "vec4 render(vec2 uv) { return vec4(speed, hue, 0.0, 1.0); }\n"
                       "// @param late 0 1 0\n";
    CHECK(tv_shader_meta_parse(good, "file.frag", &m, err, sizeof err) == 0);
    CHECK(!strcmp(m.name, "Plasma") && m.type == TV_SHADER_EFFECT && near(m.scale, 0.5));
    CHECK(m.n_params == 2); /* the @param after the code is not a header line */
    CHECK(!strcmp(m.params[0].name, "speed") && !strcmp(m.params[0].label, "Motion speed"));
    CHECK(near(m.params[0].min, 0) && near(m.params[0].max, 4) && near(m.params[0].def, 1));
    CHECK(!strcmp(m.params[1].label, "hue") && near(m.params[1].min, -1));

    CHECK(tv_shader_meta_parse("vec4 render(vec2 uv){return vec4(0.0);}", "x.frag", &m, err, sizeof err) == 0);
    CHECK(!strcmp(m.name, "x.frag") && m.type == TV_SHADER_SOURCE && near(m.scale, 1.0) && m.n_params == 0);
    CHECK(tv_shader_meta_parse("", NULL, &m, err, sizeof err) == 0);

    /* malformed headers are rejected with the line number */
    CHECK(tv_shader_meta_parse("// @type banana\n", "f", &m, err, sizeof err) == -1);
    CHECK(strstr(err, "line 1") != NULL);
    CHECK(tv_shader_meta_parse("\n// @scale 3\n", "f", &m, err, sizeof err) == -1);
    CHECK(strstr(err, "line 2") != NULL);
    CHECK(tv_shader_meta_parse("// @param 1bad 0 1 0\n", "f", &m, err, sizeof err) == -1);
    CHECK(tv_shader_meta_parse("// @param a 0 1\n", "f", &m, err, sizeof err) == -1);
    CHECK(tv_shader_meta_parse("// @param a 1 0 0.5\n", "f", &m, err, sizeof err) == -1);
    CHECK(tv_shader_meta_parse("// @param a 0 1 2\n", "f", &m, err, sizeof err) == -1);
    CHECK(tv_shader_meta_parse("// @param a 0 1 x\n", "f", &m, err, sizeof err) == -1);
    CHECK(tv_shader_meta_parse("// @param a 0 1 0\n// @param a 0 1 0\n", "f", &m, err, sizeof err) == -1);
    CHECK(tv_shader_meta_parse("// @param a 0 1 0\n// @param b 0 1 0\n// @param c 0 1 0\n// @param d 0 1 0\n"
                               "// @param e 0 1 0\n// @param f 0 1 0\n// @param g 0 1 0\n// @param h 0 1 0\n"
                               "// @param i 0 1 0\n",
                               "f", &m, err, sizeof err) == -1);
    CHECK(tv_shader_meta_parse("// @name\n", "f", &m, err, sizeof err) == -1);
    CHECK(tv_shader_meta_parse("// @bogus 1\n", "f", &m, err, sizeof err) == -1);
    CHECK(tv_shader_meta_parse("// @filter nearest\n", "f", &m, err, sizeof err) == 0 && m.nearest == 1);
    CHECK(tv_shader_meta_parse("// @filter linear\n", "f", &m, err, sizeof err) == 0 && m.nearest == 0);
    CHECK(m.text == 0 && tv_shader_meta_parse("// @text\n", "f", &m, err, sizeof err) == 0 && m.text == 1);
    CHECK(tv_shader_meta_parse("// @filter cubic\n", "f", &m, err, sizeof err) == -1);

    /* final source: defines for the parameters, #line, the code, a main */
    CHECK(tv_shader_meta_parse(good, "file.frag", &m, err, sizeof err) == 0);
    static char out[8192];
    size_t n = tv_shader_build_fragment(&m, good, out, sizeof out);
    CHECK(n > 0 && n == strlen(out));
    CHECK(strncmp(out, "#version 300 es\n", 16) == 0);
    CHECK(strstr(out, "#define speed (u_p.x)\n") != NULL);
    CHECK(strstr(out, "#define hue (u_p.y)\n") != NULL);
    const char *line = strstr(out, "#line 1\n");
    CHECK(line != NULL && strncmp(line + 8, "// @name Plasma", 15) == 0);
    CHECK(strstr(out, "void main()") != NULL);
    CHECK(tv_shader_build_fragment(&m, good, out, 100) == 0); /* too small */
    CHECK(strstr(out, "flat in vec4 k0") == NULL);

    /* @prepare: the same file becomes a vertex shader too */
    const char *prep = "// @prepare\n// @param speed 0 4 1\n#ifdef TV_VERTEX\nvoid prepare(){ k0.x = speed; }\n#else\n"
                       "vec4 render(vec2 uv){ return k0; }\n#endif\n";
    CHECK(tv_shader_meta_parse(prep, "p.frag", &m, err, sizeof err) == 0 && m.prepare == 1);
    n = tv_shader_build_fragment(&m, prep, out, sizeof out);
    CHECK(n > 0 && strstr(out, "flat in vec4 k0") != NULL && strstr(out, "TV_VERTEX 1") == NULL);
    n = tv_shader_build_vertex(&m, prep, out, sizeof out);
    CHECK(n > 0 && n == strlen(out) && strstr(out, "#define TV_VERTEX 1\n") != NULL);
    CHECK(strstr(out, "flat out vec4 k4") != NULL && strstr(out, "#define speed (u_p.x)\n") != NULL);
    CHECK(strstr(out, "prepare(); }") != NULL && tv_shader_build_vertex(&m, prep, out, 100) == 0);
    CHECK(tv_shader_meta_parse(good, "file.frag", &m, err, sizeof err) == 0 && m.prepare == 0);

    /* parameter range mapping */
    CHECK(near(tv_shader_param_value(&m.params[0], 0.5f), 2.0));
    CHECK(near(tv_shader_param_value(&m.params[0], -3.0f), 0.0));
    CHECK(near(tv_shader_param_value(&m.params[0], 9.0f), 4.0));
    CHECK(near(tv_shader_param_normalised(&m.params[1], 0.0f), 0.5));
    CHECK(near(tv_shader_param_normalised(&m.params[1], 50.0f), 1.0));

    /* --- tempo --- */
    tv_tempo t;
    tv_tempo_init(&t, 100.0);
    CHECK(near(t.bpm, 120.0) && near(tv_tempo_beat(&t, 100.5), 1.0));
    CHECK(tv_tempo_tap(&t, 200.0) == 0); /* first tap: no tempo yet */
    CHECK(tv_tempo_tap(&t, 200.5) == 1);
    CHECK(near(t.bpm, 120.0) && near(tv_tempo_beat(&t, 200.5), 0.0));
    CHECK(tv_tempo_tap(&t, 200.9) == 1); /* 0.5 and 0.4 average to 0.45 s */
    CHECK(near(t.bpm, 60.0 / 0.45));
    /* more taps than the window: only the last TV_TEMPO_TAPS count */
    for (int i = 1; i <= 8; i++) {
        tv_tempo_tap(&t, 200.9 + 0.6 * i);
    }
    CHECK(near(t.bpm, 100.0));
    CHECK(near(tv_tempo_beat(&t, 200.9 + 4.8 + 0.6), 1.0));
    /* a long pause starts a new run */
    CHECK(tv_tempo_tap(&t, 300.0) == 0);
    CHECK(near(t.bpm, 100.0));
    /* absurd tempos are ignored */
    CHECK(tv_tempo_tap(&t, 300.01) == 0);
    CHECK(near(t.bpm, 100.0));
    /* setting the tempo keeps the beat position */
    double before = tv_tempo_beat(&t, 310.0);
    tv_tempo_set_bpm(&t, 140.0, 310.0);
    CHECK(near(tv_tempo_beat(&t, 310.0), before) && near(t.bpm, 140.0));
    tv_tempo_set_bpm(&t, 9999.0, 310.0);
    CHECK(near(t.bpm, 300.0));

    T_DONE();
}
