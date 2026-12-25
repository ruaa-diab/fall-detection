// #define EIDSP_QUANTIZE_FILTERBANK 0

// #include <Arduino.h>
// #include "raghadj22-project-1_inferencing.h"
// #include "freertos/FreeRTOS.h"
// #include "freertos/task.h"
// #include "driver/i2s.h"

// /* ================= CONFIG ================= */
// #define I2S_WS   33
// #define I2S_SD   13
// #define I2S_SCK  32
// #define I2S_PORT I2S_NUM_0

// #define SAMPLE_RATE     16000
// #define WINDOW_SIZE     EI_CLASSIFIER_RAW_SAMPLE_COUNT
// #define STRIDE_MS       100
// #define BUFFER_SIZE     32000
// #define DECISION_SEC    3

// #define YES_THRESHOLD   0.7f
// #define SILENCE_GATE    0.6f
// #define YES_CONSECUTIVE 2

// /* ================= AUDIO BUFFER ================= */
// static int16_t audio_buffer[BUFFER_SIZE];
// static volatile int write_index = 0;

// /* ================= I2S SETUP ================= */
// void i2s_install() {
//     const i2s_config_t config = {
//         .mode                 = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX),
//         .sample_rate          = SAMPLE_RATE,
//         .bits_per_sample      = I2S_BITS_PER_SAMPLE_16BIT,
//         .channel_format       = I2S_CHANNEL_FMT_ONLY_LEFT,
//         .communication_format = I2S_COMM_FORMAT_STAND_I2S,
//         .intr_alloc_flags     = 0,
//         .dma_buf_count        = 10,
//         .dma_buf_len          = 1024,
//         .use_apll             = false
//     };
//     i2s_driver_install(I2S_PORT, &config, 0, NULL);
// }

// void i2s_setpin() {
//     const i2s_pin_config_t pin_config = {
//         .bck_io_num   = I2S_SCK,
//         .ws_io_num    = I2S_WS,
//         .data_out_num = -1,
//         .data_in_num  = I2S_SD
//     };
//     i2s_set_pin(I2S_PORT, &pin_config);
// }

// /* ================= AUDIO CAPTURE TASK ================= */
// static void capture_task(void *arg) {
//     int16_t temp[512];
//     size_t bytes_read;

//     while (true) {
//         i2s_read(I2S_PORT, temp, sizeof(temp), &bytes_read, portMAX_DELAY);
//         int samples = bytes_read / 2;
//         for (int i = 0; i < samples; i++) {
//             audio_buffer[write_index] = temp[i];
//             write_index = (write_index + 1) % BUFFER_SIZE;
//         }
//     }
// }

// /* ================= SIGNAL WRAPPER ================= */
// static int get_signal(size_t offset, size_t length, float *out_ptr) {
//     int start = (write_index - WINDOW_SIZE + BUFFER_SIZE) % BUFFER_SIZE;
//     for (size_t i = 0; i < length; i++) {
//         int idx = (start + offset + i) % BUFFER_SIZE;
//         out_ptr[i] = (float)audio_buffer[idx] / 32768.0f;
//     }
//     return 0;
// }

// /* ================= SETUP ================= */
// void setup() {
//     Serial.begin(115200);

//     i2s_install();
//     i2s_setpin();
//     i2s_start(I2S_PORT);

//     xTaskCreate(capture_task, "audio", 4096, NULL, 1, NULL);

//     Serial.println("Ready. Listening...");
// }

// /* ================= MAIN LOOP ================= */
// void loop() {

//     bool decided    = false;
//     int  yes_streak = 0;

//     Serial.print(">>> Listening for ");
//     Serial.print(DECISION_SEC);
//     Serial.println(" seconds...");

//     unsigned long start_time = millis();
//     unsigned long last_run   = 0;

//     while (millis() - start_time < DECISION_SEC * 1000UL) {

//         if (millis() - last_run < STRIDE_MS) {
//             delay(1);
//             continue;
//         }
//         last_run = millis();

//         signal_t signal;
//         signal.total_length = WINDOW_SIZE;
//         signal.get_data     = &get_signal;

//         ei_impulse_result_t result = {0};
//         if (run_classifier(&signal, &result, false) != EI_IMPULSE_OK) continue;

//         float yes     = 0.0f;
//         float no      = 0.0f;
//         float silence = 0.0f;

//         for (size_t i = 0; i < EI_CLASSIFIER_LABEL_COUNT; i++) {
//             const char* lbl = ei_classifier_inferencing_categories[i];
//             float val = result.classification[i].value;
//             if      (strcmp(lbl, "yes")     == 0) yes     = val;
//             else if (strcmp(lbl, "no")      == 0) no      = val;
//             else if (strcmp(lbl, "silence") == 0) silence = val;
//         }

//         Serial.print("  yes: "); Serial.print(yes, 2);
//         Serial.print("  no: ");  Serial.print(no, 2);
//         Serial.print("  sil: "); Serial.print(silence, 2);
//         Serial.print("  streak: "); Serial.println(yes_streak);

//         if (yes > YES_THRESHOLD && yes > no && yes > silence) {
//             yes_streak++;
//             if (yes_streak >= YES_CONSECUTIVE) {
//                 decided = true;
//                 Serial.println("  *** YES confirmed ***");
//                 break;
//             }
//         } else if (no > YES_THRESHOLD && no > yes) {
//             yes_streak = 0;  // only reset on confident NO
//         }
//         // silence and low confidence = streak holds
//     }

//     /* ====== FINAL DECISION ====== */
//     Serial.println();
//     Serial.print(">>> RESULT: ");
//     if (decided) {
//         Serial.println("YES ✓");
//     } else {
//         Serial.println("NO ✓");
//     }
//     Serial.println("-----");
// }
// // #include "Arduino.h"
// // #include "driver/i2s.h"

// // #define I2S_WS 33
// // #define I2S_SD 13
// // #define I2S_SCK 32
// // #define I2S_PORT I2S_NUM_0
// // #define bufferCnt 10
// // #define bufferLen 1024

// // int16_t sBuffer[bufferLen];

// // void i2s_install() {
// //   const i2s_config_t i2s_config = {
// //     .mode = i2s_mode_t(I2S_MODE_MASTER | I2S_MODE_RX),
// //     .sample_rate = 16000,
// //     .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT,
// //     .channel_format = I2S_CHANNEL_FMT_ONLY_LEFT,
// //     .communication_format = I2S_COMM_FORMAT_STAND_I2S,
// //     .intr_alloc_flags = 0,
// //     .dma_buf_count = bufferCnt,
// //     .dma_buf_len = bufferLen,
// //     .use_apll = false
// //   };
// //   i2s_driver_install(I2S_PORT, &i2s_config, 0, NULL);
// // }

// // void i2s_setpin() {
// //   const i2s_pin_config_t pin_config = {
// //     .bck_io_num = I2S_SCK,
// //     .ws_io_num = I2S_WS,
// //     .data_out_num = -1,
// //     .data_in_num = I2S_SD
// //   };
// //   i2s_set_pin(I2S_PORT, &pin_config);
// // }

// // void setup() {
// //   Serial.begin(921600);
// //   delay(1000);
  
// //   i2s_install();
// //   i2s_setpin();
// //   i2s_start(I2S_PORT);
  
// //   Serial.println("READY");
// // }

// // void loop() {
// //   size_t bytesRead = 0;
// //   esp_err_t result = i2s_read(
// //     I2S_PORT,
// //     sBuffer,
// //     bufferLen * sizeof(int16_t),
// //     &bytesRead,
// //     portMAX_DELAY
// //   );

// //   if (result == ESP_OK && bytesRead > 0) {
// //     Serial.write((uint8_t*)sBuffer, bytesRead);
// //   }
// // }