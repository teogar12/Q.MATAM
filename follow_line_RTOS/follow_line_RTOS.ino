#include <FastLED.h>
#include <Arduino_FreeRTOS.h>
#include <queue.h>
#include "arduino_msgs.hpp"

#define SECURITY_DIST 20
#define PING_TIMEOUT 4000

enum MessageType {
    START_LAP,
    END_LAP,
    LINE_LOST,
    INIT_LINE_SEARCH,
    LINE_FOUND,
    PING,
    DETECTED_OBS
};

struct Message {
    MessageType type;
    unsigned long value;
};

const int leftSensor = A2;
const int centerSensor = A1;
const int rightSensor = A0;

const int motorActivation = 3;
const int white = 45;
const int black = 1020;
const float Kp = 150.0f;
const int baseSpeed = 150;
const int searchSpeed = 100;
const unsigned long searchTimeout = 4000;
const int leftMotorDirection = 8;
const int rightMotorDirection = 7;
const int leftMotorPWM = 6;
const int rightMotorPWM = 5;
const int trigPin = 13;
const int echoPin = 12;
const int ledPin = 4;
const int numLeds = 1;
CRGB leds[numLeds];

float distance = 0;
const float Kd = 70.0f;

QueueHandle_t distance_queue;
QueueHandle_t communication_queue;

TaskHandle_t control_handle;
TaskHandle_t ultrasound_handle;
TaskHandle_t communication_handle;


float normalizeVectors(int lecture, int white, int black){
  float result = (float)(lecture - white) / (black - white);
  if(result < 0){
    result = 0;
  }
  else if(result > 1){
    result = 1;
  }
  return result;
}

bool detect_line(float leftNormalized, float centerNormalized, float rightNormalized){
  const float threshold = 0.8;
  if(leftNormalized >= threshold || centerNormalized >= threshold || rightNormalized >= threshold){
    return true;
  }
  return false;
}

float calculateError(float left, float center, float right){
  return (right - left) / (left + center + right);
}

float PDControl(float error,float previousError){
  float proportional = Kp * error;
  float derivative = Kd*(error-previousError);
  return proportional + derivative;
}

void controlMotors(int baseSpeed, float correction){
  int leftSpeed = baseSpeed + correction;
  int rightSpeed = baseSpeed - correction;
  leftSpeed = constrain(leftSpeed, 0, 255);
  rightSpeed = constrain(rightSpeed, 0, 255);
  digitalWrite(motorActivation, HIGH);
  analogWrite(leftMotorPWM, leftSpeed);
  analogWrite(rightMotorPWM, rightSpeed);
  digitalWrite(leftMotorDirection, HIGH);
  digitalWrite(rightMotorDirection, HIGH);
  }

int get_distance() {
  digitalWrite(trigPin, LOW);
  delayMicroseconds(2);
  digitalWrite(trigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(trigPin, LOW);
  unsigned long duration = pulseIn(echoPin, HIGH, 8000UL);
  if(duration == 0){
       return -1;
    }
  return int(duration * 0.0343 / 2);
}

void control_led(bool lineDetected){
  if(lineDetected == false){
    leds[0] = CRGB::Red;
  }
  else{
    leds[0] = CRGB::Green;
  }
  FastLED.show();
}

void ultrasound_task(void* parameters) {
  bool detected_obs = false;
  bool finished = false;
  int distance;

  TickType_t last_wake_time = xTaskGetTickCount();
  const TickType_t period = 4;

  while(1) {
    if (!finished) {
      if (!detected_obs) {
        distance = get_distance();
        if (distance != -1 && distance < SECURITY_DIST) {
          detected_obs = true;
          xQueueSend(distance_queue, &distance, portMAX_DELAY);
        }
      } else {
        // Esperamos al mensaje de motores parados
        if (ulTaskNotifyTake(pdTRUE, portMAX_DELAY) > 0) {
          distance = get_distance();
          while (distance == -1) {
            distance = get_distance();
          }
          xQueueSend(distance_queue, &distance, portMAX_DELAY);
          finished = true;
        }
      }
    }
    vTaskDelayUntil(&last_wake_time, period);
  }
}

void control_task(void* parameters) {
    bool lap_finished = false;
    bool lap_started = false;
    bool line_was_lost = true;
    bool line_detected;

    int8_t lastDirection = 1;
    unsigned long searchStart = 0;

    unsigned long start_time = 0;
    unsigned long last_ping = 0;

    int distance;

    float error, correction;
    float previousError = 0.0f;
    float leftNormalized, centerNormalized, rightNormalized;
    Message msg;
    TickType_t last_wake_time = xTaskGetTickCount();
    const TickType_t period = 1;
    while (1) {
        if (!lap_finished) {
            if (xQueueReceive(distance_queue, &distance, 0) == pdPASS) {
              if (!lap_started) {
              leds[0] = CRGB::Yellow;
              FastLED.show();
            }             
                digitalWrite(motorActivation, LOW);
                xTaskNotifyGive(ultrasound_handle);
                xQueueReceive(distance_queue, &distance, portMAX_DELAY);
                if (lap_started) {
                    msg.type = DETECTED_OBS;
                    msg.value = distance;
                    xQueueSend(communication_queue, &msg, portMAX_DELAY);

                    msg.type = END_LAP;
                    msg.value = millis() - start_time;
                    xQueueSend(communication_queue, &msg, portMAX_DELAY);
                }

                lap_finished = true;
                continue;
            }
            leftNormalized = normalizeVectors(analogRead(leftSensor), white, black);
            centerNormalized = normalizeVectors(analogRead(centerSensor), white, black);
            rightNormalized = normalizeVectors(analogRead(rightSensor), white, black);
            line_detected = detect_line(leftNormalized, centerNormalized, rightNormalized);
            control_led(line_detected);
            if (line_detected) {
                if (!lap_started) {
                    lap_started = true;
                    start_time = millis();
                    msg.type = START_LAP;
                    xQueueSend(communication_queue, &msg, portMAX_DELAY);
                    msg.type = PING;
                    msg.value = 0;
                    xQueueSend(communication_queue, &msg, portMAX_DELAY);
                    last_ping = start_time;
                }
                else if (line_was_lost) {
                    digitalWrite(motorActivation, LOW);
                    msg.type = LINE_FOUND;
                    xQueueSend(communication_queue, &msg, portMAX_DELAY);
                }
                error = calculateError(
                    leftNormalized, centerNormalized, rightNormalized);

                if (error > 0.05f) {
                    lastDirection = 1;
                }
                else if (error < -0.05f) {
                    lastDirection = -1;
                }
                if(line_was_lost){
                  previousError = error;
                }
                
                correction = PDControl(error,previousError);
                previousError = error;
                controlMotors(baseSpeed, correction);
                line_was_lost = false;
            }
            else {
                if (!lap_started) {
                    digitalWrite(motorActivation, LOW);
                }
                else {
                    if (!line_was_lost) {
                        digitalWrite(motorActivation, LOW);
                        line_was_lost = true;
                        msg.type = LINE_LOST;
                        xQueueSend(
                            communication_queue, &msg, portMAX_DELAY);
                        msg.type = INIT_LINE_SEARCH;
                        xQueueSend(
                            communication_queue, &msg, portMAX_DELAY);
                        searchStart = millis();
                    }

                    if (millis() - searchStart < searchTimeout) {
                        controlMotors(
                            searchSpeed, lastDirection * searchSpeed);
                    }
                    else {
                        digitalWrite(motorActivation, LOW);
                    }
                }
            }
            if (lap_started && !lap_finished) {
                unsigned long now = millis();
                if (now - last_ping >= PING_TIMEOUT) {
                    msg.type = PING;
                    msg.value = now - start_time;
                    if (xQueueSend(communication_queue, &msg, 0) == pdPASS) {
                        last_ping = now;
                    }
                }
            }
        }

        vTaskDelayUntil(&last_wake_time, period);
    }
}

void communication_task(void* parameters) {
  Message msg;
  while(1) {
    xQueueReceive(communication_queue, &msg, portMAX_DELAY);
    switch (msg.type) {
      case START_LAP:
        send_start_lap();
        break;
      case END_LAP:
        send_end_lap(msg.value);        
        break;
      case DETECTED_OBS:
        send_obstacle_detected(msg.value);
        break;
      case PING:
        send_ping(msg.value);
        break;
      case LINE_LOST:
          send_line_lost();
          break;
      
      case INIT_LINE_SEARCH:
          send_init_line_search();
          break;
      
      case LINE_FOUND:
          send_line_found();
          break;
        
    }
  }
  // No necesitamos el vTaskDelayUntil, porque va a estar esperando a recibir un mensaje siempre
}

void setup() {
  Serial.begin(9600);
  pinMode(leftSensor, INPUT);
  pinMode(centerSensor, INPUT);
  pinMode(rightSensor, INPUT);
  
  pinMode(motorActivation, OUTPUT);
  
  pinMode (leftMotorDirection, OUTPUT);
  pinMode (rightMotorDirection, OUTPUT);
  
  pinMode (leftMotorPWM, OUTPUT);
  pinMode (rightMotorPWM, OUTPUT);

  pinMode(trigPin, OUTPUT);
  pinMode(echoPin, INPUT);
  
  digitalWrite(motorActivation, LOW);
  
  FastLED.addLeds<NEOPIXEL, ledPin>(leds, numLeds);
  FastLED.setBrightness(20);

  
  wait_connected();
   
  distance_queue = xQueueCreate(1, sizeof(int));
  communication_queue = xQueueCreate(5, sizeof(Message));
  if (distance_queue == NULL ||
    communication_queue == NULL) {
    digitalWrite(motorActivation, LOW);
    leds[0] = CRGB::Purple;
    FastLED.show();

    while (true) {
    }
}
  if (xTaskCreate(control_task, "Control", 128, NULL, 3,
                &control_handle) != pdPASS ||

    xTaskCreate(ultrasound_task, "Ultrasound", 96, NULL, 2,
                &ultrasound_handle) != pdPASS ||

    xTaskCreate(communication_task, "Communication", 256, NULL, 1,
                &communication_handle) != pdPASS) {

    digitalWrite(motorActivation, LOW);
    leds[0] = CRGB::Blue;
    FastLED.show();

    while (true) {
    }
}


}


void loop() {
}
