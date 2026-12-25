#include "network.h"

#include <stdatomic.h>

#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "esp_crc.h"
#include "host/ble_hs.h"
#include "nimble/ble.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"
#include "host/util/util.h"
#include "esp_wifi.h"
#include "mqtt_client.h"
#include "esp_mac.h"

#define BLE_EVT_CREDS_RECEIVED  BIT0
#define BLE_EVT_SHUTTING_DOWN   BIT1

#define WIFI_EVT_GOT_IP        BIT0
#define WIFI_EVT_DISCONNECTED  BIT1
#define WIFI_EVT_HAS_IP        BIT2
#define WIFI_EVT_STOPPING      BIT3
#define MQTT_EVT_CONNECTED     BIT4
#define MQTT_EVT_DISCONNECTED  BIT5

void ble_store_config_init(void);

static const char* TAG = "Network";

enum NET_STATE {
    NET_STATE_INITIALIZING,
    NET_STATE_DISCONNECTED,
    NET_STATE_CONNECTING_BLE,
    NET_STATE_CONNECTING_WIFI,
    NET_STATE_CONNECTING_MQTT,
    NET_STATE_CONNECTED,
    NET_STATE_ERROR
};

typedef struct {
    uint32_t magic;
    uint32_t version;
    uint8_t ssid_len;
    uint8_t password_len;
    uint8_t mqtt_broker_len;
    char ssid[32];
    char password[64];
    char mqtt_broker[128];
    uint32_t crc;
} network_credentials_t;

#define NETWORK_CREDENTIALS_SERIALIZED_SIZE (4 + 4 + 1 + 1 + 1 + 32 + 64 + 128 + 4)

static enum NET_STATE net_state = NET_STATE_INITIALIZING;
static network_credentials_t network_credentials;
static network_credentials_t pending;
static bool credentials_saved = false;

const char NVS_NAMESPACE[] = "network";
const char NVS_KEY_NETWORK_CREDENTIALS[] = "network_credentials";
const uint32_t NETWORK_CREDENTIALS_MAGIC = 0xAA55;

static bool ble_init = false;
static EventGroupHandle_t ble_events;
static uint8_t own_addr;
static uint16_t ble_conn_handle = BLE_HS_CONN_HANDLE_NONE;
static TickType_t ble_started_at;
static const uint32_t ble_wifi_retry_ms = 5 * 60 * 1000;

static const ble_uuid128_t service_uuid = BLE_UUID128_INIT(0x8d, 0xb2, 0x2e, 0x06, 0xdf, 0x1c, 0x49, 0x08, 0x8b, 0x17, 0xf0, 0xc9, 0x27, 0x7e, 0xbe, 0xa6);
static const ble_uuid128_t ssid_uuid = BLE_UUID128_INIT(0x8d, 0xb2, 0x2e, 0x06, 0xdf, 0x1c, 0x49, 0x08, 0x8b, 0x17, 0xf0, 0xc9, 0x27, 0x7e, 0xbe, 0xa7);
static const ble_uuid128_t pass_uuid = BLE_UUID128_INIT(0x8d, 0xb2, 0x2e, 0x06, 0xdf, 0x1c, 0x49, 0x08, 0x8b, 0x17, 0xf0, 0xc9, 0x27, 0x7e, 0xbe, 0xa8);
static const ble_uuid128_t mqtt_uuid = BLE_UUID128_INIT(0x8d, 0xb2, 0x2e, 0x06, 0xdf, 0x1c, 0x49, 0x08, 0x8b, 0x17, 0xf0, 0xc9, 0x27, 0x7e, 0xbe, 0xa9);
static const ble_uuid128_t commit_uuid = BLE_UUID128_INIT(0x8d, 0xb2, 0x2e, 0x06, 0xdf, 0x1c, 0x49, 0x08, 0x8b, 0x17, 0xf0, 0xc9, 0x27, 0x7e, 0xbe, 0xaa);
static const ble_uuid128_t sensor_id_uuid = BLE_UUID128_INIT(0x8d, 0xb2, 0x2e, 0x06, 0xdf, 0x1c, 0x49, 0x08, 0x8b, 0x17, 0xf0, 0xc9, 0x27, 0x7e, 0xbe, 0xab);
enum {FIELD_SSID, FIELD_PASSWORD, FIELD_MQTT_BROKER, FIELD_COMMIT};

static bool wifi_init = false;
static esp_netif_t *wifi_netif = NULL;
static EventGroupHandle_t net_events;
static esp_event_handler_instance_t wifi_event_handler = NULL;
static esp_event_handler_instance_t ip_event_handler = NULL;
static volatile uint8_t wifi_last_reason = 0;

static const uint8_t max_new_retries = 3;
static const uint8_t max_saved_retries = 10;
static const uint32_t wifi_retry_base_ms = 2000;
static const uint32_t wifi_retry_max_ms = 60000;
static uint8_t wifi_failures = 0;
static uint8_t wifi_cred_failures = 0;
static bool wifi_retry_pending = false;
static TickType_t wifi_retry_at = 0;

char sensor_id[13]; // Station MAC address as hex

static esp_mqtt_client_handle_t mqtt_client = NULL;
static bool mqtt_started = false;
static atomic_bool mqtt_connected = false; // Read by other tasks
static char mqtt_uri[sizeof("mqtt://") + sizeof(((network_credentials_t *)0)->mqtt_broker)];
static uint8_t mqtt_failures = 0;
static bool mqtt_retry_pending = false;
static TickType_t mqtt_retry_at = 0;

static int writeField(struct os_mbuf *om, char *dst, size_t cap, uint8_t *out_len) {
    uint16_t len = OS_MBUF_PKTLEN(om);
    if (len == 0 || len > cap) return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
    memset(dst, 0, cap);
    if (ble_hs_mbuf_to_flat(om, dst, cap, NULL) != 0) return BLE_ATT_ERR_UNLIKELY;
    *out_len = (uint8_t)len;
    return 0;
}

static int provAccessCb(uint16_t conn, uint16_t attr, struct ble_gatt_access_ctxt *ctxt, void *arg) {
    if (ctxt->op != BLE_GATT_ACCESS_OP_WRITE_CHR) return BLE_ATT_ERR_UNLIKELY;
    switch ((int)(intptr_t)arg) {
        case FIELD_SSID:     return writeField(ctxt->om, pending.ssid, sizeof(pending.ssid), &pending.ssid_len);
        case FIELD_PASSWORD: return writeField(ctxt->om, pending.password, sizeof(pending.password), &pending.password_len);
        case FIELD_MQTT_BROKER:   return writeField(ctxt->om, pending.mqtt_broker, sizeof(pending.mqtt_broker), &pending.mqtt_broker_len);
        case FIELD_COMMIT:
            if (pending.ssid_len == 0 || pending.mqtt_broker_len == 0) return BLE_ATT_ERR_UNLIKELY;
            if (pending.password_len != 0 && pending.password_len < 8) return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
            xEventGroupSetBits(ble_events, BLE_EVT_CREDS_RECEIVED);
            return 0;
    }
    return BLE_ATT_ERR_UNLIKELY;
}

static int provIdAccessCb(uint16_t conn, uint16_t attr, struct ble_gatt_access_ctxt *ctxt, void *arg) {
    if (ctxt->op != BLE_GATT_ACCESS_OP_READ_CHR) return BLE_ATT_ERR_UNLIKELY;
    return os_mbuf_append(ctxt->om, sensor_id, strlen(sensor_id)) == 0 ? 0 : BLE_ATT_ERR_INSUFFICIENT_RES;
}

static const struct ble_gatt_svc_def prov_svcs[] = {
    {
        .type = BLE_GATT_SVC_TYPE_PRIMARY,
        .uuid = &service_uuid.u,
        .characteristics = (struct ble_gatt_chr_def[]) {
            { .uuid = &ssid_uuid.u,   .access_cb = provAccessCb, .arg = (void *)FIELD_SSID,     .flags = BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_WRITE_ENC },
            { .uuid = &pass_uuid.u,   .access_cb = provAccessCb, .arg = (void *)FIELD_PASSWORD, .flags = BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_WRITE_ENC },
            { .uuid = &mqtt_uuid.u, .access_cb = provAccessCb, .arg = (void *)FIELD_MQTT_BROKER,   .flags = BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_WRITE_ENC },
            { .uuid = &commit_uuid.u, .access_cb = provAccessCb, .arg = (void *)FIELD_COMMIT,   .flags = BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_WRITE_ENC },
            { .uuid = &sensor_id_uuid.u, .access_cb = provIdAccessCb, .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_READ_ENC },
            { 0 }
        },
    },
    { 0 }
};

static void serializeNetworkCredentials(const network_credentials_t *credentials, char *out_buffer) {
    memcpy(out_buffer, &credentials->magic, sizeof(credentials->magic));
    out_buffer += sizeof(credentials->magic);
    memcpy(out_buffer, &credentials->version, sizeof(credentials->version));
    out_buffer += sizeof(credentials->version);
    memcpy(out_buffer, &credentials->ssid_len, sizeof(credentials->ssid_len));
    out_buffer += sizeof(credentials->ssid_len);
    memcpy(out_buffer, &credentials->password_len, sizeof(credentials->password_len));
    out_buffer += sizeof(credentials->password_len);
    memcpy(out_buffer, &credentials->mqtt_broker_len, sizeof(credentials->mqtt_broker_len));
    out_buffer += sizeof(credentials->mqtt_broker_len);
    memcpy(out_buffer, credentials->ssid, sizeof(credentials->ssid));
    out_buffer += sizeof(credentials->ssid);
    memcpy(out_buffer, credentials->password, sizeof(credentials->password));
    out_buffer += sizeof(credentials->password);
    memcpy(out_buffer, credentials->mqtt_broker, sizeof(credentials->mqtt_broker));
    out_buffer += sizeof(credentials->mqtt_broker);
    memcpy(out_buffer, &credentials->crc, sizeof(credentials->crc));
}

static void decodeNetworkCredentials(const char *in_buffer, network_credentials_t *credentials) {
    memcpy(&credentials->magic, in_buffer, sizeof(credentials->magic));
    in_buffer += sizeof(credentials->magic);
    memcpy(&credentials->version, in_buffer, sizeof(credentials->version));
    in_buffer += sizeof(credentials->version);
    memcpy(&credentials->ssid_len, in_buffer, sizeof(credentials->ssid_len));
    in_buffer += sizeof(credentials->ssid_len);
    memcpy(&credentials->password_len, in_buffer, sizeof(credentials->password_len));
    in_buffer += sizeof(credentials->password_len);
    memcpy(&credentials->mqtt_broker_len, in_buffer, sizeof(credentials->mqtt_broker_len));
    in_buffer += sizeof(credentials->mqtt_broker_len);
    memcpy(credentials->ssid, in_buffer, sizeof(credentials->ssid));
    in_buffer += sizeof(credentials->ssid);
    memcpy(credentials->password, in_buffer, sizeof(credentials->password));
    in_buffer += sizeof(credentials->password);
    memcpy(credentials->mqtt_broker, in_buffer, sizeof(credentials->mqtt_broker));
    in_buffer += sizeof(credentials->mqtt_broker);
    memcpy(&credentials->crc, in_buffer, sizeof(credentials->crc));
}

static uint32_t credentialsCrc(const network_credentials_t *credentials) {
    char buffer[NETWORK_CREDENTIALS_SERIALIZED_SIZE];
    serializeNetworkCredentials(credentials, buffer);
    return esp_crc32_le(0, (const uint8_t *)buffer, sizeof(buffer) - sizeof(credentials->crc));
}

static void initSensorId(void)
{
    uint8_t mac[6];
    ESP_ERROR_CHECK(esp_read_mac(mac, ESP_MAC_WIFI_STA));
    snprintf(sensor_id, sizeof(sensor_id), "%02x%02x%02x%02x%02x%02x",
             mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
}

static int gapEventCb(struct ble_gap_event *event, void *arg);

static void startAdvertising(void) {
    struct ble_hs_adv_fields fields = {0};
    const char *name = ble_svc_gap_device_name();
    fields.flags = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP;
    fields.name = (uint8_t *)name;
    fields.name_len = strlen(name);
    fields.name_is_complete = 1;
    ble_gap_adv_set_fields(&fields);

    struct ble_hs_adv_fields rsp = {0};
    rsp.uuids128 = &service_uuid;
    rsp.num_uuids128 = 1;
    rsp.uuids128_is_complete = 1;
    ble_gap_adv_rsp_set_fields(&rsp);

    struct ble_gap_adv_params adv = {
        .conn_mode = BLE_GAP_CONN_MODE_UND,
        .disc_mode = BLE_GAP_DISC_MODE_GEN,
        .itvl_min = BLE_GAP_ADV_FAST_INTERVAL2_MIN,
        .itvl_max = BLE_GAP_ADV_FAST_INTERVAL2_MAX
    };
    int rc = ble_gap_adv_start(own_addr, NULL, BLE_HS_FOREVER, &adv, gapEventCb, NULL);
    if (rc != 0) ESP_LOGE(TAG, "adv start failed: %d", rc);
}

static int gapEventCb(struct ble_gap_event *event, void *arg) {
    bool shutting_down = xEventGroupGetBits(ble_events) & BLE_EVT_SHUTTING_DOWN;
    switch (event->type) {
        case BLE_GAP_EVENT_CONNECT:
            if (event->connect.status == 0) ble_conn_handle = event->connect.conn_handle;
            else if (!shutting_down) startAdvertising();
            break;
        case BLE_GAP_EVENT_DISCONNECT:
            ble_conn_handle = BLE_HS_CONN_HANDLE_NONE;
            if (!shutting_down) startAdvertising();
            break;
        case BLE_GAP_EVENT_ADV_COMPLETE:
            if (!shutting_down) startAdvertising();
            break;
    }
    return 0;
}

static void onSync(void) {
    ble_hs_util_ensure_addr(0);
    ble_hs_id_infer_auto(0, &own_addr);
    startAdvertising();
}

static void onReset(int reason) {
    ESP_LOGW(TAG, "NimBLE reset, reason %d", reason);
}

static void bleHostTask(void *param) {
    nimble_port_run(); // returns when nimble_port_stop() is called
    nimble_port_freertos_deinit();
}

static esp_err_t bleStart(void) {
    if (ble_events == NULL) ble_events = xEventGroupCreate();
    xEventGroupClearBits(ble_events, BLE_EVT_CREDS_RECEIVED | BLE_EVT_SHUTTING_DOWN);
    memset(&pending, 0, sizeof(pending));

    esp_err_t err = nimble_port_init();   // needs nvs_flash_init() first (main.c does this)
    if (err != ESP_OK) return err;

    ble_hs_cfg.sync_cb = onSync;
    ble_hs_cfg.reset_cb = onReset;

    ble_svc_gap_init();
    ble_svc_gatt_init();
    if (ble_gatts_count_cfg(prov_svcs) != 0 || ble_gatts_add_svcs(prov_svcs) != 0) {
        nimble_port_deinit();
        return ESP_FAIL;
    }
    ble_svc_gap_device_name_set("sensor-setup");

    ble_hs_cfg.sm_bonding = 1;
    ble_hs_cfg.sm_our_key_dist = BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID;
    ble_hs_cfg.sm_their_key_dist = BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID;
    ble_hs_cfg.store_status_cb = ble_store_util_status_rr; // evicts the oldest bond when full
    ble_store_config_init();

    nimble_port_freertos_init(bleHostTask);
    ble_started_at = xTaskGetTickCount();
    ble_init = true;
    return ESP_OK;
}

static void bleStop(void) {
    xEventGroupSetBits(ble_events, BLE_EVT_SHUTTING_DOWN);
    vTaskDelay(pdMS_TO_TICKS(200));
    ble_gap_adv_stop();
    if (ble_conn_handle != BLE_HS_CONN_HANDLE_NONE) {
        ble_gap_terminate(ble_conn_handle, BLE_ERR_REM_USER_CONN_TERM);
        vTaskDelay(pdMS_TO_TICKS(100));
    }
    nimble_port_stop();
    nimble_port_deinit();
    ble_init = false;
}

static bool validateNetworkCredentials(const network_credentials_t *credentials) {
    if (credentials == NULL ||
        credentials->magic != NETWORK_CREDENTIALS_MAGIC ||
        credentials->version == 0 || credentials->ssid_len == 0 ||
        credentials->mqtt_broker_len == 0) {
        return false;
    }
    return credentialsCrc(credentials) == credentials->crc;
}

static void stageNetworkCredentials(void) {
    pending.magic = NETWORK_CREDENTIALS_MAGIC;
    pending.version = 1;
    pending.crc = credentialsCrc(&pending);
    network_credentials = pending;
    credentials_saved = false;
}

static esp_err_t saveNetworkCredentials(void) {
    char buffer[NETWORK_CREDENTIALS_SERIALIZED_SIZE];
    serializeNetworkCredentials(&network_credentials, buffer);

    nvs_handle_t h;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &h);
    if (err != ESP_OK) return err;
    err = nvs_set_blob(h, NVS_KEY_NETWORK_CREDENTIALS, buffer, sizeof(buffer));
    if (err == ESP_OK) err = nvs_commit(h);
    nvs_close(h);
    if (err == ESP_OK) credentials_saved = true;
    return err;
}

static bool loadNetworkCredentials(void) {
    memset(&network_credentials, 0, sizeof(network_credentials));
    credentials_saved = false;

    nvs_handle_t nvs_handle;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READONLY, &nvs_handle);
    if (err != ESP_OK) {
        if (err != ESP_ERR_NVS_NOT_FOUND) ESP_LOGE(TAG, "opening nvs failed with %d", err);
        return false;
    }

    char buffer[NETWORK_CREDENTIALS_SERIALIZED_SIZE];
    size_t size = sizeof(buffer);
    err = nvs_get_blob(nvs_handle, NVS_KEY_NETWORK_CREDENTIALS, buffer, &size);
    nvs_close(nvs_handle);
    if (err != ESP_OK) {
        if (err != ESP_ERR_NVS_NOT_FOUND) ESP_LOGE(TAG, "reading credentials failed with %d", err);
        return false;
    }
    if (size != sizeof(buffer)) return false;

    decodeNetworkCredentials(buffer, &network_credentials);
    if (!validateNetworkCredentials(&network_credentials)) {
        memset(&network_credentials, 0, sizeof(network_credentials));
        return false;
    }
    credentials_saved = true;
    return true;
}

static void wifiEventHandler(void* arg, esp_event_base_t event_base, int32_t event_id, void* event_data) {
    if (xEventGroupGetBits(net_events) & WIFI_EVT_STOPPING) return;

    switch (event_id) {
        case WIFI_EVENT_STA_START:
            esp_wifi_connect();
            break;
        case WIFI_EVENT_STA_CONNECTED: {
            wifi_event_sta_connected_t* event = (wifi_event_sta_connected_t*)event_data;
            ESP_LOGI(TAG, "station associated with:");
            ESP_LOG_BUFFER_CHAR(TAG, event->ssid, event->ssid_len);
            break;
        }
        case WIFI_EVENT_STA_DISCONNECTED: {
            wifi_event_sta_disconnected_t* event = (wifi_event_sta_disconnected_t*)event_data;
            ESP_LOGW(TAG, "station disconnected, reason %d, rssi %d", event->reason, event->rssi);
            wifi_last_reason = event->reason;
            xEventGroupClearBits(net_events, WIFI_EVT_HAS_IP);
            xEventGroupSetBits(net_events, WIFI_EVT_DISCONNECTED);
            break;
        }
        default:
            break;
    }
}

static void ipEventHandler(void* arg, esp_event_base_t event_base, int32_t event_id, void* event_data) {
    EventBits_t bits = xEventGroupGetBits(net_events);
    if (bits & WIFI_EVT_STOPPING) return;

    switch (event_id) {
        case IP_EVENT_STA_GOT_IP: {
            ip_event_got_ip_t *event = (ip_event_got_ip_t *)event_data;
            if ((bits & WIFI_EVT_HAS_IP) && !event->ip_changed) break;
            ESP_LOGI(TAG, "connected to wifi");
            xEventGroupSetBits(net_events, WIFI_EVT_HAS_IP | WIFI_EVT_GOT_IP);
            break;
        }
        case IP_EVENT_STA_LOST_IP:
            if (bits & WIFI_EVT_HAS_IP) {
                ESP_LOGW(TAG, "lost ip, reconnecting");
                xEventGroupClearBits(net_events, WIFI_EVT_HAS_IP);
                esp_wifi_disconnect();
            }
            break;
        default:
            break;
    }
}

static void wifiStop(void) {
    if (net_events != NULL) xEventGroupSetBits(net_events, WIFI_EVT_STOPPING);

    esp_wifi_stop();
    if (wifi_event_handler != NULL) {
        esp_event_handler_instance_unregister(WIFI_EVENT, ESP_EVENT_ANY_ID, wifi_event_handler);
        wifi_event_handler = NULL;
    }
    if (ip_event_handler != NULL) {
        esp_event_handler_instance_unregister(IP_EVENT, ESP_EVENT_ANY_ID, ip_event_handler);
        ip_event_handler = NULL;
    }
    esp_wifi_deinit();
    if (wifi_netif != NULL) {
        esp_netif_destroy_default_wifi(wifi_netif);
        wifi_netif = NULL;
    }

    wifi_retry_pending = false;
    wifi_init = false;
}

static esp_err_t wifiStart(void) {
    if (!validateNetworkCredentials(&network_credentials)) {
        ESP_LOGE(TAG, "no valid network credentials, not starting wifi");
        return ESP_ERR_INVALID_STATE;
    }

    if (net_events == NULL) net_events = xEventGroupCreate();
    if (net_events == NULL) return ESP_ERR_NO_MEM;
    xEventGroupClearBits(net_events, WIFI_EVT_GOT_IP | WIFI_EVT_DISCONNECTED | WIFI_EVT_HAS_IP | WIFI_EVT_STOPPING);
    wifi_failures = 0;
    wifi_cred_failures = 0;
    wifi_retry_pending = false;

    wifi_netif = esp_netif_create_default_wifi_sta();
    if (wifi_netif == NULL) {
        ESP_LOGE(TAG, "creating wifi sta failed");
        return ESP_FAIL;
    }
    wifi_init_config_t config = WIFI_INIT_CONFIG_DEFAULT();
    esp_err_t status = esp_wifi_init(&config);
    if (status != ESP_OK) {
        ESP_LOGE(TAG, "wifi init failed with %d", status);
        return status;
    }
    status = esp_wifi_set_storage(WIFI_STORAGE_RAM);
    if (status != ESP_OK) {
        ESP_LOGE(TAG, "setting wifi storage failed with %d", status);
        return status;
    }

    status = esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, wifiEventHandler, NULL, &wifi_event_handler);
    if (status != ESP_OK) {
        ESP_LOGE(TAG, "registering wifi event handler failed with %d", status);
        return status;
    }
    status = esp_event_handler_instance_register(IP_EVENT, ESP_EVENT_ANY_ID, ipEventHandler, NULL, &ip_event_handler);
    if (status != ESP_OK) {
        ESP_LOGE(TAG, "registering ip event handler failed with %d", status);
        return status;
    }

    wifi_config_t wifi_config = {0};
    size_t ssid_len = network_credentials.ssid_len;
    if (ssid_len > sizeof(wifi_config.sta.ssid)) ssid_len = sizeof(wifi_config.sta.ssid);
    memcpy(wifi_config.sta.ssid, network_credentials.ssid, ssid_len);

    size_t password_len = network_credentials.password_len;
    if (password_len > sizeof(wifi_config.sta.password)) password_len = sizeof(wifi_config.sta.password);
    memcpy(wifi_config.sta.password, network_credentials.password, password_len);

    // Refuse anything weaker than WPA2 when we have a password; allow open networks otherwise
    wifi_config.sta.threshold.authmode = password_len > 0 ? WIFI_AUTH_WPA2_PSK : WIFI_AUTH_OPEN;
    wifi_config.sta.pmf_cfg.capable = true;
    wifi_config.sta.pmf_cfg.required = false;

    status = esp_wifi_set_mode(WIFI_MODE_STA);
    if (status != ESP_OK) {
        ESP_LOGE(TAG, "setting wifi mode failed with %d", status);
        return status;
    }
    status = esp_wifi_set_config(WIFI_IF_STA, &wifi_config);
    if (status != ESP_OK) {
        ESP_LOGE(TAG, "setting wifi config failed with %d", status);
        return status;
    }

    status = esp_wifi_start();
    if (status != ESP_OK) {
        ESP_LOGE(TAG, "wifi start failed with %d", status);
        return status;
    }

    wifi_init = true;
    return ESP_OK;
}

static bool isCredentialFailure(uint8_t reason) {
    switch (reason) {
        case WIFI_REASON_AUTH_FAIL:
        case WIFI_REASON_AUTH_EXPIRE:
        case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT:
        case WIFI_REASON_HANDSHAKE_TIMEOUT:
        case WIFI_REASON_MIC_FAILURE:
        case WIFI_REASON_NO_AP_FOUND_W_COMPATIBLE_SECURITY:
        case WIFI_REASON_NO_AP_FOUND_IN_AUTHMODE_THRESHOLD:
            return true;
        default:
            return false;
    }
}

static uint32_t retryDelayMs(uint8_t failures) {
    uint8_t shift = failures > 0 ? failures - 1 : 0;
    if (shift > 5) shift = 5;
    uint32_t delay_ms = wifi_retry_base_ms << shift;
    return delay_ms > wifi_retry_max_ms ? wifi_retry_max_ms : delay_ms;
}

static bool wifiHandleDisconnect(void) {
    uint8_t reason = wifi_last_reason;
    if (wifi_failures < UINT8_MAX) wifi_failures++;
    if (isCredentialFailure(reason)) {
        if (wifi_cred_failures < UINT8_MAX) wifi_cred_failures++;
    } else {
        wifi_cred_failures = 0;
    }

    bool give_up = credentials_saved
        ? (wifi_cred_failures > max_new_retries || wifi_failures > max_saved_retries)
        : wifi_failures > max_new_retries;
    if (give_up) {
        ESP_LOGE(TAG, "giving up on wifi after %d failures (last reason %d)", wifi_failures, reason);
        return true;
    }

    uint32_t delay_ms = retryDelayMs(wifi_failures);
    ESP_LOGI(TAG, "retrying wifi in %lu ms (failure %d)", (unsigned long)delay_ms, wifi_failures);
    wifi_retry_at = xTaskGetTickCount() + pdMS_TO_TICKS(delay_ms);
    wifi_retry_pending = true;
    return false;
}

static void mqttEventHandler(void *arg, esp_event_base_t event_base, int32_t event_id, void *event_data) {
    switch ((esp_mqtt_event_id_t)event_id) {
        case MQTT_EVENT_CONNECTED:
            ESP_LOGI(TAG, "connected to mqtt broker");
            xEventGroupSetBits(net_events, MQTT_EVT_CONNECTED);
            break;
        case MQTT_EVENT_DISCONNECTED:
            ESP_LOGW(TAG, "mqtt disconnected");
            xEventGroupSetBits(net_events, MQTT_EVT_DISCONNECTED);
            break;
        case MQTT_EVENT_ERROR: {
            esp_mqtt_event_handle_t event = (esp_mqtt_event_handle_t)event_data;
            if (event->error_handle != NULL) {
                ESP_LOGW(TAG, "mqtt error, type %d, connect return code %d",
                         event->error_handle->error_type, event->error_handle->connect_return_code);
            }
            break;
        }
        default:
            break;
    }
}

static esp_err_t mqttStart(void) {
    char broker[sizeof(network_credentials.mqtt_broker) + 1] = {0};
    size_t len = network_credentials.mqtt_broker_len;
    if (len > sizeof(network_credentials.mqtt_broker)) len = sizeof(network_credentials.mqtt_broker);
    memcpy(broker, network_credentials.mqtt_broker, len);
    snprintf(mqtt_uri, sizeof(mqtt_uri), "%s%s", strstr(broker, "://") ? "" : "mqtt://", broker);

    esp_mqtt_client_config_t config = {
        .broker.address.uri = mqtt_uri,
        .network.disable_auto_reconnect = true,
    };

    esp_err_t err;
    if (mqtt_client == NULL) {
        mqtt_client = esp_mqtt_client_init(&config);
        if (mqtt_client == NULL) {
            ESP_LOGE(TAG, "mqtt client init failed (broker %s)", mqtt_uri);
            return ESP_FAIL;
        }
        err = esp_mqtt_client_register_event(mqtt_client, (esp_mqtt_event_id_t)ESP_EVENT_ANY_ID, mqttEventHandler, NULL);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "registering mqtt event handler failed with %d", err);
            esp_mqtt_client_destroy(mqtt_client);
            mqtt_client = NULL;
            return err;
        }
    } else {
        err = esp_mqtt_set_config(mqtt_client, &config);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "setting mqtt config failed with %d (broker %s)", err, mqtt_uri);
            return err;
        }
    }

    xEventGroupClearBits(net_events, MQTT_EVT_CONNECTED | MQTT_EVT_DISCONNECTED);
    mqtt_failures = 0;
    mqtt_retry_pending = false;
    err = esp_mqtt_client_start(mqtt_client);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "mqtt start failed with %d", err);
        return err;
    }
    mqtt_started = true;
    return ESP_OK;
}

static void mqttStop(void) {
    atomic_store(&mqtt_connected, false);
    if (mqtt_started) {
        esp_mqtt_client_stop(mqtt_client);
        mqtt_started = false;
    }
    mqtt_retry_pending = false;
    if (net_events != NULL) xEventGroupClearBits(net_events, MQTT_EVT_CONNECTED | MQTT_EVT_DISCONNECTED);
}

static bool mqttHandleDisconnect(void) {
    if (mqtt_failures < UINT8_MAX) mqtt_failures++;
    uint8_t limit = credentials_saved ? max_saved_retries : max_new_retries;
    if (mqtt_failures > limit) {
        ESP_LOGE(TAG, "giving up on mqtt after %d failures (broker %s)", mqtt_failures, mqtt_uri);
        return true;
    }

    uint32_t delay_ms = retryDelayMs(mqtt_failures);
    ESP_LOGI(TAG, "retrying mqtt in %lu ms (failure %d)", (unsigned long)delay_ms, mqtt_failures);
    mqtt_retry_at = xTaskGetTickCount() + pdMS_TO_TICKS(delay_ms);
    mqtt_retry_pending = true;
    return false;
}

static bool retryDue(bool pending, TickType_t at) {
    return pending && (int32_t)(xTaskGetTickCount() - at) >= 0;
}

static enum NET_STATE netService(void) {
    enum NET_STATE next = net_state;
    EventBits_t bits = xEventGroupWaitBits(net_events,
                                           WIFI_EVT_GOT_IP | WIFI_EVT_DISCONNECTED | MQTT_EVT_CONNECTED | MQTT_EVT_DISCONNECTED,
                                           pdTRUE, pdFALSE, pdMS_TO_TICKS(100));

    if (bits & WIFI_EVT_GOT_IP) {
        wifi_failures = 0;
        wifi_cred_failures = 0;
        wifi_retry_pending = false;

        if (mqtt_started) {
            mqttStop();
        }
        bits &= ~(MQTT_EVT_CONNECTED | MQTT_EVT_DISCONNECTED);

        if (mqttStart() != ESP_OK) {
            return credentials_saved ? NET_STATE_ERROR : NET_STATE_CONNECTING_BLE;
        }
        next = NET_STATE_CONNECTING_MQTT;
    }

    if (bits & WIFI_EVT_DISCONNECTED) {
        mqttStop();
        bits &= ~(MQTT_EVT_CONNECTED | MQTT_EVT_DISCONNECTED);
        next = wifiHandleDisconnect() ? NET_STATE_CONNECTING_BLE : NET_STATE_CONNECTING_WIFI;
    }

    if (bits & MQTT_EVT_CONNECTED) {
        if (!credentials_saved) {
            esp_err_t err = saveNetworkCredentials();
            if (err != ESP_OK) ESP_LOGE(TAG, "failed to save credentials: %d", err);
        }
        mqtt_failures = 0;
        mqtt_retry_pending = false;
        next = NET_STATE_CONNECTED;
        atomic_store(&mqtt_connected, true);
    }

    if (bits & MQTT_EVT_DISCONNECTED) {
        atomic_store(&mqtt_connected, false);
        next = mqttHandleDisconnect() ? NET_STATE_CONNECTING_BLE : NET_STATE_CONNECTING_MQTT;
    }

    if (retryDue(wifi_retry_pending, wifi_retry_at)) {
        wifi_retry_pending = false;
        esp_err_t err = esp_wifi_connect();
        if (err != ESP_OK) ESP_LOGE(TAG, "wifi connect failed with %d", err);
    }

    if (retryDue(mqtt_retry_pending, mqtt_retry_at)) {
        mqtt_retry_pending = false;
        esp_err_t err = esp_mqtt_client_reconnect(mqtt_client);
        if (err != ESP_OK) ESP_LOGE(TAG, "mqtt reconnect failed with %d", err);
    }

    return next;
}

static void networkTeardown(void) {
    mqttStop();
    wifiStop();
}

static void fallBackToBle(void) {
    networkTeardown();
    if (!credentials_saved) loadNetworkCredentials();
    net_state = NET_STATE_CONNECTING_BLE;
}

bool networkMqttIsConnected(void) {
    return atomic_load(&mqtt_connected);
}

esp_err_t networkPublish(const char *topic, const char *payload) {
    if (!networkMqttIsConnected()) return ESP_ERR_INVALID_STATE;

    // Enqueue rather than publish so the caller never blocks on the socket.
    // Length 0 means use strlen(payload); QoS 1, not retained.
    int msg_id = esp_mqtt_client_enqueue(mqtt_client, topic, payload, 0, 1, 0, true);
    return msg_id < 0 ? ESP_FAIL : ESP_OK;
}

void networkTask(void *pvParameters) {
    initSensorId();
    ESP_LOGI(TAG, "Publishing under /sensor/%s/", sensor_id);

    for (;;) {
        switch (net_state) {
            case NET_STATE_INITIALIZING:
                net_state = loadNetworkCredentials() ? NET_STATE_CONNECTING_WIFI : NET_STATE_CONNECTING_BLE;
                break;
            case NET_STATE_CONNECTING_BLE: {
                if (!ble_init && bleStart() != ESP_OK) {
                    net_state = NET_STATE_ERROR;
                    break;
                }
                EventBits_t bits = xEventGroupWaitBits(ble_events, BLE_EVT_CREDS_RECEIVED, pdTRUE, pdFALSE, pdMS_TO_TICKS(100));
                if (bits & BLE_EVT_CREDS_RECEIVED) {
                    bleStop();
                    stageNetworkCredentials();
                    net_state = NET_STATE_CONNECTING_WIFI;
                } else if (credentials_saved && ble_conn_handle == BLE_HS_CONN_HANDLE_NONE &&
                           xTaskGetTickCount() - ble_started_at >= pdMS_TO_TICKS(ble_wifi_retry_ms)) {
                    ESP_LOGI(TAG, "not provisioned within %lu s, retrying saved wifi credentials",
                             (unsigned long)(ble_wifi_retry_ms / 1000));
                    bleStop();
                    net_state = NET_STATE_CONNECTING_WIFI;
                }
                break;
            }
            case NET_STATE_CONNECTING_WIFI:
            case NET_STATE_CONNECTING_MQTT:
            case NET_STATE_CONNECTED:
                if (!wifi_init) {
                    esp_err_t err = wifiStart();
                    if (err != ESP_OK) {
                        if (err == ESP_ERR_INVALID_STATE || err == ESP_ERR_WIFI_PASSWORD || err == ESP_ERR_WIFI_SSID) {
                            fallBackToBle();
                        } else {
                            networkTeardown();
                            net_state = NET_STATE_ERROR;
                        }
                        break;
                    }
                }
                net_state = netService();
                if (net_state == NET_STATE_CONNECTING_BLE) {
                    fallBackToBle();
                } else if (net_state == NET_STATE_ERROR) {
                    networkTeardown();
                }
                break;
            case NET_STATE_ERROR:
                ESP_LOGE(TAG, "network error, restarting network setup in 10 s");
                vTaskDelay(pdMS_TO_TICKS(10000));
                net_state = NET_STATE_INITIALIZING;
                break;
            default:
                break;
        }
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}
