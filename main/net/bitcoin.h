#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

#define BITCOIN_HISTORY_MAX 48

typedef struct {
    double price_eur;
    double change_24h;
    double high_24h;
    double low_24h;
    double history[BITCOIN_HISTORY_MAX];
    size_t history_count;
} bitcoin_data_t;

esp_err_t bitcoin_fetch(bitcoin_data_t *data);

#ifdef __cplusplus
}
#endif
