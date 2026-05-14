import base64

from fastapi import Depends, FastAPI, File, Form, HTTPException, UploadFile
from fastapi.responses import Response

from .audio_utils import validate_wav
from .config import Settings, get_settings
from .gemini_client import GeminiClient
from .session_store import SessionStore

app = FastAPI(title="Home AI ESP32-S3 backend")

_store: SessionStore | None = None
_gemini: GeminiClient | None = None


@app.on_event("startup")
def startup() -> None:
    global _store, _gemini
    settings = get_settings()
    _store = SessionStore(max_turns=settings.max_session_turns)
    _gemini = GeminiClient(settings)


def get_store() -> SessionStore:
    if _store is None:
        raise RuntimeError("server not initialized")
    return _store


def get_gemini() -> GeminiClient:
    if _gemini is None:
        raise RuntimeError("server not initialized")
    return _gemini


@app.get("/health")
def health() -> dict[str, str]:
    return {"status": "ok"}


@app.post("/v1/conversation")
async def conversation(
    device_id: str = Form(...),
    sample_rate: int = Form(...),
    language: str = Form("zh-CN"),
    audio: UploadFile = File(...),
    settings: Settings = Depends(get_settings),
    store: SessionStore = Depends(get_store),
    gemini: GeminiClient = Depends(get_gemini),
) -> Response:
    if sample_rate != 16000:
        raise HTTPException(status_code=400, detail="sample_rate must be 16000")

    audio_wav = await audio.read()
    try:
        validate_wav(audio_wav, max_bytes=settings.max_audio_upload_bytes)
    except ValueError as exc:
        raise HTTPException(status_code=400, detail=str(exc)) from exc

    history = store.history_text(device_id)
    try:
        answer = gemini.answer_audio(
            audio_wav=audio_wav,
            history=history,
            language_hint=language,
        )
        user_summary = gemini.summarize_user_audio(
            audio_wav=audio_wav,
            language_hint=language,
        )
        response_wav = gemini.synthesize_wav(answer)
    except Exception as exc:
        raise HTTPException(status_code=502, detail=f"Gemini request failed: {exc}") from exc

    store.add_turn(device_id, user_summary=user_summary, assistant_text=answer)
    answer_b64 = base64.b64encode(answer.encode("utf-8")).decode("ascii")
    transcript_b64 = base64.b64encode(user_summary.encode("utf-8")).decode("ascii")

    return Response(
        content=response_wav,
        media_type="audio/wav",
        headers={
            "X-Answer-Text-Base64": answer_b64,
            "X-Transcript-Base64": transcript_b64,
        },
    )
