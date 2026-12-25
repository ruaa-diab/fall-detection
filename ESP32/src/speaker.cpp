// #include "Arduino.h"
// #include "SPIFFS.h"
// #include "AudioGeneratorWAV.h"
// #include "AudioOutputI2S.h"
// #include "AudioFileSourceFS.h"

// AudioGeneratorWAV *wav;
// AudioFileSourceFS *file;
// AudioOutputI2S *out;

// void playSound() {
//   out = new AudioOutputI2S();
//   out->SetPinout(26, 25, 22);
//   out->SetGain(2.0);
//   out->SetOutputModeMono(true);

//   file = new AudioFileSourceFS(SPIFFS, "/sound.wav");
//   wav = new AudioGeneratorWAV();
//   wav->begin(file, out);
//   Serial.println("Playing...");

//   while (wav->isRunning()) {
//     if (!wav->loop()) {
//       wav->stop();
//       Serial.println("Done playing!");
//     }
//   }

//   delete wav;
//   delete file;
//   delete out;
// }

// void setup() {
//   Serial.begin(115200);

//   if (!SPIFFS.begin(true)) {
//     Serial.println("SPIFFS mount failed!");
//     return;
//   }

//   Serial.println("SPIFFS mounted OK");

//   if (!SPIFFS.exists("/sound.wav")) {
//     Serial.println("sound.wav NOT FOUND");
//   } else {
//     Serial.println("sound.wav found OK");
//   }
// }

// void loop() {
//   playSound();
//   delay(500);
// }