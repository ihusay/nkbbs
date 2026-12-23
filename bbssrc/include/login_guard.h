#ifndef NKBBS_LOGIN_GUARD_H
#define NKBBS_LOGIN_GUARD_H
#include <stdint.h>
#include <sys/types.h>

/* Limits on connections and password guessing. The counters live in memory
 * shared by the server and its sessions and are lost when the server stops.
 * 127.0.0.1 is exempt so the owner can always get in from the host itself. */
enum {
    GUARD_SESSIONS = 200,       /* sessions in total */
    GUARD_IP_SESSIONS = 10,     /* sessions from one address */
    GUARD_IP_CONNECTS = 30,     /* new connections from one address ... */
    GUARD_CONNECT_WINDOW = 60,  /* ... in this many seconds */
    GUARD_IP_FAILURES = 10,     /* wrong passwords from one address ... */
    GUARD_IP_WINDOW = 600,
    GUARD_USER_FAILURES = 20,   /* wrong passwords for one account ... */
    GUARD_USER_WINDOW = 3600,
};

int guard_init(void);

/* Server process. Addresses are in network byte order. */
int guard_accept(uint32_t ip);              /* 0 if the connection may proceed */
void guard_started(pid_t pid, uint32_t ip); /* call with SIGCHLD blocked */
void guard_ended(pid_t pid);                /* safe in a signal handler */

/* Session process. */
void guard_client(uint32_t ip);
/* Call before checking a password. Returns 0, or how many seconds to wait.
 * known_host lifts the account limit for the address the owner last used, so
 * that strangers cannot lock an owner out. */
int guard_password(const char *user, int known_host);
void guard_password_ok(const char *user);   /* it was right: do not count it */

extern long (*guard_clock)(void);           /* seconds; replaced by the tests */
#endif
