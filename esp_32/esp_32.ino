#include <WiFi.h>
#include "pwd.h"
#include "mqtt.hpp"

enum Conexion {
  CASA,
  CLASE
};

Conexion conexion_mode = CASA;

void connect2wifi(const char* ssid) {
    Serial.print(F("Connecting to network: "));
    Serial.println(ssid);
    WiFi.disconnect(true); 
    if (conexion_mode == CLASE) {
      WiFi.begin(ssid, WPA2_AUTH_PEAP, EAP_IDENTITY, EAP_USERNAME, EAP_PASSWORD); 
    } else if (conexion_mode == CASA){
      WiFi.begin(ssid, HOME_PWD); 
    }
      

    while (WiFi.status() != WL_CONNECTED) {
      delay(100);
      Serial.print(F("."));
    }
    Serial.println("");
    Serial.println(F("WiFi is connected!"));
    Serial.println(F("IP address set: "));
    Serial.println(WiFi.localIP()); //print LAN IP
}

void setup() {
  Serial.begin(115200);
  Serial2.begin(9600, SERIAL_8N1, 33, 4);
  
  if (conexion_mode == 1) {
    connect2wifi("eduroam");
  } else {
    connect2wifi("DIGIFIBRA-SzXb");
  }
  
  connect2server();
  Serial.println("Enviando CONNECTED al Arduino");
  Serial2.print("CONNECTED\n"); // Confirmamos la conexion al wifi y al mqtt
}

void loop() {
  recv_and_pub_msg();
}
