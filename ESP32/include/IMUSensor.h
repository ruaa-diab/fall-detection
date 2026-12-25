// IMUSensor.h
// Reads the MPU6500 over I2C and collects 3-second windows of motion data.
// This is the header that defines the IMUSensor class used by IMUSensor.cpp and main.cpp

#ifndef IMUSENSOR_H
#define IMUSENSOR_H

#include <Arduino.h>
#include <Wire.h>

#define MPU_ADDR 0x68

// Matches your training config: 150 samples per window at 50Hz (3 seconds)
const int WINDOW_SIZE = 150;
const int SAMPLE_MS   = 20;     // 20ms delay -> 50Hz sample rate

// Scale factors to convert raw sensor counts to physical units
// These match AFS_SEL=0 (+/-2g) and FS_SEL=0 (+/-250 deg/s) set in IMUSensor.cpp begin()
const float ACCEL_SCALE = 4096.0f;  // LSB per g
const float GYRO_SCALE  = 16.4f;    // LSB per deg/s

class IMUSensor {
public:
    // window[i][0..2] = ax, ay, az (in g)
    // window[i][3..5] = gx, gy, gz (in deg/s)
    float window[WINDOW_SIZE][6];

    // Initializes I2C and wakes up the MPU6500. Returns false on I2C error.
    bool begin();

    // Reads one sample from the sensor into window[idx]. Returns false on I2C read failure.
    bool readSample(int idx);

    // Fills the entire window by calling readSample() WINDOW_SIZE times,
    // waiting SAMPLE_MS between each (gives 50Hz sampling).
    void collectWindow();

    // Returns the peak acceleration magnitude (in g) across the whole window.
    // Used to check against the 2.5g threshold.
    float peakAccelG() const;
};

#endif