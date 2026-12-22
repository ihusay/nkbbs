#include "menu_cache.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define MENU_VERSION 0x4e4b0001

static const struct menu_key *lookup(const struct menu_config *m, const char *name)
{
    for (unsigned i = 0; i < m->keys; i++)
        if (!strcmp(m->strings + m->vars[i].key, name))
            return m->vars + i;
    return NULL;
}

char *menu_text(struct menu_config *m, const char *name)
{
    const struct menu_key *k = lookup(m, name);
    return k ? m->strings + k->text : NULL;
}

int menu_index(const struct menu_config *m, const char *name)
{
    const struct menu_key *k = lookup(m, name);
    if (!k || strcmp(m->strings + k->text, "menu") || (unsigned)k->value >= m->count)
        return -1;
    return k->value;
}

static int eval(const struct menu_config *m, const char *str)
{
    const struct menu_key *k = lookup(m, str);
    return k ? k->value : (int)strtol(str, NULL, 0);
}

static unsigned add(struct menu_config *m, const char *s)
{
    size_t n = strlen(s) + 1;
    unsigned pos = m->used;
    if (n > MENU_BYTES - pos)
        return MENU_BYTES;
    memcpy(m->strings + pos, s, n);
    m->used += n;
    return pos;
}

static int add_key(struct menu_config *m, const char *key, const char *text, int value)
{
    if (m->keys >= MENU_KEYS)
        return -1;
    struct menu_key *k = m->vars + m->keys++;
    k->key = add(m, key);
    k->text = add(m, text);
    k->value = value;
    return k->key < MENU_BYTES && k->text < MENU_BYTES ? 0 : -1;
}

static int parse_menu(struct menu_config *m, FILE *fp, const char *name)
{
    if (add_key(m, name, "menu", m->count))
        return -1;
    char line[512];
    while (fgets(line, sizeof line, fp)) {
        if (m->count == MENU_ITEMS)
            return -1;
        if (*line == '%') {
            m->items[m->count++].level = -1;
            return 0;
        }
        char *rest, *cmd = strtok_r(line, " \t\r\n", &rest);
        if (!cmd || *cmd == '#')
            continue;
        char *arg[5] = {"", "", "", "", ""};
        for (int i = 0; i < 5; i++) {
            char *s = strtok_r(NULL, ",\r\n", &rest);
            if (!s)
                break;
            s += strspn(s, " \t");
            if (*s == '"') {
                s++;
                s[strcspn(s, "\"")] = 0;
            } else {
                s[strcspn(s, " \t")] = 0;
            }
            arg[i] = s;
        }
        struct menu_entry *e = m->items + m->count++;
        e->line = eval(m, arg[0]);
        e->col = eval(m, arg[1]);
        if (*cmd == '@' || *cmd == '!') {
            e->level = eval(m, arg[2]);
            e->name = add(m, arg[3]);
            e->desc = add(m, arg[4]);
            e->command = add(m, *cmd == '@' ? cmd + 1 : "domenu");
            e->arg = *cmd == '@' ? e->name : add(m, cmd + 1);
        } else {
            e->level = -2;
            e->name = add(m, cmd);
            e->desc = add(m, arg[2]);
        }
    }
    return -1;
}

static int parse(struct menu_config *m, const char *file, int depth)
{
    if (depth > 8)
        return -1;
    FILE *fp = fopen(file, "r");
    if (!fp)
        return -1;
    int rc = 0;
    char line[512];
    while (!rc && fgets(line, sizeof line, fp)) {
        char *rest, *key = strtok_r(line, " \t=\r\n", &rest);
        if (!key)
            continue;
        if (!strcmp(key, "#include")) {
            char *path = strtok_r(NULL, " \t\"\r\n", &rest);
            rc = path ? parse(m, path, depth + 1) : -1;
        } else if (!strcmp(key, "%menu")) {
            char *name = strtok_r(NULL, " \t\r\n", &rest);
            rc = name ? parse_menu(m, fp, name) : -1;
        } else if (*key == '%') {
            /* Screen blocks are plain ANSI bytes, terminated by a percent line. */
            if (add_key(m, key + 1, "", -1)) {
                rc = -1;
                break;
            }
            while (fgets(line, sizeof line, fp) && line[0] != '%') {
                m->used--;
                if (add(m, line) == MENU_BYTES) {
                    rc = -1;
                    break;
                }
            }
        } else if (*key != '#') {
            rest += strspn(rest, " \t=");
            if (*rest == '"') {
                rest++;
                rest[strcspn(rest, "\"")] = 0;
                rc = add_key(m, key, rest, atoi(rest));
            } else if (*rest && *rest != '#') {
                int value = 0;
                rest[strcspn(rest, "#")] = 0;
                char *token;
                while ((token = strtok_r(NULL, ", \t\r\n", &rest)))
                    value |= eval(m, token);
                rc = add_key(m, key, "", value);
            }
        }
    }
    if (ferror(fp))
        rc = -1;
    fclose(fp);
    return rc;
}

static int valid(const struct menu_config *m)
{
    if (m->version != MENU_VERSION || !m->count || m->count > MENU_ITEMS ||
        m->keys > MENU_KEYS || !m->used || m->used > MENU_BYTES ||
        m->strings[m->used - 1] || m->items[m->count - 1].level != -1)
        return 0;
    for (unsigned i = 0; i < m->keys; i++)
        if (m->vars[i].key >= m->used || m->vars[i].text >= m->used)
            return 0;
    for (unsigned i = 0; i < m->count; i++) {
        const struct menu_entry *e = &m->items[i];
        if (e->name >= m->used || e->desc >= m->used ||
            e->arg >= m->used || e->command >= m->used)
            return 0;
    }
    return menu_index(m, "TOPMENU") >= 0;
}

static void save(const struct menu_config *m, const char *path)
{
    char tmp[512];
    if (snprintf(tmp, sizeof tmp, "%s.XXXXXX", path) >= (int)sizeof tmp)
        return;
    int fd = mkstemp(tmp);
    if (fd < 0)
        return;
    ssize_t n = write(fd, m, sizeof *m);
    if (close(fd) || n != sizeof *m || rename(tmp, path))
        unlink(tmp);
}

int menu_load(struct menu_config *m, const char *config, const char *cache, int rebuild)
{
    struct stat st, src;
    if (!rebuild && !stat(cache, &st) && st.st_size == sizeof *m &&
        !stat(config, &src) && src.st_mtime <= st.st_mtime &&
        !stat("etc/menu.ini", &src) && src.st_mtime <= st.st_mtime) {
        FILE *fp = fopen(cache, "rb");
        if (fp) {
            int ok = fread(m, sizeof *m, 1, fp) && valid(m);
            fclose(fp);
            if (ok)
                return 0;
        }
    }
    memset(m, 0, sizeof *m);
    m->version = MENU_VERSION;
    m->used = 1;
    if (parse(m, config, 0) || !valid(m))
        return -1;
    save(m, cache);
    return 0;
}
