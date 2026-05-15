from functools import lru_cache
from pydantic import Field
from pydantic_settings import BaseSettings, SettingsConfigDict


class Settings(BaseSettings):
    model_config = SettingsConfigDict(env_file=".env", extra="ignore")

    cortex_api_key: str = Field(alias="CORTEX_API_KEY")
    cortex_base_url: str = Field(
        default="https://vertex.claude.gg", alias="CORTEX_BASE_URL"
    )
    cortex_chat_model: str = Field(
        default="gemini-3-flash-preview", alias="CORTEX_CHAT_MODEL"
    )
    cortex_tts_model: str = Field(
        default="gemini-3.1-flash-tts-preview", alias="CORTEX_TTS_MODEL"
    )
    cortex_tts_voice: str = Field(default="Kore", alias="CORTEX_TTS_VOICE")
    cortex_tts_sample_rate: int = Field(default=24000, alias="CORTEX_TTS_SAMPLE_RATE")
    cortex_timeout_seconds: int = Field(default=320, alias="CORTEX_TIMEOUT_SECONDS")
    max_audio_upload_bytes: int = Field(default=1_048_576, alias="MAX_AUDIO_UPLOAD_BYTES")
    max_session_turns: int = Field(default=8, alias="MAX_SESSION_TURNS")


@lru_cache
def get_settings() -> Settings:
    return Settings()
