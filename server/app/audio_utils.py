import io
import wave


def pcm16_to_wav(
    pcm: bytes,
    *,
    sample_rate: int = 24000,
    channels: int = 1,
    sample_width: int = 2,
) -> bytes:
    out = io.BytesIO()
    with wave.open(out, "wb") as wf:
        wf.setnchannels(channels)
        wf.setsampwidth(sample_width)
        wf.setframerate(sample_rate)
        wf.writeframes(pcm)
    return out.getvalue()


def validate_wav(wav_bytes: bytes, *, max_bytes: int) -> None:
    if not wav_bytes:
        raise ValueError("empty audio upload")
    if len(wav_bytes) > max_bytes:
        raise ValueError(f"audio upload is too large: {len(wav_bytes)} bytes")
    if not wav_bytes.startswith(b"RIFF") or b"WAVE" not in wav_bytes[:16]:
        raise ValueError("audio upload must be WAV")

    with wave.open(io.BytesIO(wav_bytes), "rb") as wf:
        if wf.getnchannels() != 1:
            raise ValueError("audio upload must be mono")
        if wf.getsampwidth() != 2:
            raise ValueError("audio upload must be 16-bit PCM")
