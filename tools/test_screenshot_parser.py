"""Exercise the existing screenshot tool on C++-generated rows. No serial port opens."""
import io
import runpy
import subprocess
import sys
import tempfile
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

from PIL import Image


def test_capture(executable, newline):
    dump = subprocess.check_output([executable]).splitlines()
    assert len(dump) == 240
    # Simulate logs between complete rows and reads that divide prefixes and pixels.
    stream = io.BytesIO(newline.join(item for row in dump for item in [b"I (123) test: log", row])
                        + newline)

    class SyntheticSerial:
        def reset_input_buffer(self):
            pass

        def write(self, command):
            assert command == b"shot\n"

        def read(self, limit):
            return stream.read(min(127, limit))

    serial = SimpleNamespace(Serial=lambda *args, **kwargs: SyntheticSerial())
    script = Path(__file__).with_name("screenshot.py")
    with tempfile.TemporaryDirectory() as folder:
        output = Path(folder) / "synthetic.png"
        with patch.dict(sys.modules, {"serial": serial}), patch.object(sys, "argv", [str(script), str(output)]):
            runpy.run_path(str(script), run_name="__main__")
        with Image.open(output) as image:
            assert image.size == (320, 240)
            for y in range(240):
                for x in range(320):
                    word = ((y * 320 + x) * 31337) & 65535
                    word = (word >> 8) | ((word & 255) << 8)
                    rgb = ((word >> 11) << 3, ((word >> 5) & 63) << 2, (word & 31) << 3)
                    assert image.getpixel((x, y)) == rgb


if __name__ == "__main__":
    for ending in (b"\n", b"\r\n"):
        test_capture(sys.argv[1], ending)
    print("SHOT rows and all 76,800 PNG pixels matched with LF and CRLF")
