#ifndef TELNET_INPUT_H
#define TELNET_INPUT_H
#include <stddef.h>

struct telnet_input {
    unsigned char state, option[5];
    size_t used;
    int rows;
};

extern struct telnet_input terminal;
size_t telnet_filter(struct telnet_input *input, char *data, size_t size);
#endif
