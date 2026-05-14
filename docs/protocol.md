# ESP32 to Backend Protocol

The first implementation uses one HTTP request per conversation turn.

## Request

```http
POST /v1/conversation
Content-Type: multipart/form-data
```

Fields:

| Name | Value |
| --- | --- |
| `device_id` | Stable device name, for example `esp32s3-n16r8-001` |
| `sample_rate` | `16000` |
| `language` | `zh-CN` |
| `audio` | `recording.wav`, mono 16-bit PCM |

The ESP32 records at `16 kHz`, `mono`, `signed 16-bit PCM`.

## Response

```http
200 OK
Content-Type: audio/wav
```

Body: mono 16-bit PCM WAV. The default server-side TTS rate is `24000 Hz`.

Debug headers:

| Header | Meaning |
| --- | --- |
| `X-Answer-Text-Base64` | UTF-8 answer text, base64 encoded |
| `X-Transcript-Base64` | UTF-8 user utterance summary/transcript, base64 encoded |

The firmware only needs the WAV body.
