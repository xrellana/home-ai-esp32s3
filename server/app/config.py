from functools import lru_cache
from pydantic import Field
from pydantic_settings import BaseSettings, SettingsConfigDict


class Settings(BaseSettings):
    model_config = SettingsConfigDict(env_file=".env", extra="ignore")

    gemini_api_key: str = Field(alias="GEMINI_API_KEY")
    gemini_chat_model: str = Field(default="gemini-2.5-flash", alias="GEMINI_CHAT_MODEL")
    gemini_tts_model: str = Field(
        default="gemini-3.1-flash-tts-preview", alias="GEMINI_TTS_MODEL"
    )
    gemini_tts_voice: str = Field(default="Kore", alias="GEMINI_TTS_VOICE")
    gemini_tts_sample_rate: int = Field(default=24000, alias="GEMINI_TTS_SAMPLE_RATE")
    max_audio_upload_bytes: int = Field(default=1_048_576, alias="MAX_AUDIO_UPLOAD_BYTES")
    max_session_turns: int = Field(default=8, alias="MAX_SESSION_TURNS")


@lru_cache
def get_settings() -> Settings:
    return Settings()
