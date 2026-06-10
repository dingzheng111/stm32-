#ifndef RC522_DOOR_H
#define RC522_DOOR_H

#include <rtthread.h>

/* ========= Card swipe frame protocol ========= */
#define CARD_FRAME_START  0xCC
#define CARD_FRAME_END    0xDD
#define CARD_CMD_SCAN     'S'
#define CARD_CMD_STOP     'E'

void rc522_door_trigger(void);
void rc522_door_stop(void);

/* reload whitelist from flash (after card_add etc.) */
void rc522_door_reload(void);

#endif
