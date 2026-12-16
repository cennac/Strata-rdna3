"""Check two PNGs separately and in reverse order on the local Qwen4 test server."""
import base64
import io
import json
import re
import time
import urllib.request

from PIL import Image, ImageDraw, ImageFont


def picture(code, color, count):
    image = Image.new("RGB", (640, 384), "white")
    draw = ImageDraw.Draw(image)
    font = ImageFont.truetype("DejaVuSans-Bold.ttf", 96)
    draw.text((320, 97), code, fill="black", anchor="mm", font=font)
    for i in range(count):
        x = 320 + (2 * i - count + 1) * 75
        draw.ellipse((x - 56, 206, x + 56, 318), fill=color)
    data = io.BytesIO()
    image.save(data, format="PNG")
    url = "data:image/png;base64," + base64.b64encode(data.getvalue()).decode()
    return {"type": "image_url", "image_url": {"url": url}}


def check(images, expected):
    prompt = "按图片顺序逐张读出图片上的编号、圆形颜色和圆形数量。只输出每张图的三个值，每行一张图。"
    body = dict(model="qwen4-35b-a3b-ud-q4_k_m", temperature=0, max_tokens=100,
                reasoning_effort="none", messages=[dict(role="user", content=images + [dict(type="text", text=prompt)])])
    request = urllib.request.Request("http://127.0.0.1:8101/v1/chat/completions",
                                     json.dumps(body).encode(), {"Content-Type": "application/json"})
    start = time.monotonic()
    with urllib.request.urlopen(request, timeout=100) as response:
        answer = json.load(response)["choices"][0]["message"]["content"]
    print(round(time.monotonic() - start, 3), answer)
    rows = [line for line in answer.splitlines() if line.strip()]
    if len(rows) != len(expected) or any(not re.search(p, line) for p, line in zip(expected, rows)):
        raise ValueError("Unexpected code, color, count or order")


if __name__ == "__main__":
    a, b = picture("K739", "red", 3), picture("M482", "blue", 2)
    red, blue = r"K739.*红.*[3三]", r"M482.*蓝.*[2二两]"
    check([a], [red])
    check([b], [blue])
    check([b, a], [blue, red])
