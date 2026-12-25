// VoiceConfirm.cpp
#include "VoiceConfirm.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/i2s.h"
#include "SPIFFS.h"
#include "AudioGeneratorWAV.h"
#include "AudioOutputI2S.h"
#include "AudioFileSourceFS.h"

#define EIDSP_QUANTIZE_FILTERBANK 0
#include <raghadj22-project-1_inferencing.h>

/* ================= MIC CONFIG — I2S_NUM_0 ================= */
#define MIC_WS   33
#define MIC_SD   13
#define MIC_SCK  32
#define MIC_PORT I2S_NUM_0

#define SAMPLE_RATE     16000
#define WINDOW_SIZE_MIC EI_CLASSIFIER_RAW_SAMPLE_COUNT
#define STRIDE_MS       100
#define MIC_BUFFER_SIZE 32000
#define DECISION_SEC    3
#define YES_THRESHOLD   0.7f
#define YES_CONSECUTIVE 2

/* ================= SPEAKER CONFIG — I2S_NUM_1 ================= */
#define SPEAKER_BCLK  26
#define SPEAKER_LRCLK 25
#define SPEAKER_DIN   22
#define SPEAKER_PORT  I2S_NUM_1       
#define PROMPT_WAV_PATH "/sound.wav"

/* ================= MIC BUFFER ================= */
static int16_t mic_buffer[MIC_BUFFER_SIZE];
static volatile int mic_write_index = 0;
static TaskHandle_t mic_task_handle = NULL;
static volatile bool mic_capture_active = false;

/* ================= SPEAKER OBJECTS ================= */
static AudioGeneratorWAV *wavPlayer   = nullptr;
static AudioFileSourceFS *wavFile     = nullptr;
static AudioOutputI2S    *audioOutput = nullptr;

/* ================= MIC I2S INSTALL ================= */
static void mic_i2s_install() {
    const i2s_config_t config = {
        .mode                 = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX),
        .sample_rate          = SAMPLE_RATE,
        .bits_per_sample      = I2S_BITS_PER_SAMPLE_16BIT,
        .channel_format       = I2S_CHANNEL_FMT_ONLY_LEFT,
        .communication_format = I2S_COMM_FORMAT_STAND_I2S,
        .intr_alloc_flags     = 0,
        .dma_buf_count        = 10,
        .dma_buf_len          = 1024,
        .use_apll             = false
    };
    i2s_driver_install(MIC_PORT, &config, 0, NULL);

    const i2s_pin_config_t pin_config = {
        .bck_io_num   = MIC_SCK,
        .ws_io_num    = MIC_WS,
        .data_out_num = -1,
        .data_in_num  = MIC_SD
    };
    i2s_set_pin(MIC_PORT, &pin_config);
}

/* ================= MIC CAPTURE TASK ================= */
static void mic_capture_task(void *arg) {
    int16_t temp[512];
    size_t bytes_read;
    while (true) {
        i2s_read(MIC_PORT, temp, sizeof(temp), &bytes_read, portMAX_DELAY);
        if (mic_capture_active) {
            int samples = bytes_read / 2;
            for (int i = 0; i < samples; i++) {
                mic_buffer[mic_write_index] = temp[i];
                mic_write_index = (mic_write_index + 1) % MIC_BUFFER_SIZE;
            }
        }
    }
}

/* ================= EDGE IMPULSE SIGNAL WRAPPER ================= */
static int mic_get_signal(size_t offset, size_t length, float *out_ptr) {
    int start = (mic_write_index - WINDOW_SIZE_MIC + MIC_BUFFER_SIZE) % MIC_BUFFER_SIZE;
    for (size_t i = 0; i < length; i++) {
        int idx = (start + offset + i) % MIC_BUFFER_SIZE;
        out_ptr[i] = (float)mic_buffer[idx] / 32768.0f;
    }
    return 0;
}

/* ================= VoiceConfirm::begin() ================= */
bool VoiceConfirm::begin() {
    if (!SPIFFS.begin(true)) {
        Serial.println("[VoiceConfirm] SPIFFS mount failed!");
        return false;
    }
    if (!SPIFFS.exists(PROMPT_WAV_PATH)) {
        Serial.printf("[VoiceConfirm] WARNING: %s not found in SPIFFS\n", PROMPT_WAV_PATH);
    }

    mic_i2s_install();
    xTaskCreate(mic_capture_task, "mic_capture", 4096, NULL, 1, &mic_task_handle);

    Serial.println("[VoiceConfirm] Mic (I2S0) + Speaker (I2S1) ready");
    return true;
}

/* ================= VoiceConfirm::promptUser() ================= */
void VoiceConfirm::promptUser() {
    Serial.println("[VoiceConfirm] Playing: Are you okay?");

    audioOutput = new AudioOutputI2S(SPEAKER_PORT);
    audioOutput->SetPinout(SPEAKER_BCLK, SPEAKER_LRCLK, SPEAKER_DIN);
    audioOutput->SetGain(2.0);
    audioOutput->SetOutputModeMono(true);

    wavFile   = new AudioFileSourceFS(SPIFFS, PROMPT_WAV_PATH);
    wavPlayer = new AudioGeneratorWAV();
    wavPlayer->begin(wavFile, audioOutput);

    unsigned long timeout = millis() + 10000;
    while (wavPlayer->isRunning() && millis() < timeout) {
        if (!wavPlayer->loop()) {
            wavPlayer->stop();
            break;
        }
    }

    delete wavPlayer;
    delete wavFile;
    delete audioOutput;
    wavPlayer   = nullptr;
    wavFile     = nullptr;
    audioOutput = nullptr;

    Serial.println("[VoiceConfirm] Prompt done");
}

/* ================= VoiceConfirm::getResponse() ================= */
String VoiceConfirm::getResponse() {
    Serial.printf("[VoiceConfirm] Listening for %d seconds...\n", DECISION_SEC);

    mic_capture_active = true;

    bool got_yes    = false;
    bool got_no     = false;
    int  yes_streak = 0;

    unsigned long start_time = millis();
    unsigned long last_run   = 0;

    while (millis() - start_time < (unsigned long)(DECISION_SEC * 1000)) {

        if (millis() - last_run < STRIDE_MS) {
            delay(1);
            continue;
        }
        last_run = millis();

        signal_t signal;
        signal.total_length = WINDOW_SIZE_MIC;
        signal.get_data     = &mic_get_signal;

        ei_impulse_result_t result = {0};
        if (run_classifier(&signal, &result, false) != EI_IMPULSE_OK) continue;

        float yes = 0.0f, no = 0.0f, silence = 0.0f;
        for (size_t i = 0; i < EI_CLASSIFIER_LABEL_COUNT; i++) {
            const char* lbl = ei_classifier_inferencing_categories[i];
            float val = result.classification[i].value;
            if      (strcmp(lbl, "yes")     == 0) yes     = val;
            else if (strcmp(lbl, "no")      == 0) no      = val;
            else if (strcmp(lbl, "silence") == 0) silence = val;
        }

        Serial.printf("  yes:%.2f  no:%.2f  sil:%.2f  streak:%d\n",
                      yes, no, silence, yes_streak);

        if (yes > YES_THRESHOLD && yes > no && yes > silence) {
            yes_streak++;
            if (yes_streak >= YES_CONSECUTIVE) {
                got_yes = true;
                Serial.println("  *** YES — user is okay  ***");
                break;
            }
        } else if (no > YES_THRESHOLD && no > yes) {
            got_no = true;
            Serial.println("  *** NO — user needs help ***");
            break;
        }
    }

    mic_capture_active = false;

    if (got_no) return "fallen";
    if (got_yes)  return "no_help_needed";
    return "timeout";
}