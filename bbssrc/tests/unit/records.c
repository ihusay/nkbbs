#include "check.h"
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include "record_io.h"

int main(void)
{
    char path[] = "/tmp/nkbbs-record-XXXXXX";
    int fd = mkstemp(path);
    char data[512] = {0};
    CHECK(fd >= 0);
    CHECK(get_num_records("bbshome/BOARDS", 256) == 8);
    CHECK(get_num_records("bbshome/movie.digest", 256) == 4);
    CHECK(get_num_records("bbshome/movie.dir", 256) == 4);
    CHECK(get_record("bbshome/BOARDS", data, 256, 8) == 0);
    CHECK(!strcmp(data, "notepad"));
    CHECK(get_record("bbshome/movie.dir", data, 256, 1) == 0);
    CHECK(!strcmp(data, "M.940902694.A"));
    CHECK(append_record(path, "abc", 3) == 0);
    CHECK(append_record(path, "def", 3) == 0);
    CHECK(substitute_record(path, "xyz", 3, 3) == -1);
    CHECK(substitute_record(path, "xyz", 3, 2) == 0);
    CHECK(get_records(path, data, 3, 1, 3) == 2);
    CHECK(!memcmp(data, "abcxyz", 6));
    CHECK(get_record(path, data, 3, 0) == -1);
    CHECK(get_record(path, data, 3, 3) == -1);
    CHECK(get_record(path, data, 0, 1) == -1);
    CHECK(ftruncate(fd, 4) == 0);
    CHECK(get_record(path, data, 3, 2) == -1);
    CHECK(append_record(path, "end", 3) == -1);
    CHECK(safewrite(-1, "test", 4) == -1);
    close(fd);
    unlink(path);
    puts("ok: board fixtures and fixed-size records");
}
