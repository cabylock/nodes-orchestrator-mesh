#include <string.h>
#include <stdlib.h>
#include <errno.h>
#include "esp_wifi.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_http_server.h"
#include "esp_mac.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "lwip/sockets.h"
#include "node_config.h"
#include "web_provision.h"

static const char *TAG = "WEB_PROV";
static const char *CAPTIVE_PORTAL_URL = "http://192.168.4.1/";

static httpd_handle_t s_server = NULL;
static TaskHandle_t s_dns_task = NULL;

/* AP config — built at runtime with nod-MAC format */
static wifi_config_t s_ap_cfg;

/* ======================== DNS CAPTIVE PORTAL ========================
 * Redirects all DNS queries to 192.168.4.1 so captive portal detector
 * opens the browser to the config page.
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

        resp[0] = buf[0];
        resp[1] = buf[1];
        resp[2] = 0x81;
        resp[3] = 0x80;
        resp[4] = 0;
        resp[5] = 1;
        resp[6] = 0;
        resp[7] = 1;
        resp[8] = 0;
        resp[9] = 0;
        resp[10] = 0;
        resp[11] = 0;

        int qi = 12;
        while (qi < len && buf[qi] != 0)
            qi += buf[qi] + 1;
        qi += 5;
        if (qi > len)
            continue;
        memcpy(resp + 12, buf + 12, qi - 12);

        int ai = qi;
        resp[ai++] = 0xC0;
        resp[ai++] = 0x0C;
        resp[ai++] = 0x00;
        resp[ai++] = 0x01;
        resp[ai++] = 0x00;
        resp[ai++] = 0x01;
        resp[ai++] = 0x00;
        resp[ai++] = 0x00;
        resp[ai++] = 0x00;
        resp[ai++] = 0x3C;
        resp[ai++] = 0x00;
        resp[ai++] = 0x04;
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
static char s_test_msg[256] = "Idle";
static char s_test_mesh_name[32] = {0};
static char s_test_mesh_pass[64] = {0};
static EventGroupHandle_t s_test_eg = NULL;
#define TEST_OK_BIT BIT0
#define TEST_FAIL_BIT BIT1

/* ======================== HTML FORM ======================== */
static const char *HTML_FORM =
    "<!DOCTYPE html><html><head>"
    "<meta charset='utf-8'><meta name='viewport' content='width=device-width,initial-scale=1'>"
    "<title>ESP Node Setup</title>"
    "<style>"
    "body{font-family:sans-serif;max-width:420px;margin:40px auto;padding:0 20px}"
    "input[type=text],input[type=password]{width:100%;padding:8px;margin:4px 0 12px;box-sizing:border-box}"
    ".btn{padding:12px;border:none;cursor:pointer;font-size:14px;margin-top:6px;width:48%}"
    ".btn-save{background:#2196F3;color:#fff;float:right}"
    ".btn-test{background:#4CAF50;color:#fff}"
    ".hint{font-size:12px;color:#666;margin-top:-8px;margin-bottom:8px}"
    "#tr{padding:10px;margin-top:10px;border-radius:4px;display:none;clear:both}"
    "</style></head><body>"
    "<h2>ESP Node Config</h2>"
    "<form id='f'>"
    "Node Name:<input type='text' name='node_name' maxlength='31' value='node1' required>"
    "Mesh Name:<input type='text' name='mesh_name' maxlength='31' placeholder='my-mesh' required>"
    "<p class='hint'>Must match the Mesh Name configured on the hub</p>"
    "Mesh Password:<input type='password' name='mesh_pass' maxlength='63' placeholder='min 8 chars' required>"
    "<div style='display:flex;gap:4%'>"
    "<button type='button' class='btn btn-test' onclick='doTest()'>&#9654; Test</button>"
    "<button type='button' class='btn btn-save' onclick='doSave()'>&#10003; Save &amp; Start</button>"
    "</div>"
    "<div id='tr'></div>"
    "</form>"
    "<script>"
    "function formBody(){"
    "  return new URLSearchParams(new FormData(document.getElementById('f'))).toString();"
    "}"
    "function doTest(){"
    "  var tr=document.getElementById('tr');"
    "  tr.style.display='block';tr.style.background='#fff3cd';tr.innerText='Scanning for hub...';"
    "  fetch('/test',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:formBody()})"
    "  .then(function(){setTimeout(poll,1500);})"
    "  .catch(function(){setTimeout(poll,2000);});"
    "}"
    "function poll(){"
    "  fetch('/test/result').then(function(r){return r.json();}).then(function(d){"
    "    var tr=document.getElementById('tr');"
    "    tr.innerText=d.msg;"
    "    if(d.status==='ok'){tr.style.background='#d4edda';}"
    "    else if(d.status==='fail'){tr.style.background='#f8d7da';}"
    "    else{tr.style.background='#fff3cd';setTimeout(poll,2000);}"
    "  }).catch(function(){setTimeout(poll,2000);});"
    "}"
    "function doSave(){"
    "  fetch('/save',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:formBody()})"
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

/* ======================== REAL HUB CONNECTIVITY TEST ========================
 * 1. Scan WiFi for "<mesh_name>" (hub sets this as its mesh AP SSID)
 * 2. Connect node STA to it using mesh_pass
 * 3. TCP GET gateway:80/ping — hub returns JSON with mesh_name
 * 4. Verify mesh_name matches → test PASS
 * =========================================================================== */

static void test_wifi_event_handler(void *arg, esp_event_base_t base,
                                    int32_t id, void *data)
{
    if (!s_test_eg)
        return;
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED)
        xEventGroupSetBits(s_test_eg, TEST_FAIL_BIT);
    else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP)
        xEventGroupSetBits(s_test_eg, TEST_OK_BIT);
}

static void test_task(void *arg)
{
    char expected_ssid[32];
    int ssid_len = snprintf(expected_ssid, sizeof(expected_ssid),
                            "mesh-%.26s", s_test_mesh_name);
    snprintf(s_test_msg, sizeof(s_test_msg), "Scanning for \"%s\"...", expected_ssid);

    /* Step 1: scan for hub's mesh AP */
    wifi_scan_config_t scan_cfg = {
        .ssid = (uint8_t *)expected_ssid,
        .channel = 0,
        .show_hidden = false,
        .scan_type = WIFI_SCAN_TYPE_ACTIVE,
        .scan_time.active.min = 100,
        .scan_time.active.max = 500,
    };
    esp_wifi_scan_start(&scan_cfg, true);

    uint16_t ap_count = 0;
    esp_wifi_scan_get_ap_num(&ap_count);
    if (ap_count == 0)
    {
        uint16_t zero = 0;
        esp_wifi_scan_get_ap_records(&zero, NULL);
        snprintf(s_test_msg, sizeof(s_test_msg),
                 "Hub \"%s\" not found — is the hub powered on and in run mode?",
                 expected_ssid);
        s_test_status = TEST_FAIL;
        vTaskDelete(NULL);
        return;
    }
    wifi_ap_record_t ap_rec;
    uint16_t one = 1;
    esp_wifi_scan_get_ap_records(&one, &ap_rec);
    snprintf(s_test_msg, sizeof(s_test_msg),
             "Hub found (RSSI %d dB). Connecting with mesh password...", ap_rec.rssi);

    /* Step 2: connect STA to hub's mesh AP */
    s_test_eg = xEventGroupCreate();
    esp_event_handler_instance_t h_wifi, h_ip;
    esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID,
                                        test_wifi_event_handler, NULL, &h_wifi);
    esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP,
                                        test_wifi_event_handler, NULL, &h_ip);

    wifi_config_t sta_cfg = {0};
    strncpy((char *)sta_cfg.sta.ssid, expected_ssid, sizeof(sta_cfg.sta.ssid) - 1);
    strncpy((char *)sta_cfg.sta.password, s_test_mesh_pass, sizeof(sta_cfg.sta.password) - 1);
    esp_wifi_set_config(WIFI_IF_STA, &sta_cfg);
    esp_wifi_connect();

    EventBits_t bits = xEventGroupWaitBits(s_test_eg, TEST_OK_BIT | TEST_FAIL_BIT,
                                           true, false, pdMS_TO_TICKS(8000));
    if (!(bits & TEST_OK_BIT))
    {
        snprintf(s_test_msg, sizeof(s_test_msg),
                 "Could not connect to \"%s\" — wrong Mesh Password?", expected_ssid);
        s_test_status = TEST_FAIL;
        goto cleanup;
    }

    /* Step 3: TCP GET gateway:80/ping */
    {
        esp_netif_t *sta_if = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
        esp_netif_ip_info_t ip_info = {0};
        esp_netif_get_ip_info(sta_if, &ip_info);
        snprintf(s_test_msg, sizeof(s_test_msg),
                 "Connected! Querying hub at " IPSTR "...", IP2STR(&ip_info.gw));

        struct sockaddr_in srv = {
            .sin_family = AF_INET,
            .sin_port = htons(80),
            .sin_addr.s_addr = ip_info.gw.addr,
        };
        int sock = socket(AF_INET, SOCK_STREAM, 0);
        struct timeval tv = {.tv_sec = 5, .tv_usec = 0};
        setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
        setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));

        if (connect(sock, (struct sockaddr *)&srv, sizeof(srv)) != 0)
        {
            close(sock);
            snprintf(s_test_msg, sizeof(s_test_msg),
                     "Connected to hub AP but no HTTP server at " IPSTR ":80",
                     IP2STR(&ip_info.gw));
            s_test_status = TEST_FAIL;
            goto cleanup;
        }
        const char *http_req = "GET /ping HTTP/1.0\r\nHost: hub\r\n\r\n";
        send(sock, http_req, strlen(http_req), 0);

        char resp_buf[512] = {0};
        int rlen = recv(sock, resp_buf, sizeof(resp_buf) - 1, 0);
        close(sock);

        if (rlen <= 0)
        {
            snprintf(s_test_msg, sizeof(s_test_msg),
                     "Hub connected but /ping returned no data");
            s_test_status = TEST_FAIL;
            goto cleanup;
        }
        /* Skip HTTP headers to get JSON body */
        const char *body = strstr(resp_buf, "\r\n\r\n");
        body = body ? body + 4 : resp_buf;

        if (strstr(body, s_test_mesh_name))
        {
            snprintf(s_test_msg, sizeof(s_test_msg),
                     "Hub confirmed! Mesh name matches. %s", body);
            s_test_status = TEST_OK;
        }
        else
        {
            snprintf(s_test_msg, sizeof(s_test_msg),
                     "Hub responded but mesh_name mismatch: %s", body);
            s_test_status = TEST_FAIL;
        }
    }

cleanup:
    esp_wifi_disconnect();
    esp_event_handler_instance_unregister(WIFI_EVENT, ESP_EVENT_ANY_ID, h_wifi);
    esp_event_handler_instance_unregister(IP_EVENT, IP_EVENT_STA_GOT_IP, h_ip);
    if (s_test_eg)
    {
        vEventGroupDelete(s_test_eg);
        s_test_eg = NULL;
    }
    vTaskDelete(NULL);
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

    if (s_test_status == TEST_RUNNING)
    {
        httpd_resp_set_type(req, "application/json");
        httpd_resp_sendstr(req, "{\"status\":\"running\",\"msg\":\"Already running\"}");
        return ESP_OK;
    }
    parse_form_field(buf, "mesh_name", s_test_mesh_name, sizeof(s_test_mesh_name));
    parse_form_field(buf, "mesh_pass", s_test_mesh_pass, sizeof(s_test_mesh_pass));
    if (s_test_mesh_name[0] == '\0')
    {
        httpd_resp_set_type(req, "application/json");
        httpd_resp_sendstr(req, "{\"status\":\"fail\",\"msg\":\"Mesh name is required\"}");
        return ESP_OK;
    }
    s_test_status = TEST_RUNNING;
    snprintf(s_test_msg, sizeof(s_test_msg), "Starting...");
    xTaskCreate(test_task, "mesh_test", 6144, NULL, 4, NULL);
    httpd_resp_set_type(req, "application/json");
    httpd_resp_sendstr(req, "{\"status\":\"running\",\"msg\":\"Starting...\"}");
    return ESP_OK;
}

static esp_err_t handle_get_test_result(httpd_req_t *req)
{
    char json[512];
    const char *status = s_test_status == TEST_OK ? "ok" : s_test_status == TEST_FAIL  ? "fail"
                                                       : s_test_status == TEST_RUNNING ? "running"
                                                                                       : "idle";
    int i = 0;
    i += snprintf(json + i, sizeof(json) - i, "{\"status\":\"%s\",\"msg\":\"", status);
    for (const char *p = s_test_msg; *p && i + 4 < (int)sizeof(json); p++)
    {
        if (*p == '"' || *p == '\\')
            json[i++] = '\\';
        if ((unsigned char)*p >= 0x20)
            json[i++] = *p;
    }
    i += snprintf(json + i, sizeof(json) - i, "\"}");
    httpd_resp_set_type(req, "application/json");
    httpd_resp_sendstr(req, json);
    return ESP_OK;
}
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

static esp_err_t handle_ios_probe(httpd_req_t *req)
{
    return captive_send_landing_page(req);
}

static esp_err_t handle_android_probe(httpd_req_t *req)
{
    return captive_send_redirect(req);
}

static esp_err_t handle_win_probe(httpd_req_t *req)
{
    return captive_send_redirect(req);
}

/* ======================== WEB HANDLERS ======================== */
static esp_err_t handle_get_root(httpd_req_t *req)
{
    ESP_LOGI(TAG, "Config UI open: method=%d uri=%s", (int)req->method, req->uri);
    httpd_resp_set_type(req, "text/html");
    httpd_resp_send(req, HTML_FORM, HTTPD_RESP_USE_STRLEN);
    return ESP_OK;
}

static esp_err_t handle_post_save(httpd_req_t *req)
{
    char buf[512] = {0};
    int recvd = httpd_req_recv(req, buf, sizeof(buf) - 1);
    if (recvd <= 0)
    {
        httpd_resp_send_500(req);
        return ESP_FAIL;
    }
    buf[recvd] = 0;

    node_config_t cfg = {0};
    strncpy(cfg.node_name, "node1", sizeof(cfg.node_name));

    parse_form_field(buf, "node_name", cfg.node_name, sizeof(cfg.node_name));
    parse_form_field(buf, "mesh_name", cfg.mesh_name, sizeof(cfg.mesh_name));
    parse_form_field(buf, "mesh_pass", cfg.mesh_pass, sizeof(cfg.mesh_pass));

    ESP_LOGI(TAG, "Saving config: node_name=%s mesh_name=%s",
             cfg.node_name, cfg.mesh_name);

    if (node_config_save_nvs(&cfg) != ESP_OK)
        ESP_LOGW(TAG, "Failed to save config to NVS");

    const char *ok =
        "<html><body><h2>Config saved! Rebooting...</h2></body></html>";
    httpd_resp_set_type(req, "text/html");
    httpd_resp_send(req, ok, HTTPD_RESP_USE_STRLEN);

    xEventGroupSetBits(s_event_group, CONFIG_DONE_BIT);
    return ESP_OK;
}

/* Synchronous mesh credential check — no WiFi disruption */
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

    char mesh_name[32] = {0};
    char mesh_pass[64] = {0};
    parse_form_field(buf, "mesh_name", mesh_name, sizeof(mesh_name));
    parse_form_field(buf, "mesh_pass", mesh_pass, sizeof(mesh_pass));

    if (mesh_name[0] == '\0')
    {
        httpd_resp_set_type(req, "application/json");
        httpd_resp_sendstr(req, "{\"status\":\"fail\",\"msg\":\"Mesh name cannot be empty\"}");
        return ESP_OK;
    }
    if (strlen(mesh_pass) < 8)
    {
        httpd_resp_set_type(req, "application/json");
        httpd_resp_sendstr(req, "{\"status\":\"fail\",\"msg\":\"Mesh password too short (min 8 chars)\"}");
        return ESP_OK;
    }

    /* Derive mesh ID via FNV-1a — must match hub */
    uint32_t h = 2166136261u;
    for (const char *p = mesh_name; *p; p++)
        h = (h ^ (uint8_t)*p) * 16777619u;
    uint8_t id[6];
    id[0] = (h >> 24) & 0xFF;
    id[1] = (h >> 16) & 0xFF;
    id[2] = (h >> 8) & 0xFF;
    id[3] = h & 0xFF;
    id[4] = ((h >> 13) ^ (h >> 5)) & 0xFF;
    id[5] = ((h >> 21) ^ (h >> 3)) & 0xFF;

    char json[256];
    snprintf(json, sizeof(json),
             "{\"status\":\"ok\",\"msg\":\"Credentials look valid. Mesh ID derived from name: %02x:%02x:%02x:%02x:%02x:%02x. "
             "Note: actual mesh join is only tested after Save & Start.\"}",
             id[0], id[1], id[2], id[3], id[4], id[5]);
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
        {.uri = "/", .method = HTTP_HEAD, .handler = handle_captive_redirect},
        {.uri = "/save", .method = HTTP_POST, .handler = handle_post_save},
        {.uri = "/test", .method = HTTP_POST, .handler = handle_post_test},
        {.uri = "/test/result", .method = HTTP_GET, .handler = handle_get_test_result},
        {.uri = "/hotspot-detect.html", .method = HTTP_GET, .handler = handle_ios_probe},
        {.uri = "/hotspot-detect.html", .method = HTTP_HEAD, .handler = handle_ios_probe},
        {.uri = "/library/test/success.html", .method = HTTP_GET, .handler = handle_ios_probe},
        {.uri = "/success.txt", .method = HTTP_GET, .handler = handle_ios_probe},
        {.uri = "/generate_204", .method = HTTP_GET, .handler = handle_android_probe},
        {.uri = "/generate_204", .method = HTTP_HEAD, .handler = handle_android_probe},
        {.uri = "/gen_204", .method = HTTP_GET, .handler = handle_android_probe},
        {.uri = "/gen_204", .method = HTTP_HEAD, .handler = handle_android_probe},
        {.uri = "/ncsi.txt", .method = HTTP_GET, .handler = handle_win_probe},
        {.uri = "/ncsi.txt", .method = HTTP_HEAD, .handler = handle_win_probe},
        {.uri = "/connecttest.txt", .method = HTTP_GET, .handler = handle_win_probe},
        {.uri = "/redirect", .method = HTTP_GET, .handler = handle_win_probe},
        {.uri = "/*", .method = HTTP_GET, .handler = handle_captive_redirect},
        {.uri = "/*", .method = HTTP_HEAD, .handler = handle_captive_redirect},
        {.uri = "/*", .method = HTTP_POST, .handler = handle_captive_redirect},
    };
    for (int i = 0; i < (int)(sizeof(routes) / sizeof(routes[0])); i++)
        register_route(server, &routes[i]);
}

/* ======================== PUBLIC API ======================== */
void web_provision_start(void)
{
    /* Build AP SSID: node-MAC (e.g. node-AABBCCDDEEFF) */
    uint8_t mac[6];
    ESP_ERROR_CHECK(esp_read_mac(mac, ESP_MAC_WIFI_SOFTAP));
    memset(&s_ap_cfg, 0, sizeof(s_ap_cfg));
    snprintf((char *)s_ap_cfg.ap.ssid, sizeof(s_ap_cfg.ap.ssid),
             "node-%02x%02x%02x%02x%02x%02x",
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
    ESP_LOGI(TAG, "AP started (APSTA): %s / 12345678", (char *)s_ap_cfg.ap.ssid);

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

    xTaskCreate(dns_server_task, "dns_cp", 3072, NULL, 5, &s_dns_task);

    ESP_LOGI(TAG, "Provision UI at http://192.168.4.1/ (captive portal active)");
}

void web_provision_stop(void)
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
