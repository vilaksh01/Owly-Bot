# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
# Two things in LVGL 9.6 that make every label slow, patched in the downloaded copy (measured in docs/RELIABILITY.md):
# - The display gets a callback for every label that waits to be laid out. Taking one away searches them all, and every
#   redraw request walks them, so each label costs more the more there are. Here they are a linked list behind one
#   callback, as Owly has one display. LVGL's next version lays out in another way and does not need this.
# - Every letter, English too, is looked for three times in a table of Arabic letters, before their shapes are joined.
#   Here only a letter from the parts of Unicode that are in the table is.
from pathlib import Path

Import("env")

folder = Path(env.subst("$PROJECT_LIBDEPS_DIR"), env.subst("$PIOENV"), "lvgl/src")
fields = "    lv_point_t text_size;\n};\n"
declared = "static void update_layout_completed_cb(lv_event_t * e);\n"
mark = """        lv_display_t * disp = lv_obj_get_display(obj);
        lv_display_add_event_cb(disp, update_layout_completed_cb, LV_EVENT_UPDATE_LAYOUT_COMPLETED, obj);
"""
gone = """    lv_display_t * disp = lv_obj_get_display(obj);
    lv_display_remove_event_cb_with_user_data(disp, update_layout_completed_cb, obj);
}
"""
done = """    lv_obj_t * obj = lv_event_get_user_data(e);
    lv_label_t * label = (lv_label_t *)obj;

    lv_display_t * disp = lv_obj_get_display(obj);
    lv_display_remove_event_cb_with_user_data(disp, update_layout_completed_cb, obj);
    if(!label->need_refr_text) return;
    label->need_refr_text = false;
    lv_label_refr_text(obj);
"""
index = "static uint32_t lv_ap_get_char_index(uint16_t c)\n{\n"
patches = {
    "widgets/label/lv_label_private.h": {
        fields: """    lv_point_t text_size;
    struct _lv_label_t * owly_next;   /* the label that waits after this one */
    struct _lv_label_t ** owly_link;  /* what points at this one, or NULL when it is not waiting */
};
""",
    },
    "widgets/label/lv_label.c": {
        declared: declared
        + """
static lv_label_t * owly_waiting;
static void owly_link(lv_label_t * label, lv_label_t ** at)
{
    label->owly_next = *at;
    label->owly_link = at;
    if(*at) (*at)->owly_link = &label->owly_next;
    *at = label;
}
static void owly_unlink(lv_label_t * label)
{
    if(!label->owly_link) return;
    *label->owly_link = label->owly_next;
    if(label->owly_next) label->owly_next->owly_link = label->owly_link;
    label->owly_link = NULL;
}
""",
        mark: """        static lv_display_t * asked;
        lv_display_t * disp = lv_obj_get_display(obj);
        if(disp != asked) {
            asked = disp;
            lv_display_add_event_cb(disp, update_layout_completed_cb, LV_EVENT_UPDATE_LAYOUT_COMPLETED, NULL);
        }
        owly_link(label, &owly_waiting);
""",
        gone: "    owly_unlink(label);\n}\n",
        done: """    /* one that is marked again meanwhile waits for the next layout, as before */
    lv_label_t * now = owly_waiting;
    owly_waiting = NULL;
    if(now) now->owly_link = &now;
    while(now) {
        lv_label_t * label = now;
        owly_unlink(label);
        label->need_refr_text = false;
        lv_label_refr_text((lv_obj_t *)label);
    }
""",
    },
    "misc/lv_text_ap.c": {
        index: index
        + "    if(c < 0x0622 || (c > 0x06F9 && c < 0xFB50)) return LV_UNDEF_ARABIC_PERSIAN_CHARS; /* owly */\n",
    },
}

for name, changes in patches.items():
    path = folder / name
    source = path.read_text(encoding="utf-8")
    if "owly" in source:
        continue
    for old, new in changes.items():
        assert source.count(old) == 1, f"{name} changed: check tools/fast_labels.py"
        source = source.replace(old, new)
    path.write_text(source, encoding="utf-8")
