/* Connection and password limits, and running programs without a shell. */
#define _GNU_SOURCE
#include "check.h"
#include "command.h"
#include "login_guard.h"
#include <arpa/inet.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

static long now = 1000;
static long fake_clock(void) { return now; }

static void sessions(void)
{
    uint32_t a = inet_addr("10.0.0.1"), local = inet_addr("127.0.0.1");
    for (int i = 0; i < GUARD_IP_SESSIONS; i++) {
        CHECK(guard_accept(a) == 0);
        guard_started(100 + i, a);
    }
    CHECK(guard_accept(a) == 1);
    CHECK(guard_accept(inet_addr("10.0.0.2")) == 0);
    guard_ended(100);
    CHECK(guard_accept(a) == 0);
    for (int i = GUARD_IP_SESSIONS - 1; i < GUARD_SESSIONS; i++)
        guard_started(200 + i, inet_addr("10.1.0.0") + htonl(i));
    CHECK(guard_accept(inet_addr("10.0.0.3")) == 1);
    CHECK(guard_accept(local) == 0);
    for (int i = 0; i < 1000; i++)
        guard_ended(i);
    CHECK(guard_accept(inet_addr("10.0.0.3")) == 0);
}

static void connection_rate(void)
{
    uint32_t a = inet_addr("10.0.0.9");
    for (int i = 0; i < GUARD_IP_CONNECTS; i++)
        CHECK(guard_accept(a) == 0);
    CHECK(guard_accept(a) == 1);
    now += GUARD_CONNECT_WINDOW;
    CHECK(guard_accept(a) == 0);
}

static void passwords(void)
{
    guard_client(inet_addr("10.0.1.1"));
    for (int i = 0; i < 3 * GUARD_IP_FAILURES; i++) {   /* right ones are free */
        CHECK(guard_password("owner", 0) == 0);
        guard_password_ok("owner");
    }
    for (int i = 0; i < GUARD_IP_FAILURES; i++)
        CHECK(guard_password("owner", 0) == 0);
    CHECK(guard_password("other", 0) == GUARD_IP_WINDOW);
    CHECK(guard_password("owner", 1) == GUARD_IP_WINDOW);
    guard_client(inet_addr("10.0.1.2"));
    for (int i = 0; i < GUARD_USER_FAILURES - GUARD_IP_FAILURES; i++)
        CHECK(guard_password("OWNER", 0) == 0);
    guard_client(inet_addr("10.0.1.3"));
    CHECK(guard_password("Owner", 0) == GUARD_USER_WINDOW);
    CHECK(guard_password("owner", 1) == 0);
    CHECK(guard_password("other", 0) == 0);
    guard_client(inet_addr("127.0.0.1"));
    CHECK(guard_password("owner", 0) == 0);
    now += GUARD_USER_WINDOW;
    guard_client(inet_addr("10.0.1.1"));
    CHECK(guard_password("owner", 0) == 0);
}

/* Counters are shared, and a crowd of new addresses cannot reset a full one
 * before its time unless it fills the whole table. */
static void shared(void)
{
    guard_client(inet_addr("10.0.2.1"));
    for (int i = 0; i < GUARD_IP_FAILURES; i++) {
        pid_t pid = fork();
        if (!pid)
            _exit(guard_password("shared", 0) != 0);
        int status;
        CHECK(waitpid(pid, &status, 0) == pid && status == 0);
    }
    CHECK(guard_password("shared", 0) > 0);
    for (int i = 0; i < 1000; i++) {
        guard_client(inet_addr("10.9.0.0") + htonl(i));
        CHECK(guard_password("crowd", 1) == 0);
    }
    guard_client(inet_addr("10.0.2.1"));
    CHECK(guard_password("shared", 0) > 0);
}

static void programs(void)
{
    char path[] = "/tmp/nkbbs-guard-XXXXXX";
    struct stat st;
    int fd = mkstemp(path);
    CHECK(fd >= 0);
    close(fd);
    CHECK(run_program("true", NULL) == 0);
    CHECK(run_program("false", NULL) == 1);
    CHECK(run_program("/nonexistent/program", NULL) != 0);
    CHECK(run_program("test", "$(echo a); 'b'", "=", "$(echo a); 'b'", NULL) == 0);
    CHECK(run_program("rm", "--", path, NULL) == 0);
    CHECK(stat(path, &st) < 0);
    CHECK(touch_now(path) == 0);
    CHECK(stat(path, &st) == 0 && st.st_size == 0);
    unlink(path);
}

int main(void)
{
    guard_clock = fake_clock;
    CHECK(guard_init() == 0);
    sessions();
    connection_rate();
    passwords();
    shared();
    programs();
    puts("ok: connection and password limits, programs without a shell");
}
