#include <string.h>
#include <stdlib.h>
#include <errno.h>
#include "esp_wifi.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_http_server.h"
#include "esp_mac.h"
#include "mqtt_client.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "lwip/sockets.h"
#include "app_config.h"
#include "web_config.h"

static const char *TAG = "WEB_CFG";
static httpd_handle_t s_server = NULL;
static TaskHandle_t s_dns_task = NULL;
static const char *CAPTIVE_PORTAL_URL = "http://192.168.4.1/";
static const char MQTT_ROOT_CA_PEM[] =
    "-----BEGIN CERTIFICATE-----\n"
    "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\n"
    "-----END CERTIFICATE-----\n";

/* AP config — built at runtime with hub-MAC format */
static wifi_config_t s_ap_cfg;

/* ======================== DNS CAPTIVE PORTAL ========================
 * Responds to every DNS query with 192.168.4.1 so the OS captive-portal
 * detector immediately opens the browser to the config page.
 * ==================================================================== */
static void dns_server_task(void *arg)
{
    int sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (sock < 0)
    {
        ESP_LOGE(TAG, "DNS: socket() failed: %d", errno);
        vTaskDelete(NULL);
        return;
    }
    int opt = 1;
    setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in sa = {
        .sin_family = AF_INET,
        .sin_port = htons(53),
        .sin_addr.s_addr = htonl(INADDR_ANY),
    };
    if (bind(sock, (struct sockaddr *)&sa, sizeof(sa)) < 0)
    {
        ESP_LOGE(TAG, "DNS: bind(53) failed: %d", errno);
        close(sock);
        vTaskDelete(NULL);
        return;
    }
    ESP_LOGI(TAG, "DNS captive portal listening on UDP :53");

    uint8_t buf[256], resp[256];
    struct sockaddr_in ca;
    socklen_t clen = sizeof(ca);

    while (1)
    {
        int len = recvfrom(sock, buf, sizeof(buf) - 1, 0, (struct sockaddr *)&ca, &clen);
        if (len < 12)
            continue;

        /* Build DNS response — resolve ANY name to 192.168.4.1 */
        resp[0] = buf[0];
        resp[1] = buf[1]; /* transaction ID */
        resp[2] = 0x81;
        resp[3] = 0x80; /* QR=1, AA=1, RCODE=0 */
        resp[4] = 0;
        resp[5] = 1; /* QDCOUNT=1 */
        resp[6] = 0;
        resp[7] = 1; /* ANCOUNT=1 */
        resp[8] = 0;
        resp[9] = 0; /* NSCOUNT=0 */
        resp[10] = 0;
        resp[11] = 0; /* ARCOUNT=0 */

        /* Copy question section */
        int qi = 12;
        while (qi < len && buf[qi] != 0)
            qi += buf[qi] + 1;
        qi += 5; /* null label(1) + QTYPE(2) + QCLASS(2) */
        if (qi > len)
            continue;
        memcpy(resp + 12, buf + 12, qi - 12);

        /* Answer record */
        int ai = qi;
        resp[ai++] = 0xC0;
        resp[ai++] = 0x0C; /* name ptr → offset 12 */
        resp[ai++] = 0x00;
        resp[ai++] = 0x01; /* type A */
        resp[ai++] = 0x00;
        resp[ai++] = 0x01; /* class IN */
        resp[ai++] = 0x00;
        resp[ai++] = 0x00;
        resp[ai++] = 0x00;
        resp[ai++] = 0x3C; /* TTL 60 */
        resp[ai++] = 0x00;
        resp[ai++] = 0x04; /* RDLENGTH 4 */
        resp[ai++] = 192;
        resp[ai++] = 168;
        resp[ai++] = 4;
        resp[ai++] = 1;

        sendto(sock, resp, ai, 0, (struct sockaddr *)&ca, clen);
    }
    close(sock);
    vTaskDelete(NULL);
}

/* ======================== TEST STATE ======================== */
typedef enum
{
    TEST_IDLE,
    TEST_RUNNING,
    TEST_OK,
    TEST_FAIL
} test_status_t;
static volatile test_status_t s_test_status = TEST_IDLE;
static char s_test_msg[128] = "Idle";
static char s_test_ssid[32] = {0};
static char s_test_pass[64] = {0};
static char s_test_broker[128] = {0};
static char s_test_topic[64] = {0};
static char s_test_mqtt_user[64] = {0};
static char s_test_mqtt_pass[64] = {0};

static EventGroupHandle_t s_test_eg = NULL;
#define TEST_OK_BIT BIT0
#define TEST_FAIL_BIT BIT1
#define TEST_MQTT_OK_BIT BIT2
#define TEST_MQTT_FAIL_BIT BIT3
#define TEST_TIMEOUT_MS 10000
#define TEST_MQTT_TIMEOUT_MS 8000

static bool is_secure_broker_uri(const char *uri)
{
    return (strncmp(uri, "mqtts://", 8) == 0) || (strncmp(uri, "wss://", 6) == 0);
}

/* ======================== HTML FORM ======================== */
static const char *HTML_FORM =
    "<!DOCTYPE html><html><head>"
    "<meta charset='utf-8'><meta name='viewport' content='width=device-width,initial-scale=1'>"
    "<title>ESP Mesh Setup</title>"
    "<style>"
    "body{font-family:sans-serif;max-width:420px;margin:40px auto;padding:0 20px}"
    "input[type=text],input[type=password]{width:100%;padding:8px;margin:4px 0 12px;box-sizing:border-box}"
    ".btn{width:100%;padding:12px;border:none;cursor:pointer;font-size:14px;margin-top:6px}"
    ".btn-save{background:#2196F3;color:#fff}"
    ".btn-test{background:#4CAF50;color:#fff}"
    "#tr{padding:10px;margin-top:10px;border-radius:4px;display:none}"
    ".hint{font-size:12px;color:#666;margin-top:-8px;margin-bottom:8px}"
    "</style></head><body>"
    "<h2>ESP Mesh Root Config</h2>"
    "<form id='f'>"
    "WiFi SSID:<input type='text' name='ssid' maxlength='31' required>"
    "WiFi Password:<input type='password' name='pass' maxlength='63'>"
    "Mesh Name:<input type='text' name='mesh_name' maxlength='31' value='my-mesh' required>"
    "<p class='hint'>All nodes must use the same Mesh Name to join this mesh</p>"
    "Mesh Password:<input type='password' name='mesh_pass' maxlength='63' placeholder='min 8 chars' required>"
    "MQTT Broker URI:<input type='text' name='broker' maxlength='127' placeholder='mqtt://192.168.1.100:1883' required>"
    "MQTT Topic Prefix:<input type='text' name='topic' maxlength='63' value='mesh/data'>"
    "MQTT Username:<input type='text' name='muser' maxlength='63' placeholder='optional'>"
    "MQTT Password:<input type='password' name='mpass' maxlength='63' placeholder='optional'>"
    "<button type='button' class='btn btn-test' onclick='doTest()'>&#9654; Test Connection</button>"
    "<div id='tr'></div>"
    "<button type='button' class='btn btn-save' onclick='doSave()'>&#10003; Save &amp; Start</button>"
    "</form>"
    "<script>"
    "function formBody(){"
    "  var f=document.getElementById('f');"
    "  return new URLSearchParams(new FormData(f)).toString();"
    "}"
    "function doTest(){"
    "  var tr=document.getElementById('tr');"
    "  tr.style.display='block';tr.style.background='#fff3cd';tr.innerText='Testing...';"
    "  fetch('/test',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:formBody()})"
    "  .then(function(){setTimeout(poll,500);})"
    "  .catch(function(){setTimeout(poll,2000);});"
    "}"
    "function poll(){"
    "  fetch('/test/result').then(function(r){return r.json();}).then(function(d){"
    "    var tr=document.getElementById('tr');"
    "    tr.innerText=d.msg;"
    "    if(d.status==='ok'){tr.style.background='#d4edda';}"
    "    else if(d.status==='fail'){tr.style.background='#f8d7da';}"
    "    else{tr.style.background='#fff3cd';setTimeout(poll,1500);}"
    "  }).catch(function(){setTimeout(poll,2000);});"
    "}"
    "function doSave(){"
    "  fetch('/config',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:formBody()})"
    "  .then(function(r){return r.text();}).then(function(t){document.body.innerHTML=t;});"
    "}"
    "</script>"
    "</body></html>";

/* ======================== URL HELPERS ======================== */
static void url_decode(char *dst, const char *src, size_t dst_size)
{
    size_t i = 0, j = 0;
    while (src[i] && j < dst_size - 1)
    {
        if (src[i] == '%' && src[i + 1] && src[i + 2])
        {
            char hex[3] = {src[i + 1], src[i + 2], 0};
            dst[j++] = (char)strtol(hex, NULL, 16);
            i += 3;
        }
        else if (src[i] == '+')
        {
            dst[j++] = ' ';
            i++;
        }
        else
        {
            dst[j++] = src[i++];
        }
    }
    dst[j] = 0;
}

static bool parse_form_field(const char *body, const char *key, char *out, size_t out_sz)
{
    char needle[64];
    snprintf(needle, sizeof(needle), "%s=", key);
    const char *p = strstr(body, needle);
    if (!p)
        return false;
    p += strlen(needle);
    const char *end = strchr(p, '&');
    size_t len = end ? (size_t)(end - p) : strlen(p);
    if (len >= 128)
        len = 127;
    char tmp[128];
    memcpy(tmp, p, len);
    tmp[len] = 0;
    url_decode(out, tmp, out_sz);
    return true;
}

static void json_escape(char *dst, size_t dst_sz, const char *src)
{
    size_t j = 0;
    for (size_t i = 0; src[i] && j + 1 < dst_sz; i++)
    {
        char c = src[i];
        if (c == '"' || c == '\\')
        {
            if (j + 2 >= dst_sz)
                break;
            dst[j++] = '\\';
            dst[j++] = c;
        }
        else if ((unsigned char)c < 0x20)
        {
            if (j + 2 >= dst_sz)
                break;
            dst[j++] = ' ';
        }
        else
        {
            dst[j++] = c;
        }
    }
    dst[j] = 0;
}

/* ======================== TEST TASK ======================== */
static void test_wifi_event_handler(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (!s_test_eg)
        return;
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED)
        xEventGroupSetBits(s_test_eg, TEST_FAIL_BIT);
    else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP)
        xEventGroupSetBits(s_test_eg, TEST_OK_BIT);
}

static void test_mqtt_event_handler(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg;
    (void)base;
    (void)data;
    if (!s_test_eg)
        return;
    if ((esp_mqtt_event_id_t)id == MQTT_EVENT_CONNECTED)
    {
        xEventGroupSetBits(s_test_eg, TEST_MQTT_OK_BIT);
    }
    else if ((esp_mqtt_event_id_t)id == MQTT_EVENT_DISCONNECTED ||
             (esp_mqtt_event_id_t)id == MQTT_EVENT_ERROR)
    {
        xEventGroupSetBits(s_test_eg, TEST_MQTT_FAIL_BIT);
    }
}

static void test_task(void *arg)
{
    s_test_eg = xEventGroupCreate();

    esp_event_handler_instance_t h_wifi, h_ip;
    esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, test_wifi_event_handler, NULL, &h_wifi);
    esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, test_wifi_event_handler, NULL, &h_ip);

    /*
     * WiFi was already started in APSTA mode by web_config_start_ap().
     * Just configure + connect the STA side — no mode switching, no stop/start,
     * so the AP stays up and the browser's TCP link to 192.168.4.1 is unbroken.
     */
    wifi_config_t sta = {0};
    strncpy((char *)sta.sta.ssid, s_test_ssid, sizeof(sta.sta.ssid) - 1);
    strncpy((char *)sta.sta.password, s_test_pass, sizeof(sta.sta.password) - 1);
    esp_wifi_set_config(WIFI_IF_STA, &sta);
    esp_wifi_connect();

    /* Wait up to TEST_TIMEOUT_MS */
    EventBits_t bits = xEventGroupWaitBits(s_test_eg, TEST_OK_BIT | TEST_FAIL_BIT,
                                           true, false, pdMS_TO_TICKS(TEST_TIMEOUT_MS));

    if (bits & TEST_OK_BIT)
    {
        snprintf(s_test_msg, sizeof(s_test_msg), "WiFi OK on \"%s\". Testing MQTT...", s_test_ssid);

        esp_mqtt_client_config_t mqtt_cfg = {
            .broker = {
                .address = {
                    .uri = s_test_broker,
                },
            },
            .credentials = {.username = (s_test_mqtt_user[0] != 0) ? s_test_mqtt_user : NULL, .authentication = {.password = (s_test_mqtt_pass[0] != 0) ? s_test_mqtt_pass : NULL}}};
        if (is_secure_broker_uri(s_test_broker))
        {
            mqtt_cfg.broker.verification.certificate = MQTT_ROOT_CA_PEM;
        }

        esp_mqtt_client_handle_t mqtt = esp_mqtt_client_init(&mqtt_cfg);
        if (!mqtt)
        {
            s_test_status = TEST_FAIL;
            snprintf(s_test_msg, sizeof(s_test_msg), "WiFi OK but MQTT init failed");
        }
        else
        {
            esp_mqtt_client_register_event(mqtt, ESP_EVENT_ANY_ID, test_mqtt_event_handler, NULL);
            esp_mqtt_client_start(mqtt);

            EventBits_t mqtt_bits = xEventGroupWaitBits(
                s_test_eg,
                TEST_MQTT_OK_BIT | TEST_MQTT_FAIL_BIT,
                true,
                false,
                pdMS_TO_TICKS(TEST_MQTT_TIMEOUT_MS));

            if (mqtt_bits & TEST_MQTT_OK_BIT)
            {
                s_test_status = TEST_OK;
                snprintf(s_test_msg, sizeof(s_test_msg),
                         "WiFi OK, MQTT OK (%.*s, topic=%.*s)",
                         32, s_test_broker, 24, s_test_topic);
            }
            else
            {
                s_test_status = TEST_FAIL;
                snprintf(s_test_msg, sizeof(s_test_msg),
                         "WiFi OK, MQTT failed (%.*s)", 40, s_test_broker);
            }

            esp_mqtt_client_stop(mqtt);
            esp_mqtt_client_destroy(mqtt);
        }
    }
    else
    {
        s_test_status = TEST_FAIL;
        snprintf(s_test_msg, sizeof(s_test_msg), "WiFi failed on \"%s\"", s_test_ssid);
    }

    /* Just disconnect STA — keep APSTA mode running (AP still alive) */
    esp_wifi_disconnect();

    esp_event_handler_instance_unregister(WIFI_EVENT, ESP_EVENT_ANY_ID, h_wifi);
    esp_event_handler_instance_unregister(IP_EVENT, IP_EVENT_STA_GOT_IP, h_ip);

    vEventGroupDelete(s_test_eg);
    s_test_eg = NULL;
    vTaskDelete(NULL);
}

/* ======================== WEB HANDLERS ======================== */
static esp_err_t captive_send_redirect(httpd_req_t *req)
{
    ESP_LOGI(TAG, "Captive redirect: method=%d uri=%s", (int)req->method, req->uri);
    httpd_resp_set_status(req, "302 Found");
    httpd_resp_set_hdr(req, "Location", CAPTIVE_PORTAL_URL);
    httpd_resp_set_hdr(req, "Connection", "close");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store, no-cache, must-revalidate, max-age=0");
    httpd_resp_set_hdr(req, "Pragma", "no-cache");
    httpd_resp_send(req, NULL, 0);
    return ESP_OK;
}

static esp_err_t captive_send_landing_page(httpd_req_t *req)
{
    ESP_LOGI(TAG, "Captive landing: method=%d uri=%s", (int)req->method, req->uri);
    static const char *body =
        "<html><head>"
        "<meta http-equiv='refresh' content='0;url=http://192.168.4.1/'>"
        "</head><body><a href='http://192.168.4.1/'>Open setup page</a></body></html>";
    httpd_resp_set_type(req, "text/html");
    httpd_resp_set_hdr(req, "Connection", "close");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store, no-cache, must-revalidate, max-age=0");
    httpd_resp_sendstr(req, body);
    return ESP_OK;
}

static esp_err_t handle_captive_redirect(httpd_req_t *req)
{
    return captive_send_redirect(req);
}

/* Apple captive portal probes */
static esp_err_t handle_ios_probe(httpd_req_t *req)
{
    return captive_send_landing_page(req);
}

/* Android captive portal probes */
static esp_err_t handle_android_probe(httpd_req_t *req)
{
    return captive_send_redirect(req);
}

/* Windows captive portal probes */
static esp_err_t handle_win_probe(httpd_req_t *req)
{
    return captive_send_redirect(req);
}

static esp_err_t handle_get_root(httpd_req_t *req)
{
    ESP_LOGI(TAG, "Config UI open: method=%d uri=%s", (int)req->method, req->uri);
    httpd_resp_set_type(req, "text/html");
    httpd_resp_send(req, HTML_FORM, HTTPD_RESP_USE_STRLEN);
    return ESP_OK;
}

static esp_err_t handle_get_hub_mac(httpd_req_t *req)
{
    uint8_t mac[6];
    esp_read_mac(mac, ESP_MAC_WIFI_SOFTAP);
    char mac_str[32];
    snprintf(mac_str, sizeof(mac_str), "hub-%02x%02x%02x%02x%02x%02x",
             mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    char json[64];
    snprintf(json, sizeof(json), "{\"mac\":\"%s\"}", mac_str);
    httpd_resp_set_type(req, "application/json");
    httpd_resp_sendstr(req, json);
    return ESP_OK;
}

static esp_err_t handle_post_config(httpd_req_t *req)
{
    char buf[512] = {0};
    int recvd = httpd_req_recv(req, buf, sizeof(buf) - 1);
    if (recvd <= 0)
    {
        httpd_resp_send_500(req);
        return ESP_FAIL;
    }
    buf[recvd] = 0;

    parse_form_field(buf, "ssid", g_config.wifi_ssid, sizeof(g_config.wifi_ssid));
    parse_form_field(buf, "pass", g_config.wifi_pass, sizeof(g_config.wifi_pass));
    parse_form_field(buf, "mesh_name", g_config.mesh_name, sizeof(g_config.mesh_name));
    parse_form_field(buf, "mesh_pass", g_config.mesh_pass, sizeof(g_config.mesh_pass));
    parse_form_field(buf, "broker", g_config.mqtt_broker, sizeof(g_config.mqtt_broker));
    parse_form_field(buf, "topic", g_config.mqtt_topic, sizeof(g_config.mqtt_topic));
    parse_form_field(buf, "muser", g_config.mqtt_user, sizeof(g_config.mqtt_user));
    parse_form_field(buf, "mpass", g_config.mqtt_pass, sizeof(g_config.mqtt_pass));
    g_config.configured = true;

    ESP_LOGI(TAG, "Config -> SSID:%s BROKER:%s TOPIC:%s",
             g_config.wifi_ssid, g_config.mqtt_broker, g_config.mqtt_topic);

    if (app_config_save_nvs(&g_config) != ESP_OK)
        ESP_LOGW(TAG, "Failed to save config to NVS");

    const char *ok = "<html><body><h2>Config saved! Rebooting into run mode...</h2></body></html>";
    httpd_resp_set_type(req, "text/html");
    httpd_resp_send(req, ok, HTTPD_RESP_USE_STRLEN);

    xEventGroupSetBits(s_event_group, CONFIG_DONE_BIT);
    return ESP_OK;
}

static esp_err_t handle_post_test(httpd_req_t *req)
{
    char buf[512] = {0};
    int recvd = httpd_req_recv(req, buf, sizeof(buf) - 1);
    if (recvd <= 0)
    {
        httpd_resp_send_500(req);
        return ESP_FAIL;
    }
    buf[recvd] = 0;

    parse_form_field(buf, "ssid", s_test_ssid, sizeof(s_test_ssid));
    parse_form_field(buf, "pass", s_test_pass, sizeof(s_test_pass));
    parse_form_field(buf, "broker", s_test_broker, sizeof(s_test_broker));
    parse_form_field(buf, "topic", s_test_topic, sizeof(s_test_topic));
    parse_form_field(buf, "muser", s_test_mqtt_user, sizeof(s_test_mqtt_user));
    parse_form_field(buf, "mpass", s_test_mqtt_pass, sizeof(s_test_mqtt_pass));

    s_test_status = TEST_RUNNING;
    snprintf(s_test_msg, sizeof(s_test_msg), "Testing WiFi + MQTT...");

    xTaskCreate(test_task, "wifi_mqtt_test", 6144, NULL, 4, NULL);

    httpd_resp_set_type(req, "application/json");
    httpd_resp_sendstr(req, "{\"status\":\"testing\"}");
    return ESP_OK;
}

static esp_err_t handle_get_test_result(httpd_req_t *req)
{
    char escaped_msg[256];
    char json[320];
    const char *status = (s_test_status == TEST_OK) ? "ok" : (s_test_status == TEST_FAIL)  ? "fail"
                                                         : (s_test_status == TEST_RUNNING) ? "testing"
                                                                                           : "idle";
    json_escape(escaped_msg, sizeof(escaped_msg), s_test_msg);
    snprintf(json, sizeof(json), "{\"status\":\"%s\",\"msg\":\"%s\"}", status, escaped_msg);
    httpd_resp_set_type(req, "application/json");
    httpd_resp_sendstr(req, json);
    return ESP_OK;
}

static void register_route(httpd_handle_t server, const httpd_uri_t *uri)
{
    esp_err_t err = httpd_register_uri_handler(server, uri);
    if (err != ESP_OK)
    {
        ESP_LOGW(TAG, "Route register failed: %s %s (err=0x%x)",
                 (uri->method == HTTP_GET) ? "GET" : (uri->method == HTTP_POST) ? "POST"
                                                                                : "OTHER",
                 uri->uri, (unsigned)err);
    }
}

static void register_captive_portal_routes(httpd_handle_t server)
{
    static const httpd_uri_t routes[] = {
        {.uri = "/", .method = HTTP_GET, .handler = handle_get_root},
        {.uri = "/api/hub_mac", .method = HTTP_GET, .handler = handle_get_hub_mac},
        {.uri = "/", .method = HTTP_HEAD, .handler = handle_captive_redirect},
        {.uri = "/config", .method = HTTP_POST, .handler = handle_post_config},
        {.uri = "/test", .method = HTTP_POST, .handler = handle_post_test},
        {.uri = "/test/result", .method = HTTP_GET, .handler = handle_get_test_result},
        /* Apple probes */
        {.uri = "/hotspot-detect.html", .method = HTTP_GET, .handler = handle_ios_probe},
        {.uri = "/hotspot-detect.html", .method = HTTP_HEAD, .handler = handle_ios_probe},
        {.uri = "/library/test/success.html", .method = HTTP_GET, .handler = handle_ios_probe},
        {.uri = "/success.txt", .method = HTTP_GET, .handler = handle_ios_probe},
        /* Android probes */
        {.uri = "/generate_204", .method = HTTP_GET, .handler = handle_android_probe},
        {.uri = "/generate_204", .method = HTTP_HEAD, .handler = handle_android_probe},
        {.uri = "/gen_204", .method = HTTP_GET, .handler = handle_android_probe},
        {.uri = "/gen_204", .method = HTTP_HEAD, .handler = handle_android_probe},
        /* Windows probes */
        {.uri = "/ncsi.txt", .method = HTTP_GET, .handler = handle_win_probe},
        {.uri = "/ncsi.txt", .method = HTTP_HEAD, .handler = handle_win_probe},
        {.uri = "/connecttest.txt", .method = HTTP_GET, .handler = handle_win_probe},
        {.uri = "/redirect", .method = HTTP_GET, .handler = handle_win_probe},
        /* Fallback */
        {.uri = "/*", .method = HTTP_GET, .handler = handle_captive_redirect},
        {.uri = "/*", .method = HTTP_HEAD, .handler = handle_captive_redirect},
        {.uri = "/*", .method = HTTP_POST, .handler = handle_captive_redirect},
    };

    for (int i = 0; i < (int)(sizeof(routes) / sizeof(routes[0])); i++)
    {
        register_route(server, &routes[i]);
    }
}

/* ======================== PUBLIC API ======================== */
void web_config_start_ap(void)
{
    /* Build AP SSID: hub-MAC (e.g. hub-AABBCCDDEEFF) */
    uint8_t mac[6];
    ESP_ERROR_CHECK(esp_read_mac(mac, ESP_MAC_WIFI_SOFTAP));
    memset(&s_ap_cfg, 0, sizeof(s_ap_cfg));
    snprintf((char *)s_ap_cfg.ap.ssid, sizeof(s_ap_cfg.ap.ssid),
             "hub-%02x%02x%02x%02x%02x%02x",
             mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    s_ap_cfg.ap.ssid_len = strlen((char *)s_ap_cfg.ap.ssid);
    strncpy((char *)s_ap_cfg.ap.password, "12345678", sizeof(s_ap_cfg.ap.password) - 1);
    s_ap_cfg.ap.max_connection = 4;
    s_ap_cfg.ap.authmode = WIFI_AUTH_WPA2_PSK;

    esp_netif_create_default_wifi_ap();
    esp_netif_create_default_wifi_sta();
    wifi_init_config_t wifi_cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&wifi_cfg));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_APSTA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &s_ap_cfg));
    ESP_ERROR_CHECK(esp_wifi_start());
    ESP_LOGI(TAG, "AP started (APSTA mode): %s / 12345678", (char *)s_ap_cfg.ap.ssid);

    httpd_config_t http_cfg = HTTPD_DEFAULT_CONFIG();
    http_cfg.uri_match_fn = httpd_uri_match_wildcard;
    http_cfg.max_uri_handlers = 20;
    http_cfg.max_open_sockets = 7;
    http_cfg.backlog_conn = 5;
    http_cfg.lru_purge_enable = true;
    http_cfg.recv_wait_timeout = 5;
    http_cfg.send_wait_timeout = 5;
    ESP_ERROR_CHECK(httpd_start(&s_server, &http_cfg));

    register_captive_portal_routes(s_server);

    /* Start DNS server — redirects all domain lookups to 192.168.4.1 */
    xTaskCreate(dns_server_task, "dns_cp", 3072, NULL, 5, &s_dns_task);

    ESP_LOGI(TAG, "Web config at http://192.168.4.1/ (captive portal active)");
}

void web_config_stop_ap(void)
{
    if (s_dns_task)
    {
        vTaskDelete(s_dns_task);
        s_dns_task = NULL;
    }
    if (s_server)
    {
        httpd_stop(s_server);
        s_server = NULL;
    }
    esp_wifi_stop();
    esp_wifi_deinit();
    ESP_LOGI(TAG, "AP + web server + DNS stopped");
}
