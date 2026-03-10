#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>
#include <Wire.h>

Adafruit_MPU6050 mpu;

void setup(void) {
  Serial.begin(115200);
  while (!Serial) delay(10); 

  Serial.println("--- MPU6050 Basic Test ---");

  // 1. เริ่มต้น I2C ที่ขา 21, 22
  Wire.begin(21, 22);
  Wire.setClock(100000); // ใช้ความเร็วต่ำสุดเพื่อความชัวร์

  // 2. ลองเช็ค Address ก่อน
  byte error, address;
  Serial.println("Scanning I2C Bus...");
  address = 0x68; // Address มาตรฐาน MPU6050
  Wire.beginTransmission(address);
  error = Wire.endTransmission();

  if (error == 0) {
    Serial.println("I2C Device found at 0x68");
  } else {
    Serial.println("No I2C Device found at 0x68. Check Wiring/Pull-up!");
    // ลองสแกนหาตัวอื่น (เผื่อเป็น 0x69)
    address = 0x69;
    Wire.beginTransmission(address);
    if (Wire.endTransmission() == 0) Serial.println("Found at 0x69 instead!");
  }

  // 3. เริ่มต้น Sensor
  if (!mpu.begin()) {
    Serial.println("Failed to find MPU6050 chip");
    while (1) { delay(10); }
  }

  Serial.println("MPU6050 Found!");
  mpu.setAccelerometerRange(MPU6050_RANGE_8_G);
  mpu.setFilterBandwidth(MPU6050_BAND_21_HZ);
  delay(100);
}

void loop() {
  sensors_event_t a, g, temp; // ตรงนี้ประกาศชื่อ temp
  mpu.getEvent(&a, &g, &temp); // เปลี่ยนจาก &t เป็น &temp ให้เหมือนข้างบน

  /* ส่วนการแสดงผล */
  Serial.print("Accel X: "); Serial.print(a.acceleration.x);
  Serial.print(", Y: "); Serial.print(a.acceleration.y);
  Serial.print(", Z: "); Serial.print(a.acceleration.z);
  Serial.println(" m/s^2");

  delay(200);
}