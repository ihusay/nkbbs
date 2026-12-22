#include "record_io.h"
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

int safewrite(int fd, const void *data, int size)
{
    if (size < 0)
        return -1;
    int done = 0;
    while (done < size) {
        ssize_t n = write(fd, (const char *)data + done, size - done);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0)
            return -1;
        done += n;
    }
    return done;
}

long get_num_records(const char *path, int size)
{
    struct stat st;
    return size > 0 && stat(path, &st) == 0 ? st.st_size / size : 0;
}

int get_records(const char *path, void *data, int size, int id, int count)
{
    if (size <= 0 || id < 1 || count < 0 || count > INT_MAX / size)
        return -1;
    int fd = open(path, O_RDONLY);
    if (fd < 0)
        return -1;
    off_t offset = (off_t)(id - 1) * size;
    int done = 0;
    while (done < size * count) {
        ssize_t n = pread(fd, (char *)data + done, size * count - done, offset + done);
        if (n < 0 && errno == EINTR)
            continue;
        if (n < 0) {
            close(fd);
            return -1;
        }
        if (!n)
            break;
        done += n;
    }
    close(fd);
    return done % size == 0 ? done / size : -1;
}

int get_record(const char *path, void *data, int size, int id)
{
    return get_records(path, data, size, id, 1) == 1 ? 0 : -1;
}

/* id == 0 is reserved for appending. Inspect length under the writer lock. */
static int write_record(const char *path, const void *data, int size, int id)
{
    if (size <= 0)
        return -1;
    int fd = open(path, O_WRONLY | (id ? 0 : O_CREAT), 0644);
    if (fd < 0)
        return -1;
    struct stat st;
    int result = -1;
    if (!flock(fd, LOCK_EX) && !fstat(fd, &st) && st.st_size % size == 0 &&
        id <= st.st_size / size) {
        off_t offset = id ? (off_t)(id - 1) * size : st.st_size;
        if (lseek(fd, offset, SEEK_SET) == offset && safewrite(fd, data, size) == size)
            result = 0;
    }
    return close(fd) == 0 ? result : -1;
}

int append_record(const char *path, const void *data, int size)
{
    return write_record(path, data, size, 0);
}

int substitute_record(const char *path, const void *data, int size, int id)
{
    return id < 1 ? -1 : write_record(path, data, size, id);
}
