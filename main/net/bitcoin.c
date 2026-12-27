#include "net/bitcoin.h"

#include <math.h>
#include <string.h>

#include "cJSON.h"
#include "esp_log.h"
#include "net/http_get.h"

static const char *TAG = "bitcoin";

static void set_demo_data(bitcoin_data_t *data)
{
    static const double demo[] = {
        67300, 66900, 68100, 68500, 67200, 64800, 65500, 64400,
        61000, 63200, 62000, 63200, 65200, 64500, 68100, 67400,
        66300, 67000, 68300, 70200, 73600, 71800, 71100, 72400,
        71800, 70900, 69300, 70100, 70600, 70200, 69900, 71300
    };

    memset(data, 0, sizeof(*data));
    data->price_eur = 69313.0;
    data->change_24h = 2.49;
    data->high_24h = 107425.0;
    data->low_24h = 69000.0;
    memcpy(data->history, demo, sizeof(demo));
    data->history_count = sizeof(demo) / sizeof(demo[0]);
}

esp_err_t bitcoin_fetch(bitcoin_data_t *data)
{
    if (!data) {
        return ESP_ERR_INVALID_ARG;
    }

    set_demo_data(data);

    char *body = NULL;
    esp_err_t err = http_get_body(
        "https://api.coingecko.com/api/v3/simple/price"
        "?ids=bitcoin&vs_currencies=eur&include_24hr_change=true"
        "&include_24hr_high=true&include_24hr_low=true",
        &body, NULL);
    if (err == ESP_OK && body) {
        cJSON *root = cJSON_Parse(body);
        cJSON *btc = root ? cJSON_GetObjectItemCaseSensitive(root, "bitcoin") : NULL;
        cJSON *eur = btc ? cJSON_GetObjectItemCaseSensitive(btc, "eur") : NULL;
        cJSON *change = btc ? cJSON_GetObjectItemCaseSensitive(btc, "eur_24h_change") : NULL;
        cJSON *high = btc ? cJSON_GetObjectItemCaseSensitive(btc, "eur_24h_high") : NULL;
        cJSON *low = btc ? cJSON_GetObjectItemCaseSensitive(btc, "eur_24h_low") : NULL;
        if (eur && cJSON_IsNumber(eur)) {
            data->price_eur = eur->valuedouble;
        }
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
    err = http_get_body(
        "https://api.coingecko.com/api/v3/coins/bitcoin/market_chart"
        "?vs_currency=eur&days=2&interval=hourly",
        &body, NULL);
    if (err == ESP_OK && body) {
        cJSON *root = cJSON_Parse(body);
        cJSON *prices = root ? cJSON_GetObjectItemCaseSensitive(root, "prices") : NULL;
        if (cJSON_IsArray(prices)) {
            size_t count = cJSON_GetArraySize(prices);
            size_t start = count > BITCOIN_HISTORY_MAX ? count - BITCOIN_HISTORY_MAX : 0;
            data->history_count = 0;
            for (size_t i = start; i < count; i++) {
                cJSON *point = cJSON_GetArrayItem(prices, (int)i);
                cJSON *value = point && cJSON_IsArray(point) ? cJSON_GetArrayItem(point, 1) : NULL;
                if (value && cJSON_IsNumber(value)) {
                    data->history[data->history_count++] = value->valuedouble;
                }
            }
        }
        cJSON_Delete(root);
    }
    free(body);

    ESP_LOGI(TAG, "BTC/EUR %.2f, 24h %.2f%%", data->price_eur, data->change_24h);
    return ESP_OK;
}
