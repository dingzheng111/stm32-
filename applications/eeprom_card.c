/*
 * Card storage on W25Q16 via SPI3
 * Uses rt_hw_spi_device_attach for proper CS management
 *
 * SPI3: SCK=PB3, MISO=PB4, MOSI=PB5, CS=PA15
 * Storage: last 4KB sector (0x1FF000)
 *
 * Layout: [magic:4][count:2][UIDs: count*4][checksum:2]
 */
#include "eeprom_card.h"
#include <rtthread.h>
#include <rtdevice.h>
#include <drv_spi.h>
#include <board.h>
#include <string.h>

/* ============== W25Q16 config ============== */
#define W25Q_SPI_BUS         "spi3"
#define W25Q_DEVICE_NAME     "spi30"
#define W25Q_CS_PORT         GPIOA
#define W25Q_CS_PIN_NUM      GPIO_PIN_15
#define W25Q_PAGE_SIZE       256
#define W25Q_SECTOR_SIZE     4096

#define STORAGE_ADDR         0x1FF000UL
#define STORAGE_MAGIC        0xDEADBEEFUL
#define MAX_CARDS            ((W25Q_SECTOR_SIZE - 8) / CARD_UID_LEN)

/* W25Q commands */
#define CMD_WREN   0x06
#define CMD_RDSR   0x05
#define CMD_READ   0x03
#define CMD_PP     0x02
#define CMD_SE     0x20
#define CMD_JEDEC  0x9F

/* ============== globals ============= */
static struct rt_spi_device *spi;
static uint8_t  card_buf[MAX_CARDS][CARD_UID_LEN];
static uint16_t card_count;

/* ============== W25Q16 low-level (CS handled by SPI framework) ============= */

static void w25_wait(void)
{
    uint8_t cmd = CMD_RDSR, sr;
    do { rt_spi_send_then_recv(spi, &cmd, 1, &sr, 1); }
    while (sr & 0x01);
}

static void w25_wren(void)
{
    uint8_t cmd = CMD_WREN;
    rt_spi_send_then_recv(spi, &cmd, 1, RT_NULL, 0);
}

static void w25_read(uint32_t addr, uint8_t *buf, uint32_t len)
{
    uint8_t c[4] = {CMD_READ, addr>>16, addr>>8, addr};
    rt_spi_send_then_recv(spi, c, 4, buf, len);
}

static void w25_write_page(uint32_t addr, const uint8_t *buf, uint16_t len)
{
    uint8_t c[4] = {CMD_PP, addr>>16, addr>>8, addr};
    if (len > W25Q_PAGE_SIZE) len = W25Q_PAGE_SIZE;
    w25_wren();
    rt_spi_send_then_send(spi, c, 4, buf, len);
    w25_wait();
}

static void w25_erase_sector(uint32_t addr)
{
    uint8_t c[4] = {CMD_SE, addr>>16, addr>>8, addr};
    w25_wren();
    rt_spi_send_then_recv(spi, c, 4, RT_NULL, 0);
    w25_wait();
}

/* ============== storage API ============= */

int card_storage_load(void)
{
    if (!spi) { rt_kprintf("[W25Q16] SPI not ready\n"); return -1; }

    uint8_t hdr[6];
    w25_read(STORAGE_ADDR, hdr, 6);
    uint32_t magic = hdr[0] | ((uint32_t)hdr[1]<<8) | ((uint32_t)hdr[2]<<16) | ((uint32_t)hdr[3]<<24);
    if (magic != STORAGE_MAGIC) { rt_kprintf("[W25Q16] No valid data in flash\n"); return -1; }

    uint16_t cnt = hdr[4] | ((uint16_t)hdr[5]<<8);
    if (cnt > MAX_CARDS) cnt = MAX_CARDS;
    for (int i = 0; i < cnt; i++)
        w25_read(STORAGE_ADDR + 6 + (uint32_t)i * CARD_UID_LEN, card_buf[i], CARD_UID_LEN);

    /* checksum */
    uint8_t crc_buf[2];
    w25_read(STORAGE_ADDR + 6 + (uint32_t)cnt * CARD_UID_LEN, crc_buf, 2);
    uint16_t stored = crc_buf[0] | ((uint16_t)crc_buf[1]<<8), calc = 0;
    for (int i = 0; i < 6 + cnt * CARD_UID_LEN; i++) {
        uint8_t b; w25_read(STORAGE_ADDR + i, &b, 1); calc ^= b;
    }
    if (stored != calc) { rt_kprintf("[W25Q16] Checksum mismatch\n"); return -1; }

    card_count = cnt;
    rt_kprintf("[W25Q16] Loaded %d cards\n", card_count);
    return 0;
}

static int card_storage_save(void)
{
    if (!spi) return -1;
    w25_erase_sector(STORAGE_ADDR);

    uint8_t buf[W25Q_PAGE_SIZE];
    int pos = 0;
    buf[pos++] = (uint8_t) STORAGE_MAGIC;
    buf[pos++] = (uint8_t)(STORAGE_MAGIC >> 8);
    buf[pos++] = (uint8_t)(STORAGE_MAGIC >> 16);
    buf[pos++] = (uint8_t)(STORAGE_MAGIC >> 24);
    buf[pos++] = (uint8_t) card_count;
    buf[pos++] = (uint8_t)(card_count >> 8);
    for (int i = 0; i < card_count; i++) {
        memcpy(buf + pos, card_buf[i], CARD_UID_LEN);
        pos += CARD_UID_LEN;
    }
    uint16_t crc = 0;
    for (int i = 0; i < pos; i++) crc ^= buf[i];
    buf[pos++] = (uint8_t) crc;
    buf[pos++] = (uint8_t)(crc >> 8);

    w25_write_page(STORAGE_ADDR, buf, pos);
    rt_kprintf("[W25Q16] Saved %d cards\n", card_count);
    return 0;
}

int card_storage_add(const uint8_t uid[CARD_UID_LEN])
{
    if (card_count >= MAX_CARDS) return -1;
    for (int i = 0; i < card_count; i++)
        if (!memcmp(card_buf[i], uid, CARD_UID_LEN)) return -2;
    memcpy(card_buf[card_count++], uid, CARD_UID_LEN);
    return card_storage_save();
}

int card_storage_del(const uint8_t uid[CARD_UID_LEN])
{
    for (int i = 0; i < card_count; i++) {
        if (!memcmp(card_buf[i], uid, CARD_UID_LEN)) {
            memmove(card_buf[i], card_buf[i+1], (card_count - i - 1) * CARD_UID_LEN);
            card_count--;
            return card_storage_save();
        }
    }
    return -1;
}

int  card_storage_count(void)              { return card_count; }
const uint8_t *card_storage_get(int idx)   { return (idx>=0 && idx<card_count) ? card_buf[idx] : RT_NULL; }

void card_storage_list(void)
{
    if (!card_count) { rt_kprintf("[W25Q16] No cards\n"); return; }
    rt_kprintf("[W25Q16] %d card(s):\n", card_count);
    for (int i = 0; i < card_count; i++)
        rt_kprintf("  %2d: %02X %02X %02X %02X\n", i,
                   card_buf[i][0],card_buf[i][1],card_buf[i][2],card_buf[i][3]);
}

/* ============== msh commands ============= */
extern void rc522_door_reload(void);

static int card_add(int argc, char **argv)
{
    if (argc != 2 || rt_strlen(argv[1]) != CARD_UID_LEN * 2) {
        rt_kprintf("Usage: card_add <UID_HEX_8>\n"); return -1;
    }
    uint8_t uid[CARD_UID_LEN];
    for (int i = 0; i < CARD_UID_LEN; i++) {
        char h[3] = {argv[1][i*2], argv[1][i*2+1], 0};
        uid[i] = (uint8_t)strtoul(h, RT_NULL, 16);
    }
    int r = card_storage_add(uid);
    if (r == -2)      rt_kprintf("Duplicate\n");
    else if (r == 0) { rt_kprintf("Added\n"); rc522_door_reload(); }
    else              rt_kprintf("Failed\n");
    return r;
}
MSH_CMD_EXPORT(card_add, "Add card, e.g. card_add 41795207");

static int card_list(int argc, char **argv) { card_storage_list(); return 0; }
MSH_CMD_EXPORT(card_list, "List all cards");

static int card_del(int argc, char **argv)
{
    if (argc != 2 || rt_strlen(argv[1]) != CARD_UID_LEN * 2)
    { rt_kprintf("Usage: card_del <UID_HEX_8>\n"); return -1; }
    uint8_t uid[CARD_UID_LEN];
    for (int i = 0; i < CARD_UID_LEN; i++) {
        char h[3] = {argv[1][i*2], argv[1][i*2+1], 0};
        uid[i] = (uint8_t)strtoul(h, RT_NULL, 16);
    }
    if (card_storage_del(uid) == 0) { rt_kprintf("Deleted\n"); rc522_door_reload(); }
    else rt_kprintf("Not found\n");
    return 0;
}
MSH_CMD_EXPORT(card_del, "Delete card, e.g. card_del 41795207");

static int card_clear(int argc, char **argv)
{
    card_count = 0; card_storage_save(); rc522_door_reload();
    rt_kprintf("All cleared\n");
    return 0;
}
MSH_CMD_EXPORT(card_clear, "Clear all cards");

/* ============== init ============= */
static int w25q16_init(void)
{
    rt_hw_spi_device_attach(W25Q_SPI_BUS, W25Q_DEVICE_NAME, W25Q_CS_PORT, W25Q_CS_PIN_NUM);

    spi = (struct rt_spi_device *)rt_device_find(W25Q_DEVICE_NAME);
    if (!spi) {
        rt_kprintf("[W25Q16] Device '%s' not found\n", W25Q_DEVICE_NAME);
        return -1;
    }

    struct rt_spi_configuration cfg = {
        .data_width = 8,
        .mode       = RT_SPI_MASTER | RT_SPI_MODE_0 | RT_SPI_MSB,
        .max_hz     = 20 * 1000 * 1000,
    };
    rt_spi_configure(spi, &cfg);

    /* read JEDEC ID to verify chip */
    uint8_t cmd = CMD_JEDEC, id[3];
    rt_spi_send_then_recv(spi, &cmd, 1, id, 3);
    rt_kprintf("[W25Q16] JEDEC ID: %02X %02X %02X, init OK\n", id[0], id[1], id[2]);
    return 0;
}
INIT_DEVICE_EXPORT(w25q16_init);
