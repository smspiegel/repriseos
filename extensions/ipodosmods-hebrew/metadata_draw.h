/* SPDX-License-Identifier: GPL-3.0-only */

#ifndef IPODOSMODS_METADATA_DRAW_H
#define IPODOSMODS_METADATA_DRAW_H

#include "rv_api.h"

/* Draws one visual-order line and returns the width beyond its viewport. */
int metadata_draw_line(const char *text, int x, int y, int width, int offset, rv_color color);

#endif
