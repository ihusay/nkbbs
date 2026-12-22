#define _GNU_SOURCE
#include "bbs.h"
#include <sys/mman.h>

/* One anonymous file per cache, inherited by client processes. The kernel
 * releases all data after the last session exits, even after a crash. */
static struct {
    int fd;
    void *addr;
    size_t size;
} cache[sizeof shmkeys / sizeof *shmkeys];

int local_cache_init(void)
{
    for (int i = 0; shmkeys[i].key[0]; i++) {
        cache[i].fd = memfd_create(shmkeys[i].key, MFD_CLOEXEC);
        if (cache[i].fd < 0)
            return -1;
    }
    return 0;
}

void *attach_shm2(char *name, int unused, int size, int *created)
{
    (void)unused;
    int i = 0;
    while (shmkeys[i].key[0] && strcmp(shmkeys[i].key, name))
        i++;
    if (!shmkeys[i].key[0] || size <= 0) {
        fprintf(stderr, "Invalid cache: %s\n", name);
        exit(1);
    }
    *created = 0;
    if (!cache[i].addr) {
        int fd = cache[i].fd;
        struct stat st;
        /* POSIX record locks are process-specific even on inherited fds. */
        if (lockf(fd, F_LOCK, 0) < 0 || fstat(fd, &st) < 0)
            goto error;
        *created = st.st_size == 0;
        if (*created && ftruncate(fd, size) < 0)
            goto error;
        if (lockf(fd, F_ULOCK, 0) < 0)
            goto error;
        cache[i].size = *created ? size : st.st_size;
        cache[i].addr = mmap(NULL, cache[i].size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
        if (cache[i].addr == MAP_FAILED)
            goto error;
    }
    if (cache[i].size == (size_t)size)
        return cache[i].addr;
    errno = EINVAL;
error:
    perror(name);
    exit(1);
}

void *attach_shm(char *name, int key, int size)
{
    int created;
    return attach_shm2(name, key, size, &created);
}

void detach_shm(void *addr)
{
    for (int i = 0; shmkeys[i].key[0]; i++) {
        if (cache[i].addr == addr) {
            munmap(addr, cache[i].size);
            cache[i].addr = NULL;
            return;
        }
    }
}
