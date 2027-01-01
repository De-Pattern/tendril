/* SPDX-License-Identifier: MPL-2.0 */
/* The receiver in place of fm1-base's Bluetooth audio out (device/bt_own_audio.c includes this; patches/fm1-base/0003).
 * After fm1-audio-router's src/device/bt_receiver_device.c (maxravedj): one link, SBC, one core. BLE advertising stays
 * off while it is on. */
#undef BTI_RING
#define BTI_RING 32u
#include "bt_audio.h"
#include "bta_mem.c"
#include "bt/bt_in.h"
static int own_bt_trims(struct ble_rf_trims *t) { *t = OWN_TRIMS; fm1_rf_cal_on = 1; return 1; }
#define BTI_RADIO_TRIMS own_bt_trims
#include "bt_inq.c"
#pragma pop_macro("FELUCCA_CDC")
static void own_bta_load(void)
{
    memcpy(bta.own, own.bta_own, 6);
    bta.own_set = own.bta_own_set;
    memcpy(bta.mem, own.bta_mem, sizeof bta.mem);
    bta.nmem = own.bta_nmem <= BTA_MEMS ? own.bta_nmem : 0;
}
static void own_bta_keep(void)
{
    if (!bta.key_new) return;
    bta.key_new = 0;
    memcpy(own.bta_own, bta.own, 6);
    own.bta_own_set = bta.own_set;
    memcpy(own.bta_mem, bta.mem, sizeof bta.mem);
    own.bta_nmem = bta.nmem;
    own_dirty = 1;
}
static void own_bta_poll(void) { bp_poll(); }
int bt_in_on(int on)
{
    if (!on) {
        if (brl.on) { brl.on = 0; brl.pairing = 0; br_drop(1, BR_FAIL_USER, 0); }
        return 1;
    }
    plat_ble_enable(0);
    ble_start();
    if (ble_state == BLE_FAILED) return 0;
    if (!own_bta_attached) {
        uint32_t f = irq_save();
        fm1_guard_unlock_top();
        bti_attach();
        fm1_guard_lock_top();
        irq_restore(f);
        own_bta_attached = 1;
    }
    if (!brl.on) {
        br_reset();
        br_retry_at = fm1_ms + 3000u, br_retry_index = 0, brl.reconnect_hold = 0;
        brl.on = 1, brl.pairing = 0;
        br_listen();
        if (!bta.nmem) br_pair(1);                /* (nothing paired yet: open at once) */
    }
    return bti_busy() ? 1 : 0;
}
void bt_in_pair(int on) { if (brl.on) br_pair(on); }
int bt_in_state(void)
{
    if (!brl.on) return BT_IN_OFF;
    if (!brl.closing && brl.encrypted && brl.setup && brl.phase == BR_LINKED)
        return btr_primed ? BT_IN_PLAYING : BT_IN_CONNECTED;
    return brl.pairing ? BT_IN_PAIRING : BT_IN_WAITING;
}
void bt_in_mix(float *lr, uint32_t n) { if (brl.on) btr_mix(lr, n); }
static int own_bta_feed(const int32_t *o, uint32_t n) { (void)o, (void)n; return 0; }
static int bta_frame(const uint8_t *p, uint32_t n) { (void)p, (void)n; return 0; }
int plat_bta_job_pending(void) { return 0; }
void plat_bta_job(void) {}
void plat_bta_job_keep(int on) { (void)on; }
uint32_t plat_bta_job_inline(void) { return 0; }
