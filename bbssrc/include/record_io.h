#ifndef RECORD_IO_H
#define RECORD_IO_H
/* Record numbers start at one. Single-record operations return 0 or -1. */
int safewrite(int fd, const void *data, int size);
long get_num_records(const char *path, int size);
int get_record(const char *path, void *data, int size, int id);
int get_records(const char *path, void *data, int size, int id, int count);
int append_record(const char *path, const void *data, int size);
int substitute_record(const char *path, const void *data, int size, int id);
#endif
