# Projeto 1: Firmware do Sensor de Vaga de Garagem com ESP32

Este repositório contém o firmware para o sistema embarcado de monitoramento de vaga de garagem, desenvolvido para a plataforma ESP32 utilizando o framework ESP-IDF.

## Sobre o Projeto

O firmware é responsável por medir a distância usando um sensor ultrassônico, determinar se a vaga está ocupada ou livre com base em uma lógica de estados e temporização, e comunicar o status em tempo real através do protocolo MQTT. Além disso, ele permite que seus parâmetros de detecção sejam configurados remotamente.

### Funcionalidades

-   Medição de distância em tempo real com sensor HC-SR04.
-   Máquina de estados para detecção precisa de ocupação, evitando falsos positivos.
-   Conectividade Wi-Fi para comunicação com a rede local.
-   Comunicação MQTT para publicar status e telemetria, e para receber configurações.
-   Payload de alerta em formato JSON, enriquecendo a informação enviada.
-   Configuração remota do limiar de distância e do tempo de monitoramento.
-   Feedback visual através de um LED de status.

### Hardware Necessário

* Microcontrolador ESP32-WROOM-32 (ou similar).
* Sensor Ultrassônico HC-SR04.
* 1x LED (qualquer cor).
* 1x Resistor (ex: 220Ω, dependendo do LED).
* Protoboard e jumpers.

### Mapa de Pinos (Pinout)

| Pino (ESP32) | Dispositivo Conectado      |
| :----------- | :------------------------- |
| **GPIO 32** | Pino 'Trigger' do HC-SR04  |
| **GPIO 34** | Pino 'Echo' do HC-SR04     |
| **GPIO 2** | Anodo (+) do LED           |
| **GND** | Catodo (-) do LED e GND do HC-SR04   |
| **Vin (5V)** | VCC do HC-SR04             |

### Instalação e Compilação

1.  **Pré-requisitos:** Tenha o [ESP-IDF (Espressif IoT Development Framework)](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/get-started/index.html) instalado e configurado corretamente.

2.  **Clone o repositório:**
    ```sh
    git clone [URL_DO_SEU_REPOSITORIO]
    cd [NOME_DA_PASTA_ESP32]
    ```

3.  **Configure o projeto:**
    Execute o menu de configuração para definir suas credenciais de rede e o endereço do broker.
    ```sh
    idf.py menuconfig
    ```
    Navegue até `Configs do Projeto` e preencha:
    -   `WIFI_SSID`
    -   `WIFI_PASSWORD`
    -   `MQTT_BROKER_URL` (ex: `mqtt://192.168.1.10:1883`)

4.  **Compile e grave o firmware:**
    Conecte o ESP32 ao seu computador e execute:
    ```sh
    idf.py -p /dev/ttyUSB0 flash monitor
    ```
    (Substitua `/dev/ttyUSB0` pela porta serial correta do seu sistema).

### API MQTT

O firmware interage com o broker MQTT através dos seguintes tópicos:

-   **`Publica em:`** `/sensor/esp/alerta`
    -   **Descrição:** Envia o status da vaga em formato JSON.
    -   **Exemplo:** `{"status":"Vaga ocupada", "distancia_cm":15.2}` ou `{"status":"Vaga desocupada"}`

-   **`Publica em:`** `/sensor/esp/distancia`
    -   **Descrição:** Envia a medição de distância bruta para telemetria.
    -   **Exemplo:** `48.5`

-   **`Assina:`** `/sensor/esp/config/distancia_max`
    -   **Descrição:** Espera um valor numérico para ajustar o limiar de distância.
    -   **Exemplo de payload:** `50.0`

-   **`Assina:`** `/sensor/esp/config/tempo_seg`
    -   **Descrição:** Espera um valor inteiro para ajustar o tempo de confirmação.
    -   **Exemplo de payload:** `45`