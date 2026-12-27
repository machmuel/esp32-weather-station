#include "net/bitcoin.h"

#include <stdio.h>
#include <stdlib.h>

#include "cJSON.h"
#include "esp_log.h"
#include "coingecko_config.h"
#include "net/http_get.h"

static const char *TAG = "bitcoin";

/* Ethereum Uniswap v3 WBTC/WETH 0.3% pool. WBTC is the base token. */
#define BITCOIN_POOL_NETWORK "eth"
#define BITCOIN_POOL_ADDRESS "0xcbcdf9626bc03e24f779434178a73a0b4bad62ed"

typedef struct {
    const char *timeframe;
    unsigned aggregate;
    unsigned limit;
} ohlcv_request_t;

static bool ohlcv_request_for_range(bitcoin_range_t range, ohlcv_request_t *request)
{
    switch (range) {
    case BITCOIN_RANGE_1H:
        *request = (ohlcv_request_t){.timeframe = "minute", .aggregate = 1, .limit = 60};
        return true;
    case BITCOIN_RANGE_24H:
        *request = (ohlcv_request_t){.timeframe = "hour", .aggregate = 1, .limit = 24};
        return true;
    case BITCOIN_RANGE_1W:
        *request = (ohlcv_request_t){.timeframe = "hour", .aggregate = 4, .limit = 42};
        return true;
    case BITCOIN_RANGE_1M:
        *request = (ohlcv_request_t){.timeframe = "day", .aggregate = 1, .limit = 31};
        return true;
    case BITCOIN_RANGE_1Y:
    case BITCOIN_RANGE_MAX:
        /* The Demo API returns at most six months per request. */
        *request = (ohlcv_request_t){.timeframe = "day", .aggregate = 1, .limit = 1000};
        return true;
    }
    return false;
}

static cJSON *ohlcv_close(cJSON *candle)
{
    if (!cJSON_IsArray(candle) || cJSON_GetArraySize(candle) < 5 ||
        !cJSON_IsNumber(cJSON_GetArrayItem(candle, 0))) {
        return NULL;
    }

    cJSON *close = cJSON_GetArrayItem(candle, 4);
    return cJSON_IsNumber(close) && close->valuedouble > 0 ? close : NULL;
}

static esp_err_t fetch_ohlcv(bitcoin_data_t *data,
                             bitcoin_range_t range,
                             uint32_t *retry_after_seconds)
{
    ohlcv_request_t request;
    if (!ohlcv_request_for_range(range, &request)) {
        return ESP_ERR_INVALID_ARG;
    }

    char url[320];
    snprintf(url, sizeof(url),
             "https://api.coingecko.com/api/v3/onchain/networks/%s/pools/%s/ohlcv/%s"
             "?aggregate=%u&limit=%u&currency=usd&token=base&include_empty_intervals=true",
             BITCOIN_POOL_NETWORK, BITCOIN_POOL_ADDRESS, request.timeframe,
             request.aggregate, request.limit);

    char *body = NULL;
    esp_err_t err = http_get_body_with_header(
        url, "x-cg-demo-api-key", COINGECKO_API_KEY, &body, NULL, retry_after_seconds);
    if (err != ESP_OK || !body) {
        free(body);
        return err != ESP_OK ? err : ESP_FAIL;
    }

    cJSON *root = cJSON_Parse(body);
    cJSON *response_data = root ? cJSON_GetObjectItemCaseSensitive(root, "data") : NULL;
    cJSON *attributes = response_data
                            ? cJSON_GetObjectItemCaseSensitive(response_data, "attributes")
                            : NULL;
    cJSON *ohlcv = attributes
                       ? cJSON_GetObjectItemCaseSensitive(attributes, "ohlcv_list")
                       : NULL;
    if (!cJSON_IsArray(ohlcv) || cJSON_GetArraySize(ohlcv) == 0) {
        cJSON_Delete(root);
        free(body);
        return ESP_ERR_INVALID_RESPONSE;
    }

    size_t count = (size_t)cJSON_GetArraySize(ohlcv);
    size_t valid_count = 0;
    for (size_t i = 0; i < count; i++) {
        if (ohlcv_close(cJSON_GetArrayItem(ohlcv, (int)i))) {
            valid_count++;
        }
    }
    if (valid_count == 0) {
        cJSON_Delete(root);
        free(body);
        return ESP_ERR_INVALID_RESPONSE;
    }

    size_t keep = valid_count > BITCOIN_HISTORY_MAX ? BITCOIN_HISTORY_MAX : valid_count;
    size_t valid_index = 0;
    size_t output_index = 0;
    for (size_t i = count; i > 0 && output_index < keep; i--) {
        cJSON *close = ohlcv_close(cJSON_GetArrayItem(ohlcv, (int)(i - 1)));
        if (!close) {
            continue;
        }

        size_t target_index = keep == 1
                                  ? valid_count - 1
                                  : output_index * (valid_count - 1) / (keep - 1);
        if (valid_index == target_index) {
            data->history[output_index++] = close->valuedouble;
        }
        valid_index++;
    }

    cJSON_Delete(root);
    free(body);
    if (output_index == 0) {
        return ESP_ERR_INVALID_RESPONSE;
    }
    data->history_count = output_index;
    data->range = range;
    return ESP_OK;
}

esp_err_t bitcoin_fetch(bitcoin_data_t *data,
                        bitcoin_range_t range,
                        uint32_t *retry_after_seconds)
{
    if (!data || range < BITCOIN_RANGE_1H || range > BITCOIN_RANGE_MAX) {
        return ESP_ERR_INVALID_ARG;
    }
    if (retry_after_seconds) {
        *retry_after_seconds = 0;
    }
    if (COINGECKO_API_KEY[0] == '\0') {
        ESP_LOGE(TAG, "CoinGecko API key missing; set COINGECKO_API_KEY in .env");
        return ESP_ERR_INVALID_STATE;
    }

    char *body = NULL;
    esp_err_t err = http_get_body_with_header(
        "https://api.coingecko.com/api/v3/coins/markets"
        "?vs_currency=usd&ids=bitcoin&price_change_percentage=24h",
        "x-cg-demo-api-key", COINGECKO_API_KEY, &body, NULL, retry_after_seconds);
    if (err != ESP_OK || !body) {
        free(body);
        return err != ESP_OK ? err : ESP_FAIL;
    }
    {
        cJSON *root = cJSON_Parse(body);
        cJSON *btc = cJSON_IsArray(root) ? cJSON_GetArrayItem(root, 0) : NULL;
        cJSON *price = btc ? cJSON_GetObjectItemCaseSensitive(btc, "current_price") : NULL;
        cJSON *change = btc ? cJSON_GetObjectItemCaseSensitive(btc, "price_change_percentage_24h") : NULL;
        cJSON *high = btc ? cJSON_GetObjectItemCaseSensitive(btc, "high_24h") : NULL;
        cJSON *low = btc ? cJSON_GetObjectItemCaseSensitive(btc, "low_24h") : NULL;
        if (!cJSON_IsNumber(price)) {
            cJSON_Delete(root);
            free(body);
            return ESP_ERR_INVALID_RESPONSE;
        }
        data->price_usd = price->valuedouble;
        if (change && cJSON_IsNumber(change)) {
            data->change_24h = change->valuedouble;
        }
        if (high && cJSON_IsNumber(high)) {
            data->high_24h = high->valuedouble;
        }
        if (low && cJSON_IsNumber(low)) {
            data->low_24h = low->valuedouble;
        }
        cJSON_Delete(root);
    }
    free(body);

    err = fetch_ohlcv(data, range, retry_after_seconds);
    if (err != ESP_OK) {
        return err;
    }

    ESP_LOGI(TAG, "BTC/USD %.2f, 24h %.2f%%, range %d",
             data->price_usd, data->change_24h, range);
    return ESP_OK;
}
