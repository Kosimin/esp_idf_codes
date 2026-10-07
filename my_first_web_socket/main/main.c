#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_system.h"
#include "esp_wifi.h"
#include "esp_mac.h"
#include "esp_event.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "esp_netif.h"
#include "lwip/err.h"
#include "lwip/sys.h"
#include <esp_http_server.h>

#define username "green lantern"
#define wifi_password "Mogo_doesn't_socialize"


static volatile int ws_client_fd = -1;
static httpd_handle_t ws_server = NULL;
 
// ---- HTML page served at "/" ----
// Connects to the WebSocket and displays whatever text arrives.
static const char *html_page =
    "<!DOCTYPE html><html><head><meta name='viewport' content='width=device-width, initial-scale=1'></head>"
    "<body style='font-family:sans-serif;text-align:center;margin-top:50px;'>"
    "<h1>Counter: <span id='val' style='color:blue;'>-</span></h1>"
    "<p id='status' style='font-weight:bold;color:orange;'>Opening WebSocket...</p>"
    "<script>"
    "const statusEl = document.getElementById('status');"
    "const valEl = document.getElementById('val');"
    "const ws = new WebSocket('ws://' + window.location.host + '/ws');"
    "ws.onopen = () => { "
    "  statusEl.innerText = 'Connected!'; "
    "  statusEl.style.color = 'green'; "
    "  ws.send('start'); " // <--- Forces ws_handler to wake up and grab the FD!
    "};"
    "ws.onclose = (e) => { statusEl.innerText = 'Disconnected (code ' + e.code + ')'; statusEl.style.color = 'red'; };"
    "ws.onerror = () => { statusEl.innerText = 'WebSocket Error!'; statusEl.style.color = 'red'; };"
    "ws.onmessage = (e) => { valEl.innerText = e.data; };"
    "</script>"
    "</body></html>";


esp_err_t root(httpd_req_t *req)
{
    httpd_resp_set_type(req,"text/html");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store, no-cache, must-revalidate, max-age=0");
    httpd_resp_send(req, html_page, HTTPD_RESP_USE_STRLEN);
    return ESP_OK;
}


esp_err_t ws_handler(httpd_req_t *req)
{
    // Always capture the server handle and client FD on ANY valid WebSocket event
    ws_server = req->handle;
    ws_client_fd = httpd_req_to_sockfd(req);

    if (req->method == HTTP_GET) {
        ESP_LOGI("WS", "Handshake done, client connected on fd=%d", ws_client_fd);
        return ESP_OK;
    }

    httpd_ws_frame_t ws_pkt = {0};
    ws_pkt.type = HTTPD_WS_TYPE_TEXT;

    esp_err_t ret = httpd_ws_recv_frame(req, &ws_pkt, 0);
    if (ret != ESP_OK) {
        ws_client_fd = -1;
        return ret;
    }

    if (ws_pkt.len > 0) {
        uint8_t *buf = calloc(1, ws_pkt.len + 1);
        if (!buf) return ESP_ERR_NO_MEM;
        ws_pkt.payload = buf;
        ret = httpd_ws_recv_frame(req, &ws_pkt, ws_pkt.len);
        if (ret == ESP_OK) {
            ESP_LOGI("WS", "Received trigger from browser: %s (fd=%d)", (char *)buf, ws_client_fd);
        }
        free(buf);
        if (ret != ESP_OK) {
            ws_client_fd = -1;
            return ret;
        }
    }

    if (ws_pkt.type == HTTPD_WS_TYPE_CLOSE) {
        ESP_LOGI("WS", "Client closed connection");
        ws_client_fd = -1;
    }

    return ESP_OK;
}


void webserver(void)
{
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    httpd_handle_t server = NULL;

    if (httpd_start(&server, &config) == ESP_OK)
    {
        httpd_uri_t uri1 = {
            .uri = "/",
            .method = HTTP_GET,
            .handler = root,
        };
        httpd_uri_t uri2 = {
        .uri = "/ws",
        .method = HTTP_GET,
        .handler = ws_handler,
        .is_websocket = true,
};
        httpd_register_uri_handler(server, &uri1);
        httpd_register_uri_handler(server, &uri2);
        return;
    }
    printf("no webpage available\n");
    return;
}


void counter(void *parameter)
{
    int count = 0;
    char msg[16];
    while(1)
    {
        if (ws_client_fd >=0)
        {
            snprintf(msg,sizeof(msg),"%d",count++);
            ESP_LOGI("WS", "Sending: %s to fd=%d", msg, ws_client_fd);
            httpd_ws_frame_t ws_packet;
            memset(&ws_packet, 0, sizeof(ws_packet));
            ws_packet.payload = (uint8_t *)msg;
            ws_packet.len = strlen(msg);
            ws_packet.type = HTTPD_WS_TYPE_TEXT;
            ws_packet.final = true;

            esp_err_t err = httpd_ws_send_frame_async(ws_server,ws_client_fd,&ws_packet);
            if (err != ESP_OK)
            {
                ESP_LOGW("WS", "Send failed");
                ws_client_fd = -1;
            }
        }
        vTaskDelay(pdMS_TO_TICKS(500));
    }
}


void event_handler(void* arg,esp_event_base_t event_base,int32_t event_id,void* event_data)
{
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_AP_START)
    {
        webserver();

        xTaskCreate(counter,"counter",4096,NULL,5,NULL);
    }

    else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_AP_STACONNECTED)
    {
        wifi_event_ap_staconnected_t *event =
            (wifi_event_ap_staconnected_t *)event_data;

        ESP_LOGI("WIFI","MAC address of connected device is "MACSTR,MAC2STR(event->mac));
    }

    else if (event_base == WIFI_EVENT &&event_id == WIFI_EVENT_AP_STADISCONNECTED)
    {
        wifi_event_ap_stadisconnected_t *event = (wifi_event_ap_stadisconnected_t *)event_data;

        ESP_LOGI("WIFI","MAC address of the device disconnected is "MACSTR,MAC2STR(event->mac));
    }
}

void wifi_init_ap(void)
{
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());

    esp_netif_create_default_wifi_ap();

    wifi_init_config_t wifi_config = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&wifi_config));

    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &event_handler, NULL, NULL));

    wifi_config_t set_wifi = {
        .ap = {
            .ssid = username,
            .ssid_len = strlen(username),
            .channel = 1,
            .password = wifi_password,
            .max_connection = 3,
            .authmode = WIFI_AUTH_WPA_WPA2_PSK
        }
    };
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &set_wifi)); 
    ESP_ERROR_CHECK(esp_wifi_start());

    

}


void app_main(void)
{
    esp_err_t nvs = nvs_flash_init();
    if (nvs != ESP_OK)
    {
        ESP_LOGE("NVS", "NVS is not initialized: %s", esp_err_to_name(nvs));
        return;
    }
    
    printf("nvs is initilized wifi is starting \n");
    wifi_init_ap();
}