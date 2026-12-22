#ifndef NKBBS_MENU_CACHE_H
#define NKBBS_MENU_CACHE_H
#include <stdint.h>

/* Store string offsets, never pointers or executable addresses, on disk. */
enum { MENU_ITEMS = 256, MENU_KEYS = 256, MENU_BYTES = 20480 };
struct menu_entry {
    int32_t line, col, level;
    uint32_t name, desc, arg, command;
};
struct menu_key {
    uint32_t key, text;
    int32_t value;
};
struct menu_config {
    uint32_t version, count, keys, used;
    struct menu_entry items[MENU_ITEMS];
    struct menu_key vars[MENU_KEYS];
    char strings[MENU_BYTES];
};

int menu_load(struct menu_config *, const char *config, const char *cache, int rebuild);
int menu_index(const struct menu_config *, const char *name);
char *menu_text(struct menu_config *, const char *name);
#endif
