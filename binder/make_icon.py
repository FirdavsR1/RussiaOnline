import struct
from pathlib import Path

OUT = Path(__file__).with_name("icon.ico")


def make_image(size):
    """BGRA top-down: графитовая плитка, красная рамка и белая R."""
    pixels = bytearray(size * size * 4)
    for y in range(size):
        for x in range(size):
            i = (y * size + x) * 4
            # Почти чёрный графит с лёгким вертикальным градиентом.
            r = 17
            g = 17 + y * 5 // max(1, size - 1)
            b = 21 + y * 8 // max(1, size - 1)
            a = 255
            # Скруглённые углы.
            if ((x < 2 and y < 2) or (x < 2 and y >= size - 2)
                    or (x >= size - 2 and y < 2) or (x >= size - 2 and y >= size - 2)):
                a = 0
            # Красная рамка в палитре Majestic Tools.
            if x in (0, size - 1) or y in (0, size - 1):
                r, g, b = 227, 38, 61
            nx, ny = x / size, y / size
            stem = 0.27 <= nx <= 0.39 and 0.19 <= ny <= 0.82
            top = 0.27 <= nx <= 0.62 and 0.19 <= ny <= 0.32
            bowl = 0.57 <= nx <= 0.70 and 0.29 <= ny <= 0.48
            middle = 0.27 <= nx <= 0.62 and 0.45 <= ny <= 0.57
            leg = 0.50 <= nx <= 0.69 and 0.56 <= ny <= 0.80 and (nx - 0.50) >= (ny - 0.56) * 0.40
            if (stem or top or bowl or middle or leg) and a:
                r, g, b = 244, 244, 247
            # Небольшой красный акцент внизу справа.
            if 0.68 <= nx <= 0.80 and 0.70 <= ny <= 0.82 and a:
                r, g, b = 255, 61, 85
            pixels[i:i + 4] = bytes((b, g, r, a))
    return bytes(pixels)


def dib(size, pixels):
    header = struct.pack('<IIIHHIIIIII', 40, size, size * 2, 1, 32, 0,
                         len(pixels), 0, 0, 0, 0)
    rows = [pixels[y * size * 4:(y + 1) * size * 4] for y in range(size)]
    bottom_up = b''.join(reversed(rows))
    mask_stride = ((size + 31) // 32) * 4
    mask = b'\x00' * (mask_stride * size)
    return header + bottom_up + mask


images = []
for icon_size in (16, 32, 48):
    pixels = make_image(icon_size)
    images.append((icon_size, dib(icon_size, pixels)))

entry_count = len(images)
header = struct.pack('<HHH', 0, 1, entry_count)
offset = 6 + 16 * entry_count
entries = b''
payload = b''
for icon_size, data in images:
    entries += struct.pack('<BBBBHHII', icon_size if icon_size < 256 else 0,
                           icon_size if icon_size < 256 else 0, 0, 0, 1, 32,
                           len(data), offset)
    payload += data
    offset += len(data)
OUT.write_bytes(header + entries + payload)
print(OUT)
