/*
 * PSX.EXE object psx.main: the boot program's main (0x80010038), the image's
 * only compiled object. 2MBYTE.OBJ and the LIBAPI and LIBSN members follow it
 * in the retail link, and its literals open .rdata at 0x80010000 (the image is
 * byte-identical). Code: boot/main.c.
 */
#include <kf/lib/address.h>

RODATA(0x80010000, 0x35)

#include "../../boot/main.c"
