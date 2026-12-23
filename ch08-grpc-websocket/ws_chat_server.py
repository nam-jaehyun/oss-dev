"""ws_chat_server.py: 접속한 모든 클라이언트에게 메시지를 돌려 보내는 WebSocket 채팅 서버
usage: python ws_chat_server.py [port]   (기본 8765)"""
import asyncio
import json
import sys
from datetime import datetime

from websockets.exceptions import ConnectionClosed
from websockets.asyncio.server import broadcast, serve

clients = set()


def parse_message(raw):
    if not isinstance(raw, str):
        raise ValueError
    data = json.loads(raw)
    if not isinstance(data, dict):
        raise ValueError
    for field, limit in (("user", 40), ("text", 1000)):
        value = data.get(field)
        if not isinstance(value, str) or not value.strip() or len(value) > limit or not value.isprintable():
            raise ValueError
    return data


def format_message(data):
    now = datetime.now().strftime("%H:%M:%S")
    return f"[{now}] {data['user']}: {data['text']}"


async def chat(websocket):                       # 연결 하나마다 실행된다
    clients.add(websocket)
    broadcast(clients, f"[SYSTEM] join, {len(clients)} online")
    try:
        async for raw in websocket:              # 메시지가 올 때마다
            try:
                data = parse_message(raw)
            except (ValueError, RecursionError):
                await websocket.send("[SYSTEM] expected JSON with user and text")
                continue
            broadcast(clients, format_message(data))
    except ConnectionClosed:
        pass
    finally:
        clients.discard(websocket)
        broadcast(clients, f"[SYSTEM] leave, {len(clients)} online")


async def main():
    if len(sys.argv) > 2 or (len(sys.argv) == 2 and not (sys.argv[1].isascii() and sys.argv[1].isdigit() and len(sys.argv[1]) <= 5)):
        sys.exit("expected a port number")
    port = int(sys.argv[1]) if len(sys.argv) > 1 else 8765
    if not 1 <= port <= 65535:
        sys.exit("port must be 1..65535")
    async with serve(chat, "127.0.0.1", port, origins=[None]):
        print(f"chat server on ws://127.0.0.1:{port}", flush=True)
        await asyncio.get_running_loop().create_future()   # 계속 실행


if __name__ == "__main__":
    asyncio.run(main())
