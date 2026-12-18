// City FM runtime station list. Filled on demand from the public directory.
#include "nr_station.h"
#include <stdio.h>
#include <string.h>

nr_station_t NR_STATIONS[NR_STATION_MAX];
uint8_t nr_station_count;

void nr_station_clear(void) { nr_station_count = 0; }

bool nr_station_add(const char *name, const char *url, uint8_t cat)
{
    if (!name || !url || !*name || !*url || nr_station_count >= NR_STATION_MAX) return false;
    if (strlen(name) >= sizeof NR_STATIONS[0].name || strlen(url) >= sizeof NR_STATIONS[0].url) return false;
    for (unsigned i = 0; i < nr_station_count; ++i)
        if (!strcmp(NR_STATIONS[i].name, name) || !strcmp(NR_STATIONS[i].url, url)) return false;
    nr_station_t *s = &NR_STATIONS[nr_station_count++];
    memset(s, 0, sizeof *s);
    snprintf(s->name, sizeof s->name, "%s", name);
    snprintf(s->url, sizeof s->url, "%s", url);
    s->cat = cat;
    return true;
}

uint8_t nr_station_next(const uint8_t index)
{
    if (nr_station_count == 0) return 0;
    return index + 1u >= nr_station_count ? 0 : (uint8_t)(index + 1u);
}
uint8_t nr_station_prev(const uint8_t index)
{
    if (nr_station_count == 0) return 0;
    return index == 0 ? (uint8_t)(nr_station_count - 1u) : (uint8_t)(index - 1u);
}
const char *nr_station_cat_name(const uint8_t cat)
{
    if (cat == NR_CAT_NEWS) return "本地电台";
    if (cat == NR_CAT_WORLD) return "省内电台";
    return "公开电台";
}
bool nr_station_valid(const uint8_t index)
{
    return nr_station_count > 0 && index < nr_station_count;
}
