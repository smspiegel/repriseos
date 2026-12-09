# SPDX-License-Identifier: GPL-3.0-only
main_SOURCES := main.c metadata_draw.c native_glyphs.c hebrew_visual.c bidi_vendor.c
EXTRA_CFLAGS := -Ivendor/SheenBidi/Headers -Icompat -ffunction-sections -fdata-sections
include $(or $(SDK),$(error set SDK to the RepriseOS v0.5.1 RVX SDK))/rv.mk
