#ifndef EEPROM_CARD_H
#define EEPROM_CARD_H

#include <rtthread.h>

#define CARD_UID_LEN  4

/* load cards from flash on boot, return 0 on success */
int card_storage_load(void);

/* add/delete, returns 0 on success, -1 on full, -2 on duplicate */
int card_storage_add(const uint8_t uid[CARD_UID_LEN]);
int card_storage_del(const uint8_t uid[CARD_UID_LEN]);

/* query */
int card_storage_count(void);
const uint8_t *card_storage_get(int index);
void card_storage_list(void);

#endif
