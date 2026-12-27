#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

#define BITCOIN_HISTORY_MAX 48

typedef enum {
    BITCOIN_RANGE_1H,
    BITCOIN_RANGE_24H,
    BITCOIN_RANGE_1W,
    BITCOIN_RANGE_1M,
    BITCOIN_RANGE_1Y,
    BITCOIN_RANGE_MAX,
} bitcoin_range_t;

typedef struct {
    double price_usd;
    double change_24h;
    double high_24h;
    double low_24h;
    double history[BITCOIN_HISTORY_MAX];
    size_t history_count;
    bitcoin_range_t range;
} bitcoin_data_t;

esp_err_t bitcoin_fetch(bitcoin_data_t *data,
                        bitcoin_range_t range,
                        uint32_t *retry_after_seconds);

#ifdef __cplusplus
}
#endif
