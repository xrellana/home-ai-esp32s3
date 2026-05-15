# Bring-Up Plan

## 1. Install ESP-IDF

Use ESP-IDF 5.x for ESP32-S3. Then from the repo root:

```bash
idf.py set-target esp32s3
idf.py menuconfig
```

Configure:

- `Home AI Toy -> Wi-Fi SSID`
- `Home AI Toy -> Wi-Fi password`
- `Home AI Toy -> Conversation server URL`

For early testing without WakeNet, disable:

```text
Home AI Toy -> Enable ESP-SR WakeNet
```

Then set:

```text
Home AI Toy -> Debug auto-wake period = 5000
```

That simulates one wake event every 5 seconds.

For real local wake-word detection, keep `Enable ESP-SR WakeNet` enabled and
configure ESP-SR:

```text
ESP Speech Recognition -> WakeNet model -> Hi ESP or Hi Lexin
```

The exact menu labels can vary by ESP-SR version. The model partition must keep
the fixed label `model`; this repo's `partitions.csv` already includes it.

## 2. Start the Linux backend

```bash
cd server
python3 -m venv .venv
source .venv/bin/activate
pip install -r requirements.txt
cp .env.example .env
```

Edit `.env`, then run:

```bash
uvicorn app.main:app --host 0.0.0.0 --port 8000
```

Required backend settings:

```dotenv
CORTEX_API_KEY=your-cortex-key
CORTEX_BASE_URL=https://vertex.claude.gg
CORTEX_CHAT_MODEL=gemini-3-flash-preview
CORTEX_TTS_MODEL=gemini-3.1-flash-tts-preview
```

The default Cortex path uses the Gemini-native `generateContent` shape so the
server can send inline WAV audio and request audio output for TTS.

Check:

```bash
curl http://SERVER_IP:8000/health
```

## 3. Flash firmware

```bash
idf.py build
idf.py -p /dev/ttyACM0 flash monitor
```

On Windows, replace the port with your COM port.

## 4. WakeNet path

`main/src/wake_detector.c` uses ESP-SR AFE/WakeNet with a single microphone input
format (`M`). It starts separate feed and detect tasks. When a wake word is
detected, it pauses WakeNet so the recorder can use the same INMP441 I2S input.

The first real wake words should be Espressif's bundled wake words, such as
`Hi ESP` or `Hi Lexin`, before attempting any custom wake word.
