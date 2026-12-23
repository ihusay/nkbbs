#define _GNU_SOURCE
#include "login_guard.h"
#include <arpa/inet.h>
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

enum { SLOTS = 4096 };

struct counter {
    char key[16];
    long since;
    int count;
};

struct shared {
    struct counter connect[SLOTS], address[SLOTS], user[SLOTS];
};

static struct shared *table;
static int lock_fd = -1;
static uint32_t client;
static struct { volatile pid_t pid; uint32_t ip; } session[GUARD_SESSIONS];

static long monotonic(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec;
}

long (*guard_clock)(void) = monotonic;

int guard_init(void)
{
    lock_fd = memfd_create("login-guard", MFD_CLOEXEC);
    if (lock_fd < 0 || ftruncate(lock_fd, sizeof *table) < 0)
        return -1;
    table = mmap(NULL, sizeof *table, PROT_READ | PROT_WRITE, MAP_SHARED, lock_fd, 0);
    if (table == MAP_FAILED) {
        table = NULL;
        return -1;
    }
    return 0;
}

static int exempt(uint32_t ip)
{
    return !table || ip == htonl(INADDR_LOOPBACK);
}

/* POSIX record locks go away with the process, even if it is killed. */
static int lock(int command)
{
    while (lockf(lock_fd, command, 0) < 0)
        if (errno != EINTR)
            return -1;
    return 0;
}

/* The entry for key, or the oldest one, restarted. Call with the lock held. */
static struct counter *find(struct counter *c, const char *key, long window, long now)
{
    struct counter *oldest = c;
    for (int i = 0; i < SLOTS; i++) {
        if (!strcmp(c[i].key, key)) {
            oldest = &c[i];
            if (now - oldest->since < window)
                return oldest;
            break;
        }
        if (!c[i].key[0] ? oldest->key[0] != 0 : oldest->key[0] && c[i].since < oldest->since)
            oldest = &c[i];
    }
    snprintf(oldest->key, sizeof oldest->key, "%s", key);
    oldest->since = now;
    oldest->count = 0;
    return oldest;
}

static void address_key(char key[static 16], uint32_t ip)
{
    snprintf(key, 16, "%08x", ip);
}

/* Account names are not case sensitive. */
static void user_key(char key[static 16], const char *user)
{
    int i = 0;
    for (; i < 15 && user[i]; i++)
        key[i] = tolower((unsigned char)user[i]);
    key[i] = '\0';
}

int guard_accept(uint32_t ip)
{
    int total = 0, same = 0, refused = 0;
    char key[16];

    if (exempt(ip))
        return 0;
    for (int i = 0; i < GUARD_SESSIONS; i++) {
        if (session[i].pid) {
            total++;
            same += session[i].ip == ip;
        }
    }
    if (total >= GUARD_SESSIONS || same >= GUARD_IP_SESSIONS)
        return 1;
    address_key(key, ip);
    if (lock(F_LOCK) < 0)
        return 1;
    struct counter *c = find(table->connect, key, GUARD_CONNECT_WINDOW, guard_clock());
    if (c->count >= GUARD_IP_CONNECTS)
        refused = 1;
    else
        c->count++;
    lock(F_ULOCK);
    return refused;
}

void guard_started(pid_t pid, uint32_t ip)
{
    for (int i = 0; i < GUARD_SESSIONS; i++) {
        if (!session[i].pid) {
            session[i].ip = ip;
            session[i].pid = pid;
            return;
        }
    }
}

void guard_ended(pid_t pid)
{
    for (int i = 0; i < GUARD_SESSIONS; i++) {
        if (session[i].pid == pid) {
            session[i].pid = 0;
            return;
        }
    }
}

void guard_client(uint32_t ip)
{
    client = ip;
}

int guard_password(const char *user, int known_host)
{
    char ip_key[16], name[16];
    long now = guard_clock(), wait = 0, left;

    if (exempt(client))
        return 0;
    address_key(ip_key, client);
    user_key(name, user);
    if (lock(F_LOCK) < 0)
        return GUARD_IP_WINDOW;
    struct counter *a = find(table->address, ip_key, GUARD_IP_WINDOW, now);
    struct counter *u = find(table->user, name, GUARD_USER_WINDOW, now);
    if (a->count >= GUARD_IP_FAILURES)
        wait = a->since + GUARD_IP_WINDOW - now;
    if (!known_host && u->count >= GUARD_USER_FAILURES) {
        left = u->since + GUARD_USER_WINDOW - now;
        if (left > wait)
            wait = left;
    }
    if (!wait) {
        /* Count it now so that parallel guesses cannot slip through. */
        a->count++;
        u->count++;
    }
    lock(F_ULOCK);
    return (int)wait;
}

void guard_password_ok(const char *user)
{
    char ip_key[16], name[16];
    long now = guard_clock();

    if (exempt(client))
        return;
    address_key(ip_key, client);
    user_key(name, user);
    if (lock(F_LOCK) < 0)
        return;
    struct counter *a = find(table->address, ip_key, GUARD_IP_WINDOW, now);
    struct counter *u = find(table->user, name, GUARD_USER_WINDOW, now);
    a->count -= a->count > 0;
    u->count -= u->count > 0;
    lock(F_ULOCK);
}
