#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef enum { NR_CAT_NEWS = 0, NR_CAT_MUSIC, NR_CAT_QUYI, NR_CAT_STORY, NR_CAT_WORLD, NR_CAT_COUNT } nr_cat_t;
#define NR_STATION_MAX 16
typedef struct {
    char name[64];
    char url[224];
    uint8_t cat;
} nr_station_t;
extern nr_station_t NR_STATIONS[NR_STATION_MAX];
extern uint8_t nr_station_count;
void nr_station_clear(void);
bool nr_station_add(const char *name, const char *url, uint8_t cat);
uint8_t nr_station_next(uint8_t index);
uint8_t nr_station_prev(uint8_t index);
const char *nr_station_cat_name(uint8_t cat);
bool nr_station_valid(uint8_t index);
