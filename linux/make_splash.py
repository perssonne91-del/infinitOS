import math
import struct
import sys
import zlib

W, H = 1024, 768
pixels = bytearray(W * H * 3)


def blend(x, y, color):
    if not (0 <= x < W and 0 <= y < H):
        return
    alpha = color[3] if len(color) == 4 else 255
    index = (y * W + x) * 3
    for channel in range(3):
        pixels[index + channel] = (color[channel] * alpha + pixels[index + channel] * (255 - alpha)) // 255


def rect(x, y, width, height, color):
    for yy in range(max(0, y), min(H, y + height)):
        for xx in range(max(0, x), min(W, x + width)):
            blend(xx, yy, color)


def rounded_rect(x, y, width, height, radius, color):
    for yy in range(height):
        for xx in range(width):
            dx = max(radius - xx, xx - (width - radius) + 1, 0)
            dy = max(radius - yy, yy - (height - radius) + 1, 0)
            if dx * dx + dy * dy <= radius * radius:
                blend(x + xx, y + yy, color)


def ring(cx, cy, radius, thickness, color):
    inner = radius - thickness
    for yy in range(cy - radius, cy + radius + 1):
        for xx in range(cx - radius, cx + radius + 1):
            distance = math.sqrt((xx - cx) ** 2 + (yy - cy) ** 2)
            if inner <= distance <= radius:
                blend(xx, yy, color)


FONT = {
    'i': ['00100', '00000', '01100', '00100', '00100', '00100', '01110'],
    'n': ['00000', '00000', '11010', '10101', '10001', '10001', '10001'],
    'f': ['00110', '01001', '01000', '11100', '01000', '01000', '01000'],
    't': ['01000', '01000', '11100', '01000', '01000', '01001', '00110'],
    'O': ['01110', '10001', '10001', '10001', '10001', '10001', '01110'],
    'S': ['01111', '10000', '10000', '01110', '00001', '00001', '11110'],
    'b': ['10000', '10000', '10110', '11001', '10001', '11001', '10110'],
    'e': ['00000', '00000', '01110', '10001', '11111', '10000', '01111'],
    'y': ['00000', '00000', '10001', '10001', '10001', '01111', '00001'],
    'o': ['00000', '00000', '01110', '10001', '10001', '10001', '01110'],
    'd': ['00001', '00001', '01101', '10011', '10001', '10011', '01101'],
    'l': ['01100', '00100', '00100', '00100', '00100', '00100', '01110'],
    'm': ['00000', '00000', '11010', '10101', '10101', '10101', '10101'],
    ' ': ['00000'] * 7,
}


def text_width(value, scale):
    return len(value) * 6 * scale - scale


def draw_text(value, center_x, y, scale, color):
    x = center_x - text_width(value, scale) // 2
    for char in value:
        glyph = FONT[char]
        for row in range(7):
            for column in range(5):
                if glyph[row][column] == '1':
                    rect(x + column * scale, y + row * scale, scale, scale, color)
        x += 6 * scale


for y in range(H):
    vertical = y / (H - 1)
    for x in range(W):
        horizontal = x / (W - 1)
        glow_a = max(0.0, 1.0 - (((horizontal - 0.18) ** 2 + (vertical - 0.28) ** 2) * 5.0))
        glow_b = max(0.0, 1.0 - (((horizontal - 0.82) ** 2 + (vertical - 0.72) ** 2) * 4.0))
        red = int(7 + 24 * vertical + 24 * glow_a + 18 * glow_b)
        green = int(13 + 38 * vertical + 55 * glow_a + 24 * glow_b)
        blue = int(42 + 105 * vertical + 105 * glow_a + 85 * glow_b)
        index = (y * W + x) * 3
        pixels[index:index + 3] = bytes((min(red, 255), min(green, 255), min(blue, 255)))

rounded_rect(150, 105, 724, 550, 42, (160, 205, 255, 22))
rounded_rect(154, 109, 716, 542, 38, (210, 235, 255, 18))
ring(462, 270, 76, 18, (225, 248, 255, 235))
ring(562, 270, 76, 18, (115, 211, 255, 235))
rounded_rect(350, 382, 324, 4, 2, (150, 220, 255, 130))
draw_text('infinitOS', W // 2, 420, 9, (245, 251, 255, 255))
draw_text('beyond limit', W // 2, 525, 4, (175, 224, 255, 255))

raw = b''.join(b'\x00' + pixels[y * W * 3:(y + 1) * W * 3] for y in range(H))


def chunk(kind, data):
    return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data) & 0xffffffff)


png = b'\x89PNG\r\n\x1a\n'
png += chunk(b'IHDR', struct.pack('>IIBBBBB', W, H, 8, 2, 0, 0, 0))
png += chunk(b'IDAT', zlib.compress(raw, 9))
png += chunk(b'IEND', b'')
with open(sys.argv[1], 'wb') as output:
    output.write(png)
