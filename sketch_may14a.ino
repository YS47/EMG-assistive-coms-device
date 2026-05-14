#include <Wire.h>
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>
#include <BleMouse.h>
#include <math.h>

Adafruit_MPU6050 mpu;
BleMouse bleMouse("ESP32 Tilt Mouse", "HadiTeam", 100);

// ===== Pin Definitions =====
const int EMG_PIN = 36;              // ESP32 ADC pin for AD8232 OUT
const int MODE_BUTTON_PIN = 27;      // Button to GND (INPUT_PULLUP)
const int BATT_PIN = 34;             // ESP32 ADC pin for Battery Voltage Divider

// ===== Timing & State (Non-Blocking) =====
unsigned long lastLoopTime = 0;
const int LOOP_INTERVAL = 15;        // ms (~66Hz refresh rate)
float dt = 0.015;

// ===== Kinematics & Sensor Fusion =====
const float COMP_FILTER_ALPHA = 0.95;
float pitch = 0; // Vertical tilt
float roll = 0;  // Horizontal tilt

// ===== Movement Tuning =====
const float DEADZONE_X = 5.0;
const float DEADZONE_Y = 4.0;
const float SENSITIVITY_X = 0.9;
const float SENSITIVITY_Y = 1.4;

// --- DIRECTION INVERTERS ---
const int INVERT_X = 1;  // Left/Right control 
const int INVERT_Y = 1;  // Up/Down control

// ===== EMG Click Tuning (SIMPLIFIED) =====
const int EMG_MIN_FLEX = 3000; 
const int EMG_MAX_FLEX = 4095; 
unsigned long lastEmgClickTime = 0;
const unsigned long EMG_CLICK_COOLDOWN = 600; 

// ===== Dwell Click Tuning =====
const int STILL_THRESHOLD = 1;
const unsigned long DWELL_TIME = 1000;      
const unsigned long DWELL_COOLDOWN = 1200;  
unsigned long stillStartTime = 0;
unsigned long lastDwellClickTime = 0;
bool dwellArmed = false;

// ===== Button Debounce =====
bool stableButtonState = HIGH;
bool lastButtonReading = HIGH;
unsigned long lastDebounceTime = 0;
const unsigned long debounceDelay = 50;

void setup() {
  Serial.begin(115200);
  Wire.begin();

  if (!mpu.begin()) {
    Serial.println("MPU6050 init failed");
    while (1) { delay(10); }
  }

  mpu.setAccelerometerRange(MPU6050_RANGE_8_G);
  mpu.setGyroRange(MPU6050_RANGE_500_DEG);
  mpu.setFilterBandwidth(MPU6050_BAND_21_HZ);

  pinMode(EMG_PIN, INPUT);
  pinMode(BATT_PIN, INPUT);
  pinMode(MODE_BUTTON_PIN, INPUT_PULLUP);

  bleMouse.begin();
  Serial.println("System ready. Connect BLE.");
}

void loop() {
  unsigned long now = millis();

  if (now - lastLoopTime >= LOOP_INTERVAL) {
    dt = (now - lastLoopTime) / 1000.0;
    lastLoopTime = now;

    // ===== Button debounce logic =====
    bool buttonReading = digitalRead(MODE_BUTTON_PIN);
    if (buttonReading != lastButtonReading) {
      lastDebounceTime = now;
    }

    if ((now - lastDebounceTime) > debounceDelay) {
      stableButtonState = buttonReading;
    }

    lastButtonReading = buttonReading;
    bool buttonPressed = (stableButtonState == LOW);

    // ===== Read MPU6050 =====
    sensors_event_t a, g, temp;
    mpu.getEvent(&a, &g, &temp);

    // ==========================================
    // 1. VIRTUAL SENSOR ALIGNMENT
    // ==========================================
    float ax = a.acceleration.x;  
    float ay = a.acceleration.y;  
    float az = -a.acceleration.z; 

    float gx = g.gyro.x;
    float gy = g.gyro.y;
    // ==========================================

    // 2. Accel Angles
    float accRoll = atan2(ay, az) * 180.0 / PI;
    float accPitch = atan2(-ax, sqrt(pow(ay, 2) + pow(az, 2))) * 180.0 / PI;

    // 3. Gyro Rates
    float gyroRollRate = gx * 180.0 / PI;
    float gyroPitchRate = gy * 180.0 / PI;

    // 4. Sensor Fusion
    roll = COMP_FILTER_ALPHA * (roll + gyroRollRate * dt) + (1.0 - COMP_FILTER_ALPHA) * accRoll;
    pitch = COMP_FILTER_ALPHA * (pitch + gyroPitchRate * dt) + (1.0 - COMP_FILTER_ALPHA) * accPitch;

    if (bleMouse.isConnected()) {

      // ===== Cursor movement =====
      int moveX = 0;
      int moveY = 0;

      if (abs(roll) > DEADZONE_X) {
        moveX = (int)((roll > 0 ? roll - DEADZONE_X : roll + DEADZONE_X) * SENSITIVITY_X);
      }

      if (abs(pitch) > DEADZONE_Y) {
        moveY = (int)((pitch > 0 ? pitch - DEADZONE_Y : pitch + DEADZONE_Y) * SENSITIVITY_Y);
      }

      bleMouse.move(moveX * INVERT_X, moveY * INVERT_Y);

      // ===== Read EMG =====
      int emgValue = analogRead(EMG_PIN);

      // ===================================================
      // MODE SWITCH
      // ===================================================
      if (!buttonPressed) {
        // DWELL MODE
        bool isStill = (abs(moveX) <= STILL_THRESHOLD && abs(moveY) <= STILL_THRESHOLD);
        if (isStill) {
          if (!dwellArmed) {
            stillStartTime = now;
            dwellArmed = true;
          }

          if ((now - stillStartTime >= DWELL_TIME) && (now - lastDwellClickTime >= DWELL_COOLDOWN)) {
            bleMouse.click(MOUSE_LEFT);
            lastDwellClickTime = now;
            dwellArmed = false;
            Serial.println("DWELL LEFT CLICK");
          }
        } else {
          dwellArmed = false;
        }
      } 
      else {
        // ===== EMG MODE (Range Based Trigger) =====
        if ((emgValue >= EMG_MIN_FLEX) && (emgValue <= EMG_MAX_FLEX) && (now - lastEmgClickTime >= EMG_CLICK_COOLDOWN)) {
          bleMouse.click(MOUSE_LEFT);
          lastEmgClickTime = now;
          Serial.printf("EMG LEFT CLICK | EMG: %d\n", emgValue);
        }
      }

      // ===== Battery Reading =====
      int rawBatt = analogRead(BATT_PIN);
      float battVoltage = (rawBatt / 4095.0) * 3.3 * 2.0;

      // ===== Debug Print =====
      Serial.print("Mode: ");
      Serial.print(buttonPressed ? "EMG" : "DWELL");
      Serial.print(" | R: ");
      Serial.print(roll, 1);
      Serial.print(" P: ");
      Serial.print(pitch, 1);
      Serial.print(" -> X: ");
      Serial.print(moveX);
      Serial.print(" Y: ");
      Serial.print(moveY);
      Serial.print(" | EMG: ");
      Serial.print(emgValue);
      Serial.print(" | Batt: ");
      Serial.print(battVoltage, 2);
      Serial.println("V");
    }
  }
}