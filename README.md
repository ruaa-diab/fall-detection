# Wearable fall detection

Graduation project, Birzeit University, 2026. Team of three.

A small wearable that notices when someone falls, asks them if they're okay, and alerts a caregiver if they aren't. It's meant for elderly people who live alone, so missing a real fall is the worst mistake it can make.

## How it works

```mermaid
flowchart LR
  A[MPU6500 sensor<br/>3 s of motion at 50 Hz] --> B{Peak above 2.5 g?}
  B -->|no| A
  B -->|yes, over Wi-Fi| C[FastAPI server<br/>filter and normalize]
  C --> D[CNN-BiLSTM<br/>fall or daily activity?]
  D -->|daily activity| A
  D -->|fall| E[Device asks:<br/>are you okay?]
  E -->|I'm fine| A
  E -->|fallen, or no answer| F[Email and Telegram message<br/>to the caregiver]
```

The check happens in two stages. The ESP32 does the cheap one: most windows never reach 2.5 g, so they're dropped on the device and nothing is sent. Only the suspicious ones go to the server, where the neural network looks at the full three seconds. That saves traffic, and the model only has to separate falls from things that look like falls, such as sitting down hard.

The voice question is there because a false alarm costs something too. If a caregiver gets woken up for nothing a few times, they stop trusting the device.

## The model

| | |
|---|---|
| Input | 6 channels (3-axis accelerometer and gyroscope), 150 samples per window |
| Windows | 3 seconds, 75% overlap |
| Cleaning | 4th-order low-pass filter at 5 Hz |
| Network | convolutional layers for the shape of the movement, then a bidirectional LSTM for its order in time |
| Training | focal loss, because falls are rare in the data, and mixup |
| Dataset | SisFall, resampled from 200 Hz to 50 Hz |

SisFall was recorded with two accelerometers. We only kept the channels our sensor really has, so the model never learned from data the device can't give it. We also recorded our own falls and daily movements with the device, and those files are in `ESP32/datasetCSV`.

`sentinel_6ch.py` is the training on SisFall. The model in `backend/model` was fine-tuned after that, with extra running and daily movement data.

## Results

Tested on people the model never saw during training, one young adult and one elderly person from SisFall:

| Accuracy | Sensitivity | Specificity |
|---|---|---|
| 97.21% | 98.78% | 97.12% |

Sensitivity is the share of real falls it catches, and it's the number we cared about most.

Two people is a small test group. The next step would be testing with more people wearing the real device, especially elderly people.

## What's in here

```
sentinel_6ch.py     training, exported from our Colab notebook
backend/            FastAPI server: cleans the signal, runs the model, sends the alerts
backend/model/      the trained model and its normalization values
ESP32/src/          firmware: sensor, Wi-Fi, voice question
ESP32/datasetCSV/   movements we recorded with the device (leg, waist, shoulder)
ESP32/utils/        scripts that record and prepare that data
```

## Running the backend

Python 3.10 or 3.11:

```bash
cd backend
pip install -r requirements.txt python-dotenv
uvicorn app:app --host 0.0.0.0 --port 8000
```

Then open http://127.0.0.1:8000/docs. Alerts need a `backend/.env` file with `SENDER_EMAIL`, `SENDER_APP_PASS`, `CAREGIVER_EMAILS`, `TELEGRAM_TOKEN` and `TELEGRAM_CHAT_ID`.

## Running the firmware

It's a PlatformIO project for an ESP32 with an MPU6500, an INMP441 microphone and a MAX98357A speaker. Copy `ESP32/include/config.h.example` to `config.h` and fill in your Wi-Fi and the backend's address. The small yes/no speech model is an Edge Impulse library that isn't included here, so the firmware won't build without it.

## Who made it

I made this with my two partners, [Raghad](https://github.com/raghadjam) and [Yasmin](https://github.com/YasminAlShawawrh). I took care of the software, especially the AI: collecting the data, choosing the model, training it and testing it. I also did a big part of the backend and co-wrote the ESP32 firmware.
