// IMUSensor.cpp
// Implementation of the IMUSensor class — reads the MPU6500 over I2C.

#include "IMUSensor.h"
#include <math.h>

bool IMUSensor::begin() {
    Wire.begin(21, 22); // SDA=21, SCL=22

    // Wake the MPU6500 from sleep (PWR_MGMT_1 = 0x00)
    Wire.beginTransmission(MPU_ADDR);
    Wire.write(0x6B);
    Wire.write(0x00);
    uint8_t err = Wire.endTransmission();
    if (err != 0) {
        Serial.printf("[IMU] I2C error %d -- check wiring SDA=21 SCL=22\n", err);
        return false;
    }

    // Accel full-scale: +/-2 g  (ACCEL_CONFIG register 0x1C, AFS_SEL=0)
    Wire.beginTransmission(MPU_ADDR);
    Wire.write(0x1C);
    Wire.write(0x10);
    Wire.endTransmission();

    // Gyro full-scale: +/-250 deg/s  (GYRO_CONFIG register 0x1B, FS_SEL=0)
    Wire.beginTransmission(MPU_ADDR);
    Wire.write(0x1B);
    Wire.write(0x18);
    Wire.endTransmission();

    return true;
}

bool IMUSensor::readSample(int idx) {
    Wire.beginTransmission(MPU_ADDR);
    Wire.write(0x3B); // ACCEL_XOUT_H -- first data register
    Wire.endTransmission(false); // repeated start, no STOP
    Wire.requestFrom(MPU_ADDR, (uint8_t)14, (uint8_t)true);

    if (Wire.available() < 14) {
        // I2C read failed -- zero the slot so the sample is not garbage
        for (int j = 0; j < 6; j++) window[idx][j] = 0.0f;
        return false;
    }

    int16_t ax = (int16_t)(Wire.read() << 8 | Wire.read());
    int16_t ay = (int16_t)(Wire.read() << 8 | Wire.read());
    int16_t az = (int16_t)(Wire.read() << 8 | Wire.read());

    Wire.read(); Wire.read(); // temperature -- not used

    int16_t gx = (int16_t)(Wire.read() << 8 | Wire.read());
    int16_t gy = (int16_t)(Wire.read() << 8 | Wire.read());
    int16_t gz = (int16_t)(Wire.read() << 8 | Wire.read());

    // Convert raw counts to physical units before storing
    window[idx][0] = ax / ACCEL_SCALE; // g
    window[idx][1] = ay / ACCEL_SCALE;
    window[idx][2] = az / ACCEL_SCALE;
    window[idx][3] = gx / GYRO_SCALE;  // deg/s
    window[idx][4] = gy / GYRO_SCALE;
    window[idx][5] = gz / GYRO_SCALE;

    return true;
}

void IMUSensor::collectWindow() {
    for (int i = 0; i < WINDOW_SIZE; i++) {
        readSample(i);
        delay(SAMPLE_MS); // 20 ms -> 50 Hz sample rate
    }
}

float IMUSensor::peakAccelG() const {
    float peak = 0.0f;
    for (int i = 0; i < WINDOW_SIZE; i++) {
        float ax = window[i][0], ay = window[i][1], az = window[i][2];
        float mag = sqrtf(ax * ax + ay * ay + az * az);
        if (mag > peak) peak = mag;
    }
    return peak;
}