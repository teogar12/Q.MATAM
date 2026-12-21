#include <Arduino.h>
#define ARDUINOJSON_POOL_CAPACITY 8
#include <ArduinoJson.h>

#include "arduino_msgs.hpp"

#define MAX_MSG 20

JsonDocument base_json(const __FlashStringHelper* action) {     
    JsonDocument json;
    json["team_name"] = "Q.MATAM";
    json["id"] = "17";
    json["action"] = action;
    return json;
}

void send_and_serialize(const JsonDocument& json) {
    if (json.overflowed()) {
        Serial.println(F("DEBUG: JSON_OVERFLOW"));
        return;
    }

    serializeJson(json, Serial);
    Serial.println();
}

void send_start_lap() {
    JsonDocument json = base_json(F("START_LAP"));
    send_and_serialize(json);
}

void send_end_lap(unsigned long time) {
    JsonDocument json = base_json(F("END_LAP"));
    json["time"] = time;
    send_and_serialize(json);
}

void send_obstacle_detected(int distance) {
    JsonDocument json = base_json(F("OBSTACLE_DETECTED"));
    json["distance"] = distance;
    send_and_serialize(json);
}

void send_line_lost() {
    JsonDocument json = base_json(F("LINE_LOST"));
    send_and_serialize(json);
}

void send_ping(unsigned long time) {
    JsonDocument json = base_json(F("PING"));
    json["time"] = time;
    send_and_serialize(json);
}

void send_init_line_search() {
    JsonDocument json = base_json(F("INIT_LINE_SEARCH"));
    send_and_serialize(json);
}

void send_line_found() {
    JsonDocument json = base_json(F("LINE_FOUND"));
    send_and_serialize(json);
}

void send_visible_line(float value) {
    JsonDocument json = base_json(F("VISIBLE_LINE"));
    json["value"] = value;
    send_and_serialize(json);
}

// // --------------------- ES DEBUG LUEGO HAY QUE BORRARLO -------------------
// void send_debug_stack(const char* task, uint16_t free_stack, uint16_t total_stack) {

//     JsonDocument json;

//     json["action"] = "DEBUG_STACK";
//     json["task"] = task;
//     json["free"] = free_stack;
//     json["used"] = total_stack - free_stack;

//     serializeJson(json, Serial);
//     Serial.println();
// }
// // -------------------------------------------------------------------------


void wait_connected() {
    bool not_connected = true;
    while (not_connected) {
        if (Serial.available() > 0) {
            char msg[MAX_MSG];
            size_t len = Serial.readBytesUntil('\n', msg, MAX_MSG - 1);
            msg[len] = '\0';
            if (strcmp(msg,"CONNECTED") == 0) {
                not_connected = false;
            }
        }
    }
}
