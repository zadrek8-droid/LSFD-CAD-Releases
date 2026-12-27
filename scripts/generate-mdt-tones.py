"""Create short, original procedural equipment tones as mono PCM WAV."""
from pathlib import Path
import math
import struct
import wave

OUTPUT = Path(__file__).resolve().parents[1] / "client" / "resources" / "MDT" / "Audio"
RATE = 24000

# Frequency in Hz and duration in ms, including any silent separator.
TONES = {
    "power_on": [(540, 48), (0, 10), (800, 54)],
    "power_off": [(690, 45), (430, 75)],
    "button": [(910, 26)],
    "tab": [(660, 31), (820, 31)],
    "select": [(710, 50)],
    "status": [(680, 38), (0, 15), (1030, 55)],
    "error": [(365, 62), (0, 22), (315, 67)],
    "dispatch": [(620, 82), (0, 28), (620, 82), (885, 108)],
    "dispatch_ack": [(890, 42), (1240, 70)],
    "navigation": [(540, 47), (740, 85)],
    "recalculation": [(780, 34), (0, 19), (630, 44)],
    "arrival": [(620, 49), (790, 55), (1080, 80)],
    "offline": [(650, 45), (460, 55), (0, 15), (300, 67)],
    "online": [(460, 42), (690, 48), (980, 56)],
}


def samples(parts):
    for frequency, duration in parts:
        count = RATE * duration // 1000
        for index in range(count):
            attack = min(1.0, index / (RATE * 0.004))
            release = min(1.0, (count - index - 1) / (RATE * 0.012))
            phase = math.tau * frequency * index / RATE
            signal = (0.92 * math.sin(phase) + 0.08 * math.sin(phase * 2))
            yield int(9000 * attack * release * signal)


def main():
    OUTPUT.mkdir(parents=True, exist_ok=True)
    for name, parts in TONES.items():
        audio = b"".join(struct.pack("<h", value) for value in samples(parts))
        with wave.open(str(OUTPUT / (name + ".wav")), "wb") as target:
            target.setparams((1, 2, RATE, 0, "NONE", "not compressed"))
            target.writeframes(audio)


if __name__ == "__main__":
    main()
