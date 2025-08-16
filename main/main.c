#include <stdio.h>
#include <string.h>
#include <math.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "esp_system.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "driver/gpio.h"
#include "esp_timer.h"
#include "rom/ets_sys.h"
#include "lwip/err.h"
#include "lwip/sys.h"
#include "mqtt_client.h"
#include "cJSON.h"

#define WIFI_SSID CONFIG_WIFI_SSID
#define WIFI_PASSWORD CONFIG_WIFI_PASSWORD
#define MQTT_BROKER_URL CONFIG_MQTT_BROKER_URL

#define MQTT_TOPIC_ALERTAS "/sensor/esp/alerta"
#define MQTT_TOPIC_DISTANCIA "/sensor/esp/distancia"
#define MQTT_TOPIC_CONFIG_DISTANCIA "/sensor/esp/config/distancia_max"
#define MQTT_TOPIC_CONFIG_TEMPO "/sensor/esp/config/tempo_seg"

#define ECHO_PINO 34
#define TRIGGER_PINO 32
#define LED_ALERTA 2

#define TOLERANCIA_CM 3.5f

static const char *TAG = "ESP";
static esp_mqtt_client_handle_t client;
static float distancia_max_interesse_cm = 45.0f;
static int tempo_parado_segundos = 30;

void pulsarTrigger(void)
{
    gpio_set_level(TRIGGER_PINO, 0);
    ets_delay_us(2);
    gpio_set_level(TRIGGER_PINO, 1);
    ets_delay_us(10);
    gpio_set_level(TRIGGER_PINO, 0);
}

float calcularDistancia(void)
{
    pulsarTrigger();
    int64_t t0 = esp_timer_get_time();
    while (gpio_get_level(ECHO_PINO) == 0)
    {
        if ((esp_timer_get_time() - t0) > 25000)
            return -1.0f;
    }
    int64_t inicio = esp_timer_get_time();
    while (gpio_get_level(ECHO_PINO) == 1)
    {
        if ((esp_timer_get_time() - inicio) > 25000)
            return -1.0f;
    }
    int64_t fim = esp_timer_get_time();
    return (float)(fim - inicio) * 0.0343f / 2.0f;
}

static void mqtt_event_handler(void *handler_args, esp_event_base_t base, int32_t event_id, void *event_data)
{
    esp_mqtt_event_handle_t event = event_data;
    switch ((esp_mqtt_event_id_t)event_id)
    {
    case MQTT_EVENT_CONNECTED:
        ESP_LOGI(TAG, "Conectado ao broker MQTT");
        esp_mqtt_client_subscribe(client, MQTT_TOPIC_CONFIG_DISTANCIA, 0);
        esp_mqtt_client_subscribe(client, MQTT_TOPIC_CONFIG_TEMPO, 0);
        break;
    case MQTT_EVENT_DISCONNECTED:
        ESP_LOGW(TAG, "Desconectado do broker MQTT");
        break;
    case MQTT_EVENT_DATA:
        ESP_LOGI(TAG, "MQTT_EVENT_DATA recebido");
        if (strncmp(event->topic, MQTT_TOPIC_CONFIG_DISTANCIA, event->topic_len) == 0)
        {
            char payload_buffer[10];
            int len = event->data_len < sizeof(payload_buffer) - 1 ? event->data_len : sizeof(payload_buffer) - 1;
            strncpy(payload_buffer, event->data, len);
            payload_buffer[len] = '\0';
            float nova_distancia = atof(payload_buffer);
            if (nova_distancia > 0)
            {
                distancia_max_interesse_cm = nova_distancia;
                ESP_LOGW(TAG, "Distância máxima de interesse atualizada para: %.1f cm", distancia_max_interesse_cm);
            }
        }
        else if (strncmp(event->topic, MQTT_TOPIC_CONFIG_TEMPO, event->topic_len) == 0)
        {
            char payload_buffer[10];
            int len = event->data_len < sizeof(payload_buffer) - 1 ? event->data_len : sizeof(payload_buffer) - 1;
            strncpy(payload_buffer, event->data, len);
            payload_buffer[len] = '\0';
            int novo_tempo = atoi(payload_buffer);
            if (novo_tempo > 0)
            {
                tempo_parado_segundos = novo_tempo;
                ESP_LOGW(TAG, "Tempo de monitoramento atualizado para: %d segundos", tempo_parado_segundos);
            }
        }
        break;
    default:
        break;
    }
}

static void mqtt_app_start(void)
{
    esp_mqtt_client_config_t mqtt_cfg = {.broker.address.uri = MQTT_BROKER_URL};
    client = esp_mqtt_client_init(&mqtt_cfg);
    esp_mqtt_client_register_event(client, ESP_EVENT_ANY_ID, mqtt_event_handler, NULL);
    esp_mqtt_client_start(client);
}

static void wifi_event_handler(void *arg, esp_event_base_t event_base, int32_t event_id, void *event_data)
{
    if (event_id == WIFI_EVENT_STA_START)
    {
        esp_wifi_connect();
    }
    else if (event_id == WIFI_EVENT_STA_DISCONNECTED)
    {
        esp_wifi_connect();
    }
    else if (event_id == IP_EVENT_STA_GOT_IP)
    {
        mqtt_app_start();
    }
}

void wifi_init_sta(void)
{
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, NULL, NULL);
    esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_event_handler, NULL, NULL);
    wifi_config_t wifi_config = {.sta = {.ssid = WIFI_SSID, .password = WIFI_PASSWORD}};
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());
}

void setup(void)
{
    nvs_flash_init();
    gpio_reset_pin(ECHO_PINO);
    gpio_reset_pin(TRIGGER_PINO);
    gpio_reset_pin(LED_ALERTA);
    gpio_set_direction(ECHO_PINO, GPIO_MODE_INPUT);
    gpio_set_pull_mode(ECHO_PINO, GPIO_PULLDOWN_ONLY);
    gpio_set_direction(TRIGGER_PINO, GPIO_MODE_OUTPUT);
    gpio_set_direction(LED_ALERTA, GPIO_MODE_OUTPUT);
    wifi_init_sta();
}

void app_main(void)
{
    setup();
    int estado_atual = 1;
    float distancia_referencia = 0.0f;
    int64_t inicio_monitoramento = 0;

    while (1)
    {
        float distancia_atual = calcularDistancia();
        if (distancia_atual <= 0)
        {
            vTaskDelay(pdMS_TO_TICKS(500));
            continue;
        }

        char dist_payload[16];
        snprintf(dist_payload, sizeof(dist_payload), "%.1f", distancia_atual);
        esp_mqtt_client_publish(client, MQTT_TOPIC_DISTANCIA, dist_payload, 0, 1, 0);

        switch (estado_atual)
        {
        case 1:
            gpio_set_level(LED_ALERTA, 0);
            if (distancia_atual < distancia_max_interesse_cm)
            {
                estado_atual = 2;
                distancia_referencia = distancia_atual;
                inicio_monitoramento = esp_timer_get_time();
            }
            break;
        case 2:
            if ((esp_timer_get_time() - inicio_monitoramento) >= ((int64_t)tempo_parado_segundos * 1000000))
            {
                cJSON *root = cJSON_CreateObject();
                cJSON_AddStringToObject(root, "status", "Vaga ocupada");
                cJSON_AddNumberToObject(root, "distancia_cm", distancia_referencia);
                char *json_payload = cJSON_PrintUnformatted(root);

                ESP_LOGW(TAG, "Vaga Ocupada. Enviando JSON: %s", json_payload);
                esp_mqtt_client_publish(client, MQTT_TOPIC_ALERTAS, json_payload, 0, 1, 0);

                cJSON_Delete(root);
                free(json_payload);

                gpio_set_level(LED_ALERTA, 1);
                estado_atual = 3;
            }
            else if (fabs(distancia_atual - distancia_referencia) > TOLERANCIA_CM)
            {
                estado_atual = 1;
            }
            break;
        case 3:
            if (fabs(distancia_atual - distancia_referencia) > TOLERANCIA_CM || distancia_atual >= distancia_max_interesse_cm)
            {
                cJSON *root = cJSON_CreateObject();
                cJSON_AddStringToObject(root, "status", "Vaga desocupada");
                char *json_payload = cJSON_PrintUnformatted(root);

                ESP_LOGI(TAG, "Vaga Desocupada. Enviando JSON: %s", json_payload);
                esp_mqtt_client_publish(client, MQTT_TOPIC_ALERTAS, json_payload, 0, 1, 0);

                cJSON_Delete(root);
                free(json_payload);

                gpio_set_level(LED_ALERTA, 0);
                estado_atual = 1;
            }
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}