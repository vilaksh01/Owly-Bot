# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
# LVGL reorders every line of every label for right-to-left scripts, even plain English. That cost
# up to a quarter of the drawing time. This patches the downloaded LVGL so only lines that contain
# Hebrew or Arabic letters are reordered.
from pathlib import Path

Import("env")

path = Path(env.subst("$PROJECT_LIBDEPS_DIR"), env.subst("$PIOENV"), "lvgl/src/draw/lv_draw_label.c")
source = path.read_text(encoding="utf-8")

start = "#if LV_USE_BIDI\n        size_t bidi_size = line_end - line_start;\n"
end = "#else\n        const char * bidi_txt = dsc->text + line_start;\n#endif\n"
patched_start = (
    start
    + """        bool owly_rtl = dsc->has_bided;
        for(size_t k = 0; k < bidi_size && !owly_rtl; k++) {
            uint8_t c = (uint8_t)dsc->text[line_start + k];
            owly_rtl = (c >= 0xD6 && c <= 0xDF) || (c == 0xEF && (uint8_t)dsc->text[line_start + k + 1] >= 0xAC);
        }
        char * bidi_buf = NULL;
        const char * bidi_txt = dsc->text + line_start;
        if(owly_rtl) {
            bidi_buf = lv_malloc(bidi_size + 1);
            LV_ASSERT_MALLOC(bidi_buf);
            if(dsc->has_bided) lv_memcpy(bidi_buf, &dsc->text[line_start], bidi_size);
            else lv_bidi_process_paragraph(dsc->text + line_start, bidi_buf, bidi_size, base_dir, NULL, 0);
            bidi_txt = bidi_buf;
        }
"""
)
free = "#if LV_USE_BIDI\n        lv_free(bidi_txt);\n        bidi_txt = NULL;\n#endif\n"

if "owly_rtl" not in source:
    a, b = source.find(start), source.find(end)
    assert 0 <= a < b and source.count(free) == 1, "lv_draw_label.c changed: check tools/fast_bidi.py"
    source = source[:a] + patched_start + source[b:]
    source = source.replace(free, "#if LV_USE_BIDI\n        lv_free(bidi_buf);\n#endif\n")
    path.write_text(source, encoding="utf-8")
