/* Tests for core/outmode.c: reading wlr-randr's mode list and the forced-mode setting. */
#include "core/outmode.h"
#include "t.h"

#include <math.h>
#include <string.h>

static const char *const RANDR = "HDMI-A-1 \"Eizo Nanao Corporation CG3100X 0x0134F241 (HDMI-A-1)\"\n"
                                 "  Make: Eizo Nanao Corporation\n"
                                 "  Physical size: 690x360 mm\n"
                                 "  Enabled: yes\n"
                                 "  Modes:\n"
                                 "    1920x1200 px, 59.950001 Hz (preferred)\n"
                                 "    3840x2160 px, 30.000000 Hz\n"
                                 "    3840x2160 px, 29.969999 Hz\n"
                                 "    1920x1080 px, 60.000000 Hz\n"
                                 "    1920x1080 px, 59.939999 Hz (current)\n"
                                 "    1920x1080 px, 50.000000 Hz\n"
                                 "    1280x720 px, 60.000000 Hz\n"
                                 "  Position: 0,0\n"
                                 "  Scale: 1.000000\n"
                                 "DSI-1 \"(null) (null) (DSI-1)\"\n"
                                 "  Physical size: 70x53 mm\n"
                                 "  Modes:\n"
                                 "    640x480 px, 60.000000 Hz (preferred, current)\n"
                                 "    640x480 px, 120.000000 Hz\n"
                                 "  Position: 640,1080\n";

int main(void)
{
    char c[32];
    tv_outmode m[TV_OUTMODE_MAX];
    int w;
    int h;
    float hz;

    /* connector out of a display name */
    tv_outmode_connector("Eizo Nanao Corporation CG3100X 0x0134F241 (HDMI-A-1)", c, sizeof c);
    CHECK(!strcmp(c, "HDMI-A-1"));
    tv_outmode_connector("(null) (null) (DSI-1)", c, sizeof c);
    CHECK(!strcmp(c, "DSI-1"));
    tv_outmode_connector("HDMI-A-1", c, sizeof c);
    CHECK(!strcmp(c, "HDMI-A-1"));
    tv_outmode_connector(NULL, c, sizeof c);
    CHECK(c[0] == 0);
    tv_outmode_connector("a very long name without brackets", c, 8);
    CHECK(strlen(c) == 7);

    /* the list of one connector; equal sizes at the same whole rate are one entry */
    int n = tv_outmode_parse(RANDR, "HDMI-A-1", m, TV_OUTMODE_MAX);
    CHECK(n == 5);
    CHECK(m[0].w == 1920 && m[0].h == 1200 && m[0].preferred && !m[0].current);
    CHECK(m[1].w == 3840 && fabsf(m[1].hz - 30.0f) < 0.001f);
    /* 60.00 and 59.94 merge, and the one the display is in wins */
    CHECK(m[2].w == 1920 && m[2].h == 1080 && m[2].current && fabsf(m[2].hz - 59.94f) < 0.001f);
    CHECK(m[3].h == 1080 && fabsf(m[3].hz - 50.0f) < 0.001f && !m[3].current);
    CHECK(m[4].w == 1280 && m[4].h == 720);
    /* the other connector, and the physical size line is not a mode */
    n = tv_outmode_parse(RANDR, "DSI-1", m, TV_OUTMODE_MAX);
    CHECK(n == 2 && m[0].w == 640 && m[0].current && m[0].preferred && fabsf(m[1].hz - 120.0f) < 0.001f);
    /* unknown connector, a prefix of a name, nothing at all, a short array */
    CHECK(tv_outmode_parse(RANDR, "HDMI-A-2", m, TV_OUTMODE_MAX) == 0);
    CHECK(tv_outmode_parse(RANDR, "HDMI-A", m, TV_OUTMODE_MAX) == 0);
    CHECK(tv_outmode_parse(NULL, "HDMI-A-1", m, TV_OUTMODE_MAX) == 0);
    CHECK(tv_outmode_parse(RANDR, "", m, TV_OUTMODE_MAX) == 0);
    CHECK(tv_outmode_parse(RANDR, "HDMI-A-1", m, 2) == 2);

    /* nearest refresh rate of the same size */
    n = tv_outmode_parse(RANDR, "HDMI-A-1", m, TV_OUTMODE_MAX);
    CHECK(tv_outmode_pick(m, n, 1920, 1080, 60.0f) == 2);
    CHECK(tv_outmode_pick(m, n, 1920, 1080, 51.0f) == 3);
    CHECK(tv_outmode_pick(m, n, 1280, 720, 24.0f) == 4);
    CHECK(tv_outmode_pick(m, n, 1024, 768, 60.0f) == -1);
    CHECK(tv_outmode_pick(m, 0, 1920, 1080, 60.0f) == -1);

    /* the setting's text */
    CHECK(tv_outmode_setting_parse("1920x1080@59.939999\n", &w, &h, &hz) == 0 && w == 1920 && h == 1080 &&
          fabsf(hz - 59.94f) < 0.001f);
    CHECK(tv_outmode_setting_parse("auto\n", &w, &h, &hz) == 0 && w == 0 && h == 0);
    CHECK(tv_outmode_setting_parse("1920x1080", &w, &h, &hz) == -1 && w == 0);
    CHECK(tv_outmode_setting_parse("0x0@60", &w, &h, &hz) == -1);
    CHECK(tv_outmode_setting_parse("1920x1080@nan", &w, &h, &hz) == -1);
    CHECK(tv_outmode_setting_parse("99999x1080@60", &w, &h, &hz) == -1);
    CHECK(tv_outmode_setting_parse("", &w, &h, &hz) == -1);
    CHECK(tv_outmode_setting_parse(NULL, &w, &h, &hz) == -1);
    tv_outmode_setting_write(1280, 720, 60.0f, c, sizeof c);
    CHECK(!strcmp(c, "1280x720@60.000000"));
    CHECK(tv_outmode_setting_parse(c, &w, &h, &hz) == 0 && w == 1280 && h == 720 && fabsf(hz - 60.0f) < 0.001f);
    tv_outmode_setting_write(0, 0, 0.0f, c, sizeof c);
    CHECK(!strcmp(c, "auto"));

    /* the monitor inside a display name */
    char mon[64];
    tv_outmode_monitor("Eizo Nanao Corporation CG3100X 0x0134F241 (HDMI-A-1)", mon, sizeof mon);
    CHECK(!strcmp(mon, "Eizo Nanao Corporation CG3100X 0x0134F241"));
    tv_outmode_monitor("Invalid Vendor Codename - RTK Verbatim MT15 demoset-1 (HDMI-A-1)", mon, sizeof mon);
    CHECK(!strcmp(mon, "Invalid Vendor Codename - RTK Verbatim MT15 demoset-1"));
    tv_outmode_monitor("Odd (name) monitor (HDMI-A-1)", mon, sizeof mon);
    CHECK(!strcmp(mon, "Odd (name) monitor"));
    tv_outmode_monitor("HDMI-A-1", mon, sizeof mon);
    CHECK(!strcmp(mon, "HDMI-A-1"));
    tv_outmode_monitor("A long monitor name (HDMI-A-1)", mon, 7);
    CHECK(!strcmp(mon, "A long"));
    tv_outmode_monitor(NULL, mon, sizeof mon);
    CHECK(mon[0] == 0);

    /* the file: one line per monitor, a line without a monitor for the rest */
    const char *file = "1280x720@60.000000\n"
                       "1920x1080@60.000000 Eizo CG3100X 0x01\r\n"
                       "auto AIP Projector 0x00000001\n"
                       "rubbish Some Monitor\n";
    CHECK(tv_outmode_file_find(file, "Eizo CG3100X 0x01", &w, &h, &hz) == 2 && w == 1920 && h == 1080);
    CHECK(tv_outmode_file_find(file, "Eizo CG3100X", &w, &h, &hz) == 1 && w == 1280 && h == 720);
    CHECK(tv_outmode_file_find(file, "AIP Projector 0x00000001", &w, &h, &hz) == 2 && w == 0 && h == 0);
    CHECK(tv_outmode_file_find(file, "Verbatim MT15", &w, &h, &hz) == 1 && w == 1280 && fabsf(hz - 60.0f) < 0.001f);
    CHECK(tv_outmode_file_find(file, "Some Monitor", &w, &h, &hz) == 1 && w == 1280); /* its line is damaged */
    CHECK(tv_outmode_file_find(file, "", &w, &h, &hz) == 1 && w == 1280);
    CHECK(tv_outmode_file_find(file, NULL, &w, &h, &hz) == 1 && w == 1280);
    CHECK(tv_outmode_file_find("1920x1080@50.000000 Eizo\n", "Verbatim", &w, &h, &hz) == 0 && w == 0 && h == 0);
    CHECK(tv_outmode_file_find("", "Verbatim", &w, &h, &hz) == 0 && w == 0);
    CHECK(tv_outmode_file_find(NULL, "Verbatim", &w, &h, &hz) == 0 && w == 0);
    /* the file as older versions wrote it: one line, for every monitor */
    CHECK(tv_outmode_file_find("1280x720@60.000000\n", "Eizo", &w, &h, &hz) == 1 && w == 1280 && h == 720);

    char out[256];
    CHECK(tv_outmode_file_set(file, "Eizo CG3100X 0x01", 1280, 720, 50.0f, out, sizeof out) == 0);
    CHECK(!strcmp(out, "1280x720@60.000000\nauto AIP Projector 0x00000001\nrubbish Some Monitor\n"
                       "1280x720@50.000000 Eizo CG3100X 0x01\n"));
    CHECK(tv_outmode_file_find(out, "Eizo CG3100X 0x01", &w, &h, &hz) == 2 && w == 1280 && fabsf(hz - 50.0f) < 0.001f);
    CHECK(tv_outmode_file_find(out, "Verbatim", &w, &h, &hz) == 1 && w == 1280 && fabsf(hz - 60.0f) < 0.001f);
    CHECK(tv_outmode_file_set(out, "New Monitor", 0, 0, 0.0f, out + 128, 128) == 0);
    CHECK(tv_outmode_file_find(out + 128, "New Monitor", &w, &h, &hz) == 2 && w == 0);
    CHECK(tv_outmode_file_find(out + 128, "Eizo CG3100X 0x01", &w, &h, &hz) == 2 && w == 1280);
    /* the general line */
    CHECK(tv_outmode_file_set("1280x720@60.000000\n1920x1080@60.000000 Eizo\n", "", 0, 0, 0.0f, out, sizeof out) == 0);
    CHECK(!strcmp(out, "1920x1080@60.000000 Eizo\nauto\n"));
    CHECK(tv_outmode_file_set(NULL, "Eizo", 1920, 1080, 60.0f, out, sizeof out) == 0);
    CHECK(!strcmp(out, "1920x1080@60.000000 Eizo\n"));
    /* no room, and a name that would break the file */
    CHECK(tv_outmode_file_set(file, "Eizo CG3100X 0x01", 1280, 720, 50.0f, out, 40) == -1);
    CHECK(tv_outmode_file_set(file, "Two\nlines", 1280, 720, 50.0f, out, sizeof out) == -1);

    T_DONE();
}
