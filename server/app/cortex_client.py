import base64
from typing import Any
from urllib.parse import quote

import requests

from .audio_utils import pcm16_to_wav
from .config import Settings


class CortexApiError(RuntimeError):
    pass


class CortexClient:
    def __init__(self, settings: Settings) -> None:
        self._settings = settings
        self._session = requests.Session()

    def answer_audio(self, *, audio_wav: bytes, history: str, language_hint: str) -> str:
        prompt = f"""
You are the backend brain for a small ESP32-S3 voice toy.
Answer briefly and conversationally.
Default to Simplified Chinese. If the user clearly speaks English, answer in English.
Do not mention implementation details unless asked.

Conversation history:
{history}

Language hint from device: {language_hint}

Listen to the user's audio and answer the latest user request.
""".strip()

        response = self._generate_content(
            model=self._settings.cortex_chat_model,
            parts=[
                {"text": prompt},
                self._inline_audio_part(audio_wav),
            ],
        )
        return self._extract_text(response)

    def summarize_user_audio(self, *, audio_wav: bytes, language_hint: str) -> str:
        prompt = f"""
Transcribe or summarize the user's utterance in one short sentence.
Use Simplified Chinese unless the utterance is clearly English.
Language hint from device: {language_hint}
""".strip()

        response = self._generate_content(
            model=self._settings.cortex_chat_model,
            parts=[
                {"text": prompt},
                self._inline_audio_part(audio_wav),
            ],
        )
        return self._extract_text(response)

    def synthesize_wav(self, text: str) -> bytes:
        tts_prompt = f"Say naturally and clearly: {text}"
        response = self._generate_content(
            model=self._settings.cortex_tts_model,
            parts=[{"text": tts_prompt}],
            generation_config={
                "responseModalities": ["AUDIO"],
                "speechConfig": {
                    "voiceConfig": {
                        "prebuiltVoiceConfig": {
                            "voiceName": self._settings.cortex_tts_voice
                        }
                    }
                },
            },
        )

        audio_bytes, mime_type = self._extract_inline_audio(response)
        if "wav" in mime_type.lower() or audio_bytes.startswith(b"RIFF"):
            return audio_bytes

        return pcm16_to_wav(
            audio_bytes,
            sample_rate=self._settings.cortex_tts_sample_rate,
            channels=1,
            sample_width=2,
        )

    def _generate_content(
        self,
        *,
        model: str,
        parts: list[dict[str, Any]],
        generation_config: dict[str, Any] | None = None,
    ) -> dict[str, Any]:
        body: dict[str, Any] = {
            "contents": [
                {
                    "role": "user",
                    "parts": parts,
                }
            ]
        }
        if generation_config:
            body["generationConfig"] = generation_config

        try:
            response = self._session.post(
                self._generate_content_url(model),
                headers={
                    "Authorization": f"Bearer {self._settings.cortex_api_key}",
                    "Content-Type": "application/json",
                    "x-goog-api-key": self._settings.cortex_api_key,
                },
                json=body,
                timeout=self._settings.cortex_timeout_seconds,
            )
        except requests.RequestException as exc:
            raise CortexApiError(f"Cortex request error: {exc}") from exc

        if response.status_code >= 400:
            raise CortexApiError(
                f"Cortex returned HTTP {response.status_code}: {response.text[:500]}"
            )

        try:
            return response.json()
        except ValueError as exc:
            raise CortexApiError("Cortex returned a non-JSON response") from exc

    def _generate_content_url(self, model: str) -> str:
        base_url = self._settings.cortex_base_url.rstrip("/")
        model_name = quote(self._normalize_model_name(model), safe="/")
        if base_url.endswith("/v1beta/models"):
            return f"{base_url}/{model_name}:generateContent"
        if base_url.endswith("/v1beta"):
            return f"{base_url}/models/{model_name}:generateContent"
        return f"{base_url}/v1beta/models/{model_name}:generateContent"

    def _inline_audio_part(self, audio_wav: bytes) -> dict[str, Any]:
        return {
            "inlineData": {
                "mimeType": "audio/wav",
                "data": base64.b64encode(audio_wav).decode("ascii"),
            }
        }

    @staticmethod
    def _normalize_model_name(model: str) -> str:
        model_name = model.strip()
        if model_name.startswith("models/"):
            model_name = model_name.removeprefix("models/")
        for suffix in (":generateContent", ":streamGenerateContent"):
            if model_name.endswith(suffix):
                return model_name[: -len(suffix)]
        return model_name

    @staticmethod
    def _extract_text(response: dict[str, Any]) -> str:
        texts: list[str] = []
        for part in CortexClient._candidate_parts(response):
            text = part.get("text")
            if isinstance(text, str) and text:
                texts.append(text)
        if texts:
            return "\n".join(texts).strip()
        raise CortexApiError("Cortex response did not contain text output")

    @staticmethod
    def _extract_inline_audio(response: dict[str, Any]) -> tuple[bytes, str]:
        for part in CortexClient._candidate_parts(response):
            inline_data = part.get("inlineData") or part.get("inline_data")
            if not isinstance(inline_data, dict):
                continue

            data = inline_data.get("data")
            if not isinstance(data, str) or not data:
                continue

            mime_type = (
                inline_data.get("mimeType")
                or inline_data.get("mime_type")
                or "audio/pcm"
            )
            try:
                return base64.b64decode(data), str(mime_type)
            except ValueError as exc:
                raise CortexApiError("Cortex audio output was not valid base64") from exc

        raise CortexApiError("Cortex response did not contain inline audio output")

    @staticmethod
    def _candidate_parts(response: dict[str, Any]) -> list[dict[str, Any]]:
        candidates = response.get("candidates")
        if not isinstance(candidates, list) or not candidates:
            raise CortexApiError("Cortex response did not contain candidates")

        parts: list[dict[str, Any]] = []
        for candidate in candidates:
            if not isinstance(candidate, dict):
                continue
            content = candidate.get("content")
            if not isinstance(content, dict):
                continue
            candidate_parts = content.get("parts")
            if not isinstance(candidate_parts, list):
                continue
            parts.extend(part for part in candidate_parts if isinstance(part, dict))

        if not parts:
            raise CortexApiError("Cortex response did not contain candidate parts")
        return parts
