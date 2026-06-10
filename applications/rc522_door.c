/*
 * RC522 door access module - UID-only, no authentication needed
 * Card whitelist stored in on-chip Flash via eeprom_card module
 *
 * Frame protocol: 0xCC [cmd] 0xDD
 */
#include "rc522_door.h"
#include "mfrc522.h"
#include "HMI_sample.h"
#include "eeprom_card.h"
#include <string.h>

/* ===================== config ===================== */
#define DOOR_TARGET_PAGE      "monitoringpage"
#define DOOR_FAIL_MSG         "doorpage.t0.txt=\"Access Denied!\""
#define DOOR_SCAN_MSG         "doorpage.t0.txt=\"Place card on reader...\""
#define SCAN_TIMEOUT_MS       10000
/* ================================================== */

static Uid *uid;
static volatile int scan_active = 0;
static volatile int scan_abort = 0;
static struct rt_semaphore scan_sem;

static void print_uid_hex(byte *buf, byte len)
{
    for (byte i = 0; i < len; i++)
        rt_kprintf(buf[i] < 0x10 ? "0%x" : "%x", buf[i]);
}

static int uid_match(byte *uid, byte size)
{
    if (size < CARD_UID_LEN) return 0;
    for (int i = 0; i < card_storage_count(); i++) {
        const uint8_t *stored = card_storage_get(i);
        if (stored && !memcmp(uid, stored, CARD_UID_LEN)) return 1;
    }
    return 0;
}

void rc522_door_reload(void)
{
    card_storage_load();
    rt_kprintf("[RC522 Door] Reloaded %d cards\n", card_storage_count());
}

void rc522_door_trigger(void)
{
    if (scan_active) return;
    scan_active = 1;
    scan_abort = 0;
    rt_sem_release(&scan_sem);//信号量
}

void rc522_door_stop(void) { scan_abort = 1; }

static void scan_thread_entry(void *param)
{
    MFRC522(MFRC522_SS_PIN, MFRC522_RST_PIN);
    PCD_Init();
    uid = get_uid();

    while (1) {
        rt_sem_take(&scan_sem, RT_WAITING_FOREVER);

        rt_kprintf("[RC522 Door] Scan mode ON (%d cards loaded)\n", card_storage_count());
        send_hmi_cmd(DOOR_SCAN_MSG);

        rt_tick_t deadline = rt_tick_get() + rt_tick_from_millisecond(SCAN_TIMEOUT_MS);
        int found = 0;

        while (!found && !scan_abort && rt_tick_get() < deadline) {
            if (!PICC_IsNewCardPresent() || !PICC_ReadCardSerial()) {
                rt_thread_mdelay(100);
                continue;
            }

            rt_kprintf("[RC522 Door] Card UID: ");
            print_uid_hex(uid->uidByte, uid->size);
            rt_kprintf("\n");

            if (uid_match(uid->uidByte, uid->size)) {
                rt_kprintf("[RC522 Door] >>> ACCESS GRANTED <<<\n");
                send_hmi_cmd((char *)"page " DOOR_TARGET_PAGE);
                found = 1;
            } else {
                rt_kprintf("[RC522 Door] Access DENIED\n");
                send_hmi_cmd(DOOR_FAIL_MSG);
            }
            PICC_HaltA();
            rt_thread_mdelay(500);
        }

        if (scan_abort)       rt_kprintf("[RC522 Door] Scan aborted\n");
        else if (!found)      rt_kprintf("[RC522 Door] Scan timeout\n");

        scan_active = scan_abort = 0;
        rt_kprintf("[RC522 Door] Scan mode OFF\n");
    }
}

static int rc522_door_init(void)
{
    /* load cards from flash (last page) */
    if (card_storage_load() != 0) {
        rt_kprintf("[RC522 Door] No cards in flash, adding default\n");
        static const uint8_t default_uid[CARD_UID_LEN] = {0x41, 0x79, 0x52, 0x07};
        card_storage_add(default_uid);
    }

    rt_sem_init(&scan_sem, "door_sem", 0, RT_IPC_FLAG_FIFO);
    rt_thread_t tid = rt_thread_create("rc522_door", scan_thread_entry,
                                       RT_NULL, 2048, 22, 10);
    if (tid) { rt_thread_startup(tid); return RT_EOK; }
    return RT_ERROR;
}
INIT_APP_EXPORT(rc522_door_init);
