/* Home Tabs - puts the tab script into nexHEN's home screen part. GPL-3.0-or-later */
#pragma once
#include <stdbool.h>
#include <stddef.h>

#define TABS_MARK "/* Home Tabs, GPL-3 */"

/* true when the bytes are a whole nexHEN shellui.elf this version knows how to change */
bool patch_supported(const char *elf, size_t size, char *why, size_t whylen);
/* true when the bytes already hold our script */
bool patch_present(const char *elf, size_t size);
/* a changed copy, same size (malloc), or NULL; *room is the bytes left over, or how many are missing (negative) */
/* the drawn style is only for the page: the home screen gets pictures of it */
#define PAGE_ONLY "\"look\":{"
bool drop_list(char *s, const char *key);
char *patch_make(const char *elf, size_t size, const char *config, long *room, char *why, size_t whylen);
/* strict check: one JSON object, plain ASCII, nothing else */
bool json_object_ok(const char *text, size_t length);
