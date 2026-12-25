// VoiceConfirm.h
// Handles the "Are you okay?" voice prompt (speaker) and listens for the
// user's spoken response (microphone + Edge Impulse yes/no/silence model).
//
// HARDWARE:
//   Microphone (INMP441):     WS=33, SD=13, SCK=32      -> I2S_NUM_0
//   Speaker (MAX98357A):      BCLK=26, LRCLK=25, DIN=22 -> I2S_NUM_1
//   (separate I2S ports so both can be installed at the same time,
//    no need to install/uninstall between listening and speaking)

#ifndef VOICECONFIRM_H
#define VOICECONFIRM_H

#include <Arduino.h>

class VoiceConfirm {
public:
    // Call once in setup(). Installs both I2S ports (mic + speaker) and
    // mounts SPIFFS so the prompt .wav file can be read.
    // Returns false if either step fails -- check Serial output for details.
    bool begin();

    // Plays the "Are you okay?" prompt through the speaker.
    // Blocking call -- returns once playback finishes.
    void promptUser();

    // Listens to the microphone for up to DECISION_SEC seconds, running the
    // Edge Impulse classifier repeatedly (every STRIDE_MS) until it gets a
    // confident "yes", a confident "no", or time runs out.
    //
    // Returns one of:
    //   "fallen"          -- model heard "yes" (consecutive confident hits)
    //   "no_help_needed"  -- model heard a confident "no"
    //   "timeout"         -- no clear answer within the time limit
    String getResponse();
};

#endif