// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
/* LVGL settings. Anything not set here keeps LVGL's default. */
#ifndef LV_CONF_H
#define LV_CONF_H

#define LV_COLOR_FORMAT_DEFAULT LV_COLOR_FORMAT_RGB565
#define LV_USE_STDLIB_MALLOC LV_STDLIB_CUSTOM /* external RAM: src/hal/lv_memory.cpp */
#define LV_DEF_REFR_PERIOD 16

/* One render thread: splitting shapes across both cores measured slower here. */
#define LV_DRAW_SW_SUPPORT_RGB565_SWAPPED 1 /* render in the panel's byte order */
#define LV_DRAW_SW_CIRCLE_CACHE_SIZE 12     /* dot-matrix text is all circles */
#define LV_USE_LOG 0
#define LV_WIDGETS_HAS_DEFAULT_VALUE 0 /* else each new label starts as "Text", which is measured for nothing */

#define LV_FONT_MONTSERRAT_12 1
#define LV_FONT_MONTSERRAT_14 1
#define LV_FONT_MONTSERRAT_16 1
#define LV_FONT_MONTSERRAT_20 1
#define LV_FONT_MONTSERRAT_32 1
#define LV_FONT_MONTSERRAT_48 1
#define LV_FONT_SOURCE_HAN_SANS_SC_16_CJK 1  // fallbacks for other alphabets, see src/fonts.h
#define LV_FONT_DEJAVU_16_PERSIAN_HEBREW 1
#define LV_USE_BIDI 1
#define LV_BIDI_BASE_DIR_DEF LV_BASE_DIR_AUTO
#define LV_USE_ARABIC_PERSIAN_CHARS 1
#define LV_FONT_UNSCII_8 1
#define LV_FONT_UNSCII_16 1

#define LV_USE_QRCODE 1
#define LV_USE_SNAPSHOT 1  // icons kept as pictures, see src/ui/views/bubble_view.cpp
#define LV_USE_IMGFONT 1  // emoji are pictures, see src/ui/emoji.cpp

/* LVGL's default on a failed check is to loop forever. Restart instead. */
#define LV_ASSERT_USE_CUSTOM_INCLUDE 1
#define LV_ASSERT_CUSTOM_INCLUDE <stdlib.h>
#define LV_ASSERT_HANDLER abort();
#define LV_BUILD_EXAMPLES 0
#endif
