/*
  Sky Rings controller — ESP32 (or Arduino Uno/Nano) + MPU6050 + push button
  ---------------------------------------------------------------------------
  Reads the MPU6050 directly over I2C (no extra library needed), fuses
  gyro + accelerometer with a complementary filter, and streams:

      pitch,roll,button\n      e.g.  -12.4,8.1,0

  over USB serial at 115200 baud, ~60 times a second.
  The browser game reads this with the Web Serial API.

  WIRING (ESP32 DevKit)          WIRING (Arduino Uno / Nano)
    MPU6050 VCC -> 3V3             MPU6050 VCC -> 5V (most breakout boards have a regulator)
    MPU6050 GND -> GND             MPU6050 GND -> GND
    MPU6050 SDA -> GPIO 21         MPU6050 SDA -> A4
    MPU6050 SCL -> GPIO 22         MPU6050 SCL -> A5
    Button leg 1 -> GPIO 4         Button leg 1 -> D2
    Button leg 2 -> GND            Button leg 2 -> GND   (internal pull-up used)

  Keep the board flat and still for ~2 seconds after power-up while the
  gyro calibrates (the onboard LED blinks fast during calibration on ESP32).

  Serial commands (optional, the game sends these):
    'c'  -> re-run gyro calibration (hold still)
*/

#include <Wire.h>
#include <math.h>

#if defined(ESP32)
  const int PIN_SDA    = 21;
  const int PIN_SCL    = 22;
  const int PIN_BUTTON = 4;
  const int PIN_LED    = 2;
#else
  const int PIN_BUTTON = 2;
  const int PIN_LED    = LED_BUILTIN;
#endif

const uint8_t MPU_ADDR = 0x68;        // 0x69 if AD0 pin is tied high
const float   ALPHA    = 0.96f;       // complementary filter: trust in gyro
const unsigned long SEND_INTERVAL_US = 16000;  // ~60 Hz

float gyroBiasX = 0, gyroBiasY = 0;
float pitch = 0, roll = 0;
unsigned long lastMicros = 0, lastSend = 0;

void mpuWrite(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(reg);
  Wire.write(val);
  Wire.endTransmission();
}

bool mpuRead(int16_t &ax, int16_t &ay, int16_t &az, int16_t &gx, int16_t &gy, int16_t &gz) {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x3B);                         // ACCEL_XOUT_H
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((int)MPU_ADDR, 14) != 14) return false;
  ax = (Wire.read() << 8) | Wire.read();
  ay = (Wire.read() << 8) | Wire.read();
  az = (Wire.read() << 8) | Wire.read();
  Wire.read(); Wire.read();                 // temperature, unused
  gx = (Wire.read() << 8) | Wire.read();
  gy = (Wire.read() << 8) | Wire.read();
  gz = (Wire.read() << 8) | Wire.read();
  return true;
}

void accelAngles(int16_t ax, int16_t ay, int16_t az, float &p, float &r) {
  float fx = ax, fy = ay, fz = az;
  r = atan2(fy, fz) * 180.0f / PI;
  p = atan2(-fx, sqrt(fy * fy + fz * fz)) * 180.0f / PI;
}

void calibrate() {
  const int N = 400;
  long sx = 0, sy = 0;
  int16_t ax, ay, az, gx, gy, gz;
  int got = 0;
  for (int i = 0; i < N; i++) {
    if (mpuRead(ax, ay, az, gx, gy, gz)) { sx += gx; sy += gy; got++; }
    if (i % 20 == 0) digitalWrite(PIN_LED, !digitalRead(PIN_LED));
    delay(4);
  }
  if (got > 0) { gyroBiasX = (float)sx / got; gyroBiasY = (float)sy / got; }
  // seed angles from the accelerometer so we don't drift in from zero
  if (mpuRead(ax, ay, az, gx, gy, gz)) accelAngles(ax, ay, az, pitch, roll);
  digitalWrite(PIN_LED, LOW);
  lastMicros = micros();
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_BUTTON, INPUT_PULLUP);
  pinMode(PIN_LED, OUTPUT);

#if defined(ESP32)
  Wire.begin(PIN_SDA, PIN_SCL);
#else
  Wire.begin();
#endif
  Wire.setClock(400000);

  mpuWrite(0x6B, 0x00);   // PWR_MGMT_1: wake up
  mpuWrite(0x1A, 0x03);   // CONFIG: ~44 Hz digital low-pass filter (smooths jitter)
  mpuWrite(0x1B, 0x00);   // GYRO_CONFIG: ±250 °/s  -> 131 LSB per °/s
  mpuWrite(0x1C, 0x00);   // ACCEL_CONFIG: ±2 g
  delay(100);

  int16_t a, b, c, d, e, f;
  if (!mpuRead(a, b, c, d, e, f)) {
    // Sensor not found: say so on serial and blink slowly forever-ish
    while (true) {
      Serial.println("ERR,MPU6050 not found - check SDA/SCL wiring");
      digitalWrite(PIN_LED, !digitalRead(PIN_LED));
      delay(1000);
      if (mpuRead(a, b, c, d, e, f)) break;
    }
  }
  calibrate();
  Serial.println("READY");
}

void loop() {
  // commands from the game
  while (Serial.available()) {
    char ch = Serial.read();
    if (ch == 'c') { calibrate(); Serial.println("CALIBRATED"); }
  }

  int16_t ax, ay, az, gx, gy, gz;
  if (!mpuRead(ax, ay, az, gx, gy, gz)) return;

  unsigned long now = micros();
  float dt = (now - lastMicros) / 1000000.0f;
  lastMicros = now;
  if (dt <= 0 || dt > 0.1f) dt = 0.01f;

  float rateRoll  = (gx - gyroBiasX) / 131.0f;   // °/s around X
  float ratePitch = (gy - gyroBiasY) / 131.0f;   // °/s around Y

  float accPitch, accRoll;
  accelAngles(ax, ay, az, accPitch, accRoll);

  roll  = ALPHA * (roll  + rateRoll  * dt) + (1.0f - ALPHA) * accRoll;
  pitch = ALPHA * (pitch + ratePitch * dt) + (1.0f - ALPHA) * accPitch;

  if (now - lastSend >= SEND_INTERVAL_US) {
    lastSend = now;
    int pressed = digitalRead(PIN_BUTTON) == LOW ? 1 : 0;
    Serial.print(pitch, 1);
    Serial.print(',');
    Serial.print(roll, 1);
    Serial.print(',');
    Serial.println(pressed);
  }
}
