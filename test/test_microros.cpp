#include <micro_ros_platformio.h>
#include <Arduino.h>

void setup()
{
  Serial.begin(115200);
  set_microros_serial_transports(Serial);
}

void loop()
{
}