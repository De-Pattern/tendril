/* SPDX-License-Identifier: GPL-3.0-only */
/* The parameter table as a module for the pages: cc tools/params_json.c && ./a.out > web/site/params.js */
#include <stdio.h>
#include "../app/params.h"
int main(void) {
    printf("// made by tools/params_json.c from app/params.h\nexport const PARAMS = [\n");
    for (int i = 0; i < P_N; i++) { const param_t *p = &PARAM[i]; printf("  {\"n\":\"%s\",\"lo\":%d,\"hi\":%d,\"def\":%d,\"fmt\":%d,\"cc\":%d", p->name, p->lo, p->hi, p->def, p->fmt, p->cc);
        if (p->list) { printf(",\"list\":["); for (int k = 0; k <= p->hi; k++) printf("%s\"%s\"", k ? "," : "", param_word(p, k)); printf("]"); } printf("},\n"); }
    printf("];\nexport const ID = {");
#define X(n) printf("%s:%d,", #n, n);
    X(P_HANDL) X(P_L0) X(P_SIZE) X(P_TWPHASE) X(P_X) X(P_FLUTTER) X(P_GATE) X(P_WMIX) X(P_VMIX) X(P_SMIX) X(P_DRIVE) X(P_DRY) X(P_SQMODE) X(P_N) X(P_SEED) X(P_RMIX) X(P_HUE) X(P_WRIP) X(P_SWARP) X(P_TAPE) X(P_STUNE) X(P_SNOTES) X(P_WPING) X(P_TEMPO)
    printf("};\n"); return 0; }
