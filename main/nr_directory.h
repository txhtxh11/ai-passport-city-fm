#pragma once
#include <stdbool.h>
#include <stdint.h>
typedef enum { NR_DIR_IDLE, NR_DIR_WORKING, NR_DIR_READY, NR_DIR_EMPTY, NR_DIR_ERROR, NR_DIR_NOCITY } nr_dir_state_t;
void nr_directory_start(void);
void nr_directory_request_refresh(void);
void nr_directory_select(int delta);
bool nr_directory_has_city(void);
uint16_t nr_directory_city(void);
nr_dir_state_t nr_directory_state(void);
const char *nr_directory_message(void);
