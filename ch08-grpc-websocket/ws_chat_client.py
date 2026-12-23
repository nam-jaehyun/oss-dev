"""ws_chat_client.py: 표준 입력 한 줄을 메시지 하나로 보내고, 받은 메시지를 출력한다
usage: python ws_chat_client.py NAME [url]   (기본 ws://127.0.0.1:8765)"""
import asyncio
import json
import sys
import re

from websockets.asyncio.client import connect


async def send_lines(ws, name):
    loop = asyncio.get_running_loop()
    while True:
        line = await loop.run_in_executor(None, sys.stdin.readline)
        if not line:                             # 입력 끝(Ctrl+D)이면 종료
            break
        await ws.send(json.dumps({"user": name, "text": line.rstrip("\n")}))
    await ws.close()


async def receive(ws):
    async for message in ws:                     # 서버가 보낼 때마다 도착
        print(message, flush=True)


async def main():
    name = sys.argv[1] if len(sys.argv) > 1 else "guest"
    url = sys.argv[2] if len(sys.argv) > 2 else "ws://127.0.0.1:8765"
    match = re.fullmatch(r"ws://127\.0\.0\.1:([0-9]{1,5})/?", url)
    if not match or not 1 <= int(match.group(1)) <= 65535 or len(sys.argv) > 3:
        sys.exit("use ws://127.0.0.1:PORT")
    if not name.strip() or not name.isprintable() or len(name) > 40:
        sys.exit("use a printable name (1..40 characters)")
    async with connect(url, proxy=None) as ws:
        await asyncio.gather(send_lines(ws, name), receive(ws))


if __name__ == "__main__":
    asyncio.run(main())
