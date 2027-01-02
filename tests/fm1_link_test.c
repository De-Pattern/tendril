/* SPDX-License-Identifier: GPL-3.0-only */
/* One FM-1 into another: would Tendril's USB host take the sound of an FM-1 whose firmware describes itself so? The
 * descriptors are the platform's own (bsp/chip/usb.c, built as each firmware would), the judge is the host's parser. */
#define main uac_main
#include "uac_test.c"
#undef main
#include "../chip/usb_host_desc.h"
int main(void)
{
    uh_aud_t a; int ok = uh_parse_uac(CFG_DESC_PLAIN, sizeof CFG_DESC_PLAIN, &a) && sizeof CFG_DESC_PLAIN <= 512;
    printf("%s: %u bytes, ", ok ? "taken" : "not taken", (unsigned)sizeof CFG_DESC_PLAIN);
    if (ok) printf("%u channels, %s kHz, %u bytes a packet\n", a.ch, a.r48 ? "48" : "44.1", a.mps); else puts("no stream it can use");
    return ok != WANT;
}
