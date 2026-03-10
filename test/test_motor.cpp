#include <Arduino.h>

#define MOTOR 25  
  
void setup()  
{  
 pinMode(MOTOR, OUTPUT);  
}  
  
void loop()  
{  
 digitalWrite(MOTOR, HIGH);  
 delay(5000); // Wait for 5000 millisecond(s)  
 digitalWrite(MOTOR, LOW);  
 delay(5000); // Wait for 5000 millisecond(s)  
}