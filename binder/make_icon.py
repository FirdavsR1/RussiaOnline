import struct
from pathlib import Path

OUT = Path(__file__).with_name("icon.ico")

def make_image(size):
    # BGRA pixels, top-down. Dark rounded-ish square with a green lightning bolt.
    pixels = bytearray(size * size * 4)
    for y in range(size):
        for x in range(size):
            i = (y * size + x) * 4
            # background: deep navy with a subtle vertical gradient
            r, g, b, a = 12, 20, 34, 255
            g = min(255, g + y * 30 // max(1, size - 1))
            # rounded corners
            if (x < 2 and y < 2) or (x < 2 and y >= size - 2) or (x >= size - 2 and y < 2) or (x >= size - 2 and y >= size - 2):
                a = 0
            # border
            if x in (0, size - 1) or y in (0, size - 1):
                r, g, b = 55, 214, 156
            # lightning bolt
            nx, ny = x / size, y / size
            bolt = (
                (0.50 <= nx <= 0.68 and 0.12 <= ny <= 0.48)
                or (0.34 <= nx <= 0.66 and 0.42 <= ny <= 0.58)
                or (0.32 <= nx <= 0.52 and 0.54 <= ny <= 0.88)
            )
            if bolt and a:
                r, g, b = 70, 240, 174
            pixels[i:i+4] = bytes((b, g, r, a))
    return bytes(pixels)

def dib(size, pixels):
    # BITMAPINFOHEADER + bottom-up BGRA + AND mask
    header = struct.pack('<IIIHHIIIIII', 40, size, size * 2, 1, 32, 0, len(pixels), 0, 0, 0, 0)
    rows = [pixels[y*size*4:(y+1)*size*4] for y in range(size)]
    bottom_up = b''.join(reversed(rows))
    mask_stride = ((size + 31) // 32) * 4
    mask = b'\x00' * (mask_stride * size)
    return header + bottom_up + mask

images = []
for size in (16, 32, 48):
    pixels = make_image(size)
    images.append((size, dib(size, pixels)))

entry_count = len(images)
header = struct.pack('<HHH', 0, 1, entry_count)
offset = 6 + 16 * entry_count
entries = b''
payload = b''
for size, data in images:
    entries += struct.pack('<BBBBHHII', size if size < 256 else 0, size if size < 256 else 0, 0, 0, 1, 32, len(data), offset)
    payload += data
    offset += len(data)
OUT.write_bytes(header + entries + payload)
print(OUT)
