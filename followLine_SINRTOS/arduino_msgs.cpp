#include <Arduino.h>
#include <ArduinoJson.h>

#include "arduino_msgs.hpp"

#define MAX_MSG 20

JsonDocument base_json(String action) {
    JsonDocument json;
    json["team_name"] = "Q.MATAM";
    json["id"] = "17";
    json["action"] = action;
    return json;
}

void send_and_serialize(const JsonDocument& json) {
    String msg;
    serializeJson(json, msg);
    Serial.println(msg);
}

void send_start_lap() {
    JsonDocument json = base_json("START_LAP");
    send_and_serialize(json);
}

void send_end_lap(int time) {
    JsonDocument json = base_json("END_LAP");
    json["time"] = time;
    send_and_serialize(json);
}

void send_obstacle_detected(int distance) {
    JsonDocument json = base_json("OBSTACLE_DETECTED");
    json["distance"] = distance;
    send_and_serialize(json);
}

void send_line_lost() {
    JsonDocument json = base_json("LINE_LOST");
    send_and_serialize(json);
}

void send_ping(int time) {
    JsonDocument json = base_json("PING");
    json["time"] = time;
    send_and_serialize(json);
}

void send_init_line_search() {
    JsonDocument json = base_json("INIT_LINE_SEARCH");
    send_and_serialize(json);
}

void send_line_found() {
    JsonDocument json = base_json("LINE_FOUND");
    send_and_serialize(json);
}

void send_visible_line(float value) {
    JsonDocument json = base_json("VISIBLE_LINE");
    json["value"] = value;
    send_and_serialize(json);
}

bool is_connected() {
    if (Serial.available() > 0) {
        char msg[MAX_MSG];
        size_t len = Serial.readBytesUntil('\n', msg, MAX_MSG - 1);
        msg[len] = '\0';
        if (strcmp(msg,"CONNECTED") == 0) {
            return true;
        }
    }
    return false;
}
