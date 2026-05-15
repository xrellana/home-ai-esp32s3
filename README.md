# home-ai-esp32s3

ESP32-S3 voice toy prototype:

- ESP32-S3-N16R8 firmware uses ESP-IDF.
- INMP441 captures local audio.
- ESP-SR/WakeNet is the planned local wake-word path.
- Linux server calls Cortex AI for audio understanding and TTS.
- MAX98357A plays the returned WAV audio.

Current status: ESP-IDF and FastAPI project skeleton with hardware module boundaries.
WakeNet is wired through ESP-SR AFE, but it still needs a local ESP-IDF build with
an ESP-SR WakeNet model selected in `menuconfig`.

## Layout

```text
main/                 ESP-IDF firmware component
server/               FastAPI backend for Cortex AI conversation + TTS
docs/                 wiring, protocol, and bring-up notes
partitions.csv        ESP32-S3 16MB flash partition layout
sdkconfig.defaults    starter ESP-IDF defaults
```

## Firmware

```powershell
idf.py set-target esp32s3
idf.py menuconfig
idf.py build
idf.py -p COMx flash monitor
```

Configure these under `Home AI Toy` in `menuconfig`:

- Wi-Fi SSID/password
- Server URL, for example `http://192.168.1.10:8000/v1/conversation`
- Device ID
- Recorder/VAD thresholds

WakeNet is isolated behind `main/src/wake_detector.c`. The default path uses
ESP-SR AFE with a single mic input format (`M`). If you need to bring up audio
and networking before ESP-SR is configured, disable `Home AI Toy -> Enable
ESP-SR WakeNet` and set `Debug auto-wake period`.

## Server

```bash
cd server
python3 -m venv .venv
source .venv/bin/activate
pip install -r requirements.txt
cp .env.example .env
uvicorn app.main:app --host 0.0.0.0 --port 8000
```

Set `CORTEX_API_KEY` in `server/.env`. By default the backend uses Cortex's
Gemini-native gateway at `https://vertex.claude.gg` because the device sends
inline WAV audio and expects a WAV TTS response.
