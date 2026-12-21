#include <FastLED.h>
#include "arduino_msgs.hpp"

const int leftSensor = A2;
const int centerSensor = A1;
const int rightSensor = A0;

const int motorActivation = 3;
const int white = 45;
const int black = 1020;
const float Kp = 200.0;
const int baseSpeed = 110;
const int leftMotorDirection = 8;
const int rightMotorDirection = 7;
const int leftMotorPWM = 6;
const int rightMotorPWM = 5;
const int trigPin = 13;
const int echoPin = 12;
bool lapFinished = false;
const int ledPin = 4;
const int numLeds = 1;
CRGB leds[numLeds];
bool lapStarted = false;
unsigned long initialTime = 0;
unsigned long time = 0;
unsigned long lastPingTime = 0;
const unsigned long pingInterval = 4000;
bool lineWasLost = false;
float distance = 0;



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

bool detectLine(float leftNormalized, float centerNormalized, float rightNormalized){
  const float threshold = 0.3;
  if(leftNormalized >= threshold || centerNormalized >= threshold || rightNormalized >= threshold){
    return true;
  }
  return false;
}

float calculateError(float left, float center, float right){
  float error = (right - left) / (left + center + right);
  return error;
}

float proportionalControl(float error, float Kp){
  float correction = Kp * error;
  return correction;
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

bool obstacleDetect(float &distance){
  digitalWrite(trigPin, LOW);
  delayMicroseconds(2);
  digitalWrite(trigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(trigPin, LOW);
  unsigned long duration = pulseIn(echoPin, HIGH, 8000UL);
  distance = duration * 0.0343 / 2;
    if(duration == 0){
       return false;
    }
    if(distance < 15){
      return true;
    }
   return false;
}

void controlLed(bool lineDetected){
  if(lineDetected == false){
    leds[0] = CRGB::Red;
  }
  else{
    leds[0] = CRGB::Green;
  }
  FastLED.show();
}
void setup() {
  pinMode(leftSensor, INPUT);
  pinMode(centerSensor, INPUT);
  pinMode(rightSensor, INPUT);
  pinMode(motorActivation, OUTPUT);
  digitalWrite(motorActivation, LOW);
  Serial.begin(9600);
  pinMode (leftMotorDirection, OUTPUT);
  pinMode (rightMotorDirection, OUTPUT);
  pinMode (leftMotorPWM, OUTPUT);
  pinMode (rightMotorPWM, OUTPUT);
  pinMode(trigPin, OUTPUT);
  pinMode(echoPin, INPUT);
  FastLED.addLeds<NEOPIXEL, ledPin>(leds, numLeds);
  FastLED.setBrightness(20);
  while(!is_connected()){
  }
}

void loop() {
  if(lapFinished == false){
  
    int left = analogRead(leftSensor);
    int center = analogRead(centerSensor);
    int right = analogRead(rightSensor);
    float leftNormalized = normalizeVectors(left, white, black);
    float centerNormalized = normalizeVectors(center, white, black);
    float rightNormalized = normalizeVectors(right, white, black);
    bool lineDetected = detectLine(leftNormalized, centerNormalized, rightNormalized);
    controlLed(lineDetected);
    if (lapStarted == true){
      time = millis() - initialTime;
      if(time - lastPingTime >= pingInterval){
        send_ping(time);
        lastPingTime = time;
      }
    }

    if(lineDetected == false){
      digitalWrite(motorActivation, LOW);
      if(lineWasLost == false && lapStarted == true){
      send_line_lost();
      lineWasLost = true;
      }
      return;
    }
    else {
      lineWasLost = false;
      float error = calculateError(leftNormalized,centerNormalized,rightNormalized);
      float correction = proportionalControl(error, Kp);
      if(lapStarted == false){
        initialTime = millis();
        send_start_lap();
        send_ping(0);
        lapStarted = true;
      }
      controlMotors(baseSpeed, correction);
    }
    
    if(obstacleDetect(distance) == true){
      digitalWrite(motorActivation, LOW);
      obstacleDetect(distance);
      send_obstacle_detected(distance);
      lapFinished = true;
      time = millis() - initialTime;
      send_end_lap(time);
    }
  }
}
