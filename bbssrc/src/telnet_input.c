#include "telnet_input.h"
#include <arpa/telnet.h>

struct telnet_input terminal;

/* Each forked session retains its own decoder across short socket reads. */
size_t telnet_filter(struct telnet_input *in, char *data, size_t size)
{
    enum { TEXT, COMMAND, NEGOTIATE, SUB, SUB_COMMAND };
    size_t out = 0;
    for (size_t i = 0; i < size; i++) {
        unsigned char ch = data[i];
        switch (in->state) {
        case TEXT:
            if (ch == IAC)
                in->state = COMMAND;
            else
                data[out++] = ch;
            break;
        case COMMAND:
            if (ch == SB) {
                in->used = 0;
                in->state = SUB;
            } else if (ch == WILL || ch == WONT || ch == DO || ch == DONT) {
                in->state = NEGOTIATE;
            } else {
                if (ch == IAC)
                    data[out++] = ch;
                in->state = TEXT;
            }
            break;
        case NEGOTIATE:
            in->state = TEXT;
            break;
        case SUB:
            if (ch == IAC) {
                in->state = SUB_COMMAND;
                break;
            }
            if (in->used < sizeof in->option)
                in->option[in->used++] = ch;
            break;
        case SUB_COMMAND:
            if (ch == SE) {
                if (in->used == 5 && in->option[0] == TELOPT_NAWS) {
                    int rows = in->option[3] * 256 + in->option[4];
                    in->rows = rows >= 24 && rows <= 100 ? rows : 24;
                }
                in->state = TEXT;
            } else {
                if (ch == IAC && in->used < sizeof in->option)
                    in->option[in->used++] = ch;
                in->state = SUB;
            }
            break;
        }
    }
    return out;
}
