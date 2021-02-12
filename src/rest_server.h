#include <esp_err.h>

// #define CONFIG_HTTPD_MAX_REQ_HDR_LEN 1024
// #define CONFIG_SPIFFS_OBJ_NAME_LEN 64
#define CONFIG_EXAMPLE_MDNS_HOST_NAME "fansvc"
#define CONFIG_EXAMPLE_WEB_MOUNT_POINT ""

esp_err_t start_rest_server();
esp_err_t initialise_mdns(void);
