#include "net/bitcoin.h"

#include <stdio.h>
#include <stdlib.h>

#include "cJSON.h"
#include "esp_log.h"
#include "coingecko_config.h"
#include "net/http_get.h"

static const char *TAG = "bitcoin";

static const char *range_days(bitcoin_range_t range)
{
    switch (range) {
    case BITCOIN_RANGE_1H:
    case BITCOIN_RANGE_24H:
        return "1";
    case BITCOIN_RANGE_1W:
        return "7";
    case BITCOIN_RANGE_1M:
        return "30";
    case BITCOIN_RANGE_1Y:
        return "365";
    case BITCOIN_RANGE_MAX:
        return "max";
    }
    return NULL;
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

    body = NULL;
    const char *days = range_days(range);
    char url[192];
    snprintf(url, sizeof(url),
             "https://api.coingecko.com/api/v3/coins/bitcoin/market_chart"
             "?vs_currency=usd&days=%s",
             days);
    err = http_get_body_with_header(
        url,
        "x-cg-demo-api-key", COINGECKO_API_KEY, &body, NULL, retry_after_seconds);
    if (err != ESP_OK || !body) {
        free(body);
        return err != ESP_OK ? err : ESP_FAIL;
    }
    {
        cJSON *root = cJSON_Parse(body);
        cJSON *prices = root ? cJSON_GetObjectItemCaseSensitive(root, "prices") : NULL;
        if (!cJSON_IsArray(prices) || cJSON_GetArraySize(prices) == 0) {
            cJSON_Delete(root);
            free(body);
            return ESP_ERR_INVALID_RESPONSE;
        }

        size_t first = 0;
        size_t count = cJSON_GetArraySize(prices);
        if (range == BITCOIN_RANGE_1H) {
            cJSON *last_point = cJSON_GetArrayItem(prices, (int)(count - 1));
            cJSON *last_time = last_point && cJSON_IsArray(last_point)
                                   ? cJSON_GetArrayItem(last_point, 0) : NULL;
            if (cJSON_IsNumber(last_time)) {
                double cutoff = last_time->valuedouble - 60.0 * 60.0 * 1000.0;
                while (first + 1 < count) {
                    cJSON *point = cJSON_GetArrayItem(prices, (int)first);
                    cJSON *timestamp = point && cJSON_IsArray(point)
                                           ? cJSON_GetArrayItem(point, 0) : NULL;
                    if (!cJSON_IsNumber(timestamp) || timestamp->valuedouble >= cutoff) {
                        break;
                    }
                    first++;
                }
            }
        }

        size_t visible_count = count - first;
        size_t keep = visible_count > BITCOIN_HISTORY_MAX ? BITCOIN_HISTORY_MAX : visible_count;
        data->history_count = 0;
        for (size_t i = 0; i < keep; i++) {
            size_t source = first + (keep == 1 ? 0 : i * (visible_count - 1) / (keep - 1));
            cJSON *point = cJSON_GetArrayItem(prices, (int)source);
            cJSON *value = point && cJSON_IsArray(point) ? cJSON_GetArrayItem(point, 1) : NULL;
            if (cJSON_IsNumber(value)) {
                data->history[data->history_count++] = value->valuedouble;
            }
        }
        data->range = range;
        cJSON_Delete(root);
    }
    free(body);

    ESP_LOGI(TAG, "BTC/USD %.2f, 24h %.2f%%, range %d",
             data->price_usd, data->change_24h, range);
    return ESP_OK;
}
