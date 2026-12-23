#ifndef NKBBS_COMMAND_H
#define NKBBS_COMMAND_H
/* Run a program with the given arguments, ending with a NULL, and wait for it.
 * No shell is involved, so no argument can turn into a command. Returns the
 * exit status, or -1 if the program could not run or did not exit normally. */
int run_program(const char *file, ...) __attribute__((sentinel));
/* Create a file or set its modification time to now. */
int touch_now(const char *path);
#endif
