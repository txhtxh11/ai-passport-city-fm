#pragma once
#include <stdbool.h>
typedef struct { const char *province; const char *name; const char *query; } nr_city_t;
#define NR_CITY_COUNT 337
extern const nr_city_t NR_CITIES[NR_CITY_COUNT];
int nr_city_find(const char *name);
