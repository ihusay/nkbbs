/* Create the first, unprivileged user of a new local installation. */
#include "bbs.h"
#include "vote.h"

_Static_assert(sizeof(struct boardheader) == 256, "incompatible .BOARDS layout");
_Static_assert(sizeof(struct fileheader) == 256, "incompatible .DIR layout");
/* Sizes written by the original i386 build, checked against 2008 site data. */
_Static_assert(sizeof(struct userec) == 456, "incompatible .PASSWDS layout");
_Static_assert(sizeof(struct rmd) == 300, "incompatible .thesis layout");
_Static_assert(sizeof(struct pattern) == 132, "incompatible pattern layout");
_Static_assert(sizeof(struct votebal) == 1416, "incompatible vote control layout");

int main(void)
{
    struct userec guest = {
        .userid = "guest", .username = "Guest", .termtype = "vt100",
        .gender = 'X', .userdefine = DEF_NORMALSCR
    };
    guest.firstlogin = guest.lastlogin = time(NULL);
    FILE *fp = fopen(PASSFILE, "wx");
    if (!fp || fwrite(&guest, sizeof guest, 1, fp) != 1 || fclose(fp)) {
        perror(PASSFILE);
        return 1;
    }
    return 0;
}
