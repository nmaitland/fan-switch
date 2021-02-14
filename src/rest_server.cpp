/* HTTP Restful API Server

   This example code is in the Public Domain (or CC0 licensed, at your option.)

   Unless required by applicable law or agreed to in writing, this
   software is distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR
   CONDITIONS OF ANY KIND, either express or implied.
*/
#include <string.h>
#include <fcntl.h>
#include "esp_http_server.h"
#include "esp_system.h"
#include "esp_log.h"
#include "esp_vfs.h"
#include "cJSON.h"
#include "mdns.h"

#include "hardware.h"

static const char *REST_TAG = "esp-rest";
#define REST_CHECK(a, str, goto_tag, ...)                                              \
    do                                                                                 \
    {                                                                                  \
        if (!(a))                                                                      \
        {                                                                              \
            ESP_LOGE(REST_TAG, "%s(%d): " str, __FUNCTION__, __LINE__, ##__VA_ARGS__); \
            goto goto_tag;                                                             \
        }                                                                              \
    } while (0)

#define FILE_PATH_MAX (ESP_VFS_PATH_MAX + 128)
#define SCRATCH_BUFSIZE (10240)

typedef struct rest_server_context {
    char scratch[SCRATCH_BUFSIZE];
} rest_server_context_t;

#define CHECK_FILE_EXTENSION(filename, ext) (strcasecmp(&filename[strlen(filename) - strlen(ext)], ext) == 0)

/* 
* mDNS server parameters
*/
#define MDNS_INSTANCE "esp fan controller server"
#define CONFIG_EXAMPLE_MDNS_HOST_NAME "fan_server"

esp_err_t initialise_mdns(void)
{
    ESP_ERROR_CHECK(mdns_init());
    ESP_ERROR_CHECK(mdns_hostname_set(CONFIG_EXAMPLE_MDNS_HOST_NAME));
    ESP_ERROR_CHECK(mdns_instance_name_set(MDNS_INSTANCE));
    ESP_ERROR_CHECK(mdns_service_add("ESP32-WebServer", "_http", "_tcp", 80, NULL, 0));
    return ESP_OK;
}


/* Simple handler for fan speed control */
static esp_err_t fan_level_post_handler(httpd_req_t *req)
{
    int total_len = req->content_len;
    int cur_len = 0;
    char *buf = ((rest_server_context_t *)(req->user_ctx))->scratch;
    int received = 0;
    if (total_len >= SCRATCH_BUFSIZE) {
        /* Respond with 500 Internal Server Error */
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "content too long");
        return ESP_FAIL;
    }
    while (cur_len < total_len) {
        received = httpd_req_recv(req, buf + cur_len, total_len);
        if (received <= 0) {
            /* Respond with 500 Internal Server Error */
            httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Failed to post control value");
            return ESP_FAIL;
        }
        cur_len += received;
    }
    buf[total_len] = '\0';

    cJSON *root = cJSON_Parse(buf);
    int new_speed = cJSON_GetObjectItem(root, "speed")->valueint;
    ESP_LOGI(REST_TAG, "Fan level: speed = %d", new_speed);
    cJSON_Delete(root);
    httpd_resp_sendstr(req, "Post fan speed successful");
    return ESP_OK;
}

/* Simple handler for getting system handler */
static esp_err_t system_info_get_handler(httpd_req_t *req)
{
    ESP_LOGI(REST_TAG, "Received system info request");
    httpd_resp_set_type(req, "application/json");
    cJSON *root = cJSON_CreateObject();
    esp_chip_info_t chip_info;
    esp_chip_info(&chip_info);
    cJSON_AddStringToObject(root, "version", IDF_VER);
    cJSON_AddNumberToObject(root, "cores", chip_info.cores);
    const char *sys_info = cJSON_Print(root);
    httpd_resp_sendstr(req, sys_info);
    free((void *)sys_info);
    cJSON_Delete(root);
    return ESP_OK;
}

/* Simple handler for getting temperature data */
static esp_err_t temperature_data_get_handler(httpd_req_t *req)
{
    httpd_resp_set_type(req, "application/json");
    cJSON *root = cJSON_CreateObject();
    cJSON_AddNumberToObject(root, "raw", esp_random() % 20);
    const char *sys_info = cJSON_Print(root);
    httpd_resp_sendstr(req, sys_info);
    free((void *)sys_info);
    cJSON_Delete(root);
    return ESP_OK;
}

/* get handler for setting fan speed */
static esp_err_t fan_level_get_handler(httpd_req_t *req)
{
    int fanSpeed = -1;
    httpd_resp_set_type(req, "application/json");
    cJSON *root = cJSON_CreateObject();

    ESP_LOGI(REST_TAG, "Received fan get request: %s", req->uri);
    int url_len = strlen("/api/v1/fan/");
    if (strlen(req->uri) < url_len + 1) {
        fanSpeed = getFanSpeed();
        cJSON_AddNumberToObject(root, "fanSpeed", fanSpeed);
    }
    else {
        if (req->uri[url_len] == '+') {
            fanSpeed = increaseFanSpeed();
            cJSON_AddNumberToObject(root, "fanSpeed", fanSpeed);
        }
        else if (req->uri[url_len] == '-') {
            fanSpeed = decreaseFanSpeed();
            cJSON_AddNumberToObject(root, "fanSpeed", fanSpeed);
        }
        else {
            httpd_resp_set_status(req, HTTPD_400);
        }
    }
    const char *response = cJSON_Print(root);
    httpd_resp_sendstr(req, response);
    free((void *)response);
    cJSON_Delete(root);

    return ESP_OK;
}

esp_err_t start_rest_server(void)
{

    httpd_handle_t server = NULL;
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.uri_match_fn = httpd_uri_match_wildcard;

    rest_server_context_t *rest_context = (rest_server_context_t*)calloc(1, sizeof(rest_server_context_t));

    /* URI handler for fetching system info */
    httpd_uri_t system_info_get_uri = {
        .uri = "/api/v1/system/info",
        .method = HTTP_GET,
        .handler = system_info_get_handler,
        .user_ctx = rest_context
    };

    /* URI handler for fetching temperature data */
    httpd_uri_t temperature_data_get_uri = {
        .uri = "/api/v1/temp/raw",
        .method = HTTP_GET,
        .handler = temperature_data_get_handler,
        .user_ctx = rest_context
    };

    /* URI handler for fan control */
    httpd_uri_t fan_level_post_uri = {
        .uri = "/api/v1/fan/level",
        .method = HTTP_POST,
        .handler = fan_level_post_handler,
        .user_ctx = rest_context
    };

    /* URI handler for fan control */
    httpd_uri_t fan_level_get_uri = {
        .uri = "/api/v1/fan/*",
        .method = HTTP_GET,
        .handler = fan_level_get_handler,
        .user_ctx = rest_context
    };


    ESP_LOGI(REST_TAG, "Starting HTTP Server");
    REST_CHECK(httpd_start(&server, &config) == ESP_OK, "Start server failed", err_start);

    httpd_register_uri_handler(server, &system_info_get_uri);
    httpd_register_uri_handler(server, &temperature_data_get_uri);
    httpd_register_uri_handler(server, &fan_level_post_uri);
    httpd_register_uri_handler(server, &fan_level_get_uri);

    return ESP_OK;
err_start:
    free(rest_context);
    return ESP_FAIL;
}