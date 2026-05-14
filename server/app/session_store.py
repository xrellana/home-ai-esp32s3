from collections import defaultdict, deque
from dataclasses import dataclass


@dataclass(frozen=True)
class Turn:
    user_summary: str
    assistant_text: str


class SessionStore:
    def __init__(self, max_turns: int) -> None:
        self._max_turns = max_turns
        self._turns: dict[str, deque[Turn]] = defaultdict(lambda: deque(maxlen=max_turns))

    def history_text(self, device_id: str) -> str:
        turns = self._turns[device_id]
        if not turns:
            return "No previous turns."
        lines: list[str] = []
        for turn in turns:
            lines.append(f"User: {turn.user_summary}")
            lines.append(f"Assistant: {turn.assistant_text}")
        return "\n".join(lines)

    def add_turn(self, device_id: str, user_summary: str, assistant_text: str) -> None:
        self._turns[device_id].append(Turn(user_summary=user_summary, assistant_text=assistant_text))
