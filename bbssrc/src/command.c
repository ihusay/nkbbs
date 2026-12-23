#define _GNU_SOURCE
#include "command.h"
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <stdarg.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

int run_program(const char *file, ...)
{
    char *argv[16] = {(char *)file};
    int n = 1, status = -1, failed;
    sigset_t block, old;
    posix_spawnattr_t attr;
    pid_t pid;
    va_list ap;

    va_start(ap, file);
    while (n < 15 && (argv[n] = va_arg(ap, char *)))
        n++;
    va_end(ap);
    argv[n] = NULL;
    /* The server's SIGCHLD handler would otherwise collect the status. */
    sigemptyset(&block);
    sigaddset(&block, SIGCHLD);
    sigprocmask(SIG_BLOCK, &block, &old);
    posix_spawnattr_init(&attr);
    posix_spawnattr_setsigmask(&attr, &old);
    posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETSIGMASK);
    failed = posix_spawnp(&pid, file, NULL, &attr, argv, environ);
    posix_spawnattr_destroy(&attr);
    if (!failed)
        while (waitpid(pid, &status, 0) < 0)
            if (errno != EINTR) {
                failed = 1;
                break;
            }
    sigprocmask(SIG_SETMASK, &old, NULL);
    return !failed && WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

int touch_now(const char *path)
{
    int fd = open(path, O_WRONLY | O_CREAT | O_CLOEXEC, 0600);
    if (fd < 0)
        return -1;
    int result = futimens(fd, NULL);
    close(fd);
    return result;
}
