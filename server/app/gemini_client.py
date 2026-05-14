from google import genai
from google.genai import types

from .audio_utils import pcm16_to_wav
from .config import Settings


class GeminiClient:
    def __init__(self, settings: Settings) -> None:
        self._settings = settings
        self._client = genai.Client(api_key=settings.gemini_api_key)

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

        response = self._client.models.generate_content(
            model=self._settings.gemini_chat_model,
            contents=[
                prompt,
                types.Part.from_bytes(data=audio_wav, mime_type="audio/wav"),
            ],
        )
        return (response.text or "").strip()

    def summarize_user_audio(self, *, audio_wav: bytes, language_hint: str) -> str:
        prompt = f"""
Transcribe or summarize the user's utterance in one short sentence.
Use Simplified Chinese unless the utterance is clearly English.
Language hint from device: {language_hint}
""".strip()

        response = self._client.models.generate_content(
            model=self._settings.gemini_chat_model,
            contents=[
                prompt,
                types.Part.from_bytes(data=audio_wav, mime_type="audio/wav"),
            ],
        )
        return (response.text or "").strip()

    def synthesize_wav(self, text: str) -> bytes:
        tts_prompt = f"Say naturally and clearly: {text}"
        response = self._client.models.generate_content(
            model=self._settings.gemini_tts_model,
            contents=tts_prompt,
            config=types.GenerateContentConfig(
                response_modalities=["AUDIO"],
                speech_config=types.SpeechConfig(
                    voice_config=types.VoiceConfig(
                        prebuilt_voice_config=types.PrebuiltVoiceConfig(
                            voice_name=self._settings.gemini_tts_voice
                        )
                    )
                ),
            ),
        )

        pcm = response.candidates[0].content.parts[0].inline_data.data
        return pcm16_to_wav(
            pcm,
            sample_rate=self._settings.gemini_tts_sample_rate,
            channels=1,
            sample_width=2,
        )
