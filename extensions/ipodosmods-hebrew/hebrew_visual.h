/* SPDX-License-Identifier: GPL-3.0-only */

#ifndef REPRISE_HEBREW_VISUAL_H
#define REPRISE_HEBREW_VISUAL_H

#include <stddef.h>

/* Returns text unchanged by returning its original pointer when a visual
 * copy is unnecessary or does not fit. The output buffer is caller-owned. */
const char *hebrew_visual_order(const char *text, char *output, size_t capacity);

#endif
