"""Build the WaterFX loop from the supplied recording. Requires FFmpeg."""
import array
import math
import subprocess
import sys
import wave

source, destination = sys.argv[1:]
rate = 44100
samples = array.array("h")
samples.frombytes(subprocess.check_output([
    "ffmpeg", "-v", "error", "-i", source, "-ac", "1", "-ar", str(rate),
    "-f", "s16le", "-"
]))
if sys.byteorder != "little":
    samples.byteswap()
take = samples[rate:13 * rate]
overlap = rate // 4
assert len(take) == 12 * rate
output = array.array("h", take[overlap:-overlap])
for i in range(overlap):
    angle = math.pi * i / (2 * (overlap - 1))
    val = round(take[-overlap + i] * math.cos(angle) + take[i] * math.sin(angle))
    output.append(max(-32768, min(32767, val)))
expected = take[overlap] - take[overlap - 1]
assert output[0] - output[-1] == expected
if sys.byteorder != "little":
    output.byteswap()
with wave.open(destination, "wb") as out:
    out.setparams((1, 2, rate, 0, "NONE", "not compressed"))
    out.writeframes(output.tobytes())
