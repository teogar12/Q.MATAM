#include "mqtt.hpp"
#include <WiFi.h>
#include "Adafruit_MQTT.h"
#include "Adafruit_MQTT_Client.h"

#define MQTT_SERVER       "193.147.79.117"
#define MQTT_SERVERPORT   21883

#define MAX_BUFFER  256

WiFiClient client;
Adafruit_MQTT_Client mqtt(&client, MQTT_SERVER, MQTT_SERVERPORT);

void connect2server() {
    while (mqtt.connect() != 0) {
        delay(100);
        Serial.print(F("."));
    }
    Serial.println("");
    Serial.println(F("Connected to the server!"));
}

Adafruit_MQTT_Publish publisher(&mqtt, "/SETR/2026/17/");

void recv_and_pub_msg() {
    if (Serial2.available() > 0) {
        char buffer[MAX_BUFFER];
        size_t len = Serial2.readBytesUntil('\n', buffer, MAX_BUFFER - 1); // Dejamos hueco para el \0
        buffer[len] = '\0';
        publisher.publish(buffer);
    }
}