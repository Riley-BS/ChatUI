#!/usr/bin/env python3
"""TikTok LIVE -> ChatUI bridge.

Connects to a TikTok LIVE stream with the TikTokLive library and sends the
chat messages to the ChatUI Beat Saber mod over a plain TCP socket.

Usage:
    pip install -r requirements.txt
    python tiktok_bridge.py --user @streamer_name

Then set "TikTok Bridge (PC IP:8765)" in the ChatUI mod settings to the
address printed by this script (for example 192.168.1.50:8765).

Protocol: one UTF-8 JSON object per line.
    {"type": "chat", "user": "name", "text": "message"}
    {"type": "event", "text": "name sent Rose x1"}
    {"type": "status", "text": "..."}
"""

import argparse
import asyncio
import json
import socket
import sys

try:
    from TikTokLive import TikTokLiveClient
    from TikTokLive.events import (
        CommentEvent,
        ConnectEvent,
        DisconnectEvent,
        FollowEvent,
        GiftEvent,
        ShareEvent,
    )
except ImportError:
    print("TikTokLive is missing. Install it with: pip install TikTokLive")
    sys.exit(1)


class Bridge:
    def __init__(self) -> None:
        self.clients: set[asyncio.StreamWriter] = set()

    async def handle_client(self, reader: asyncio.StreamReader, writer: asyncio.StreamWriter) -> None:
        peer = writer.get_extra_info("peername")
        print(f"[bridge] mod connected from {peer}", flush=True)
        self.clients.add(writer)
        try:
            while await reader.read(1024):
                pass  # The mod does not send anything.
        except (ConnectionError, asyncio.IncompleteReadError):
            pass
        finally:
            self.clients.discard(writer)
            writer.close()
            print(f"[bridge] mod disconnected from {peer}", flush=True)

    async def broadcast(self, payload: dict) -> None:
        line = (json.dumps(payload, ensure_ascii=False) + "\n").encode("utf-8")
        for writer in list(self.clients):
            try:
                writer.write(line)
                await writer.drain()
            except (ConnectionError, RuntimeError, OSError):
                self.clients.discard(writer)
                try:
                    writer.close()
                except Exception:
                    pass


def display_name(user) -> str:
    if user is None:
        return "TikTok user"
    for attr in ("nickname", "username", "unique_id", "display_id"):
        value = getattr(user, attr, None)
        if value:
            return str(value)
    return "TikTok user"


def local_ip() -> str:
    try:
        sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        try:
            sock.connect(("8.8.8.8", 80))
            return sock.getsockname()[0]
        finally:
            sock.close()
    except OSError:
        return "127.0.0.1"


async def main() -> None:
    parser = argparse.ArgumentParser(description="Send TikTok LIVE chat to the ChatUI Beat Saber mod.")
    parser.add_argument("--user", required=True, help="TikTok @username of the live streamer")
    parser.add_argument("--host", default="0.0.0.0", help="bridge listen address (default: 0.0.0.0)")
    parser.add_argument("--port", type=int, default=8765, help="bridge listen port (default: 8765)")
    parser.add_argument("--events", action="store_true", help="also show gifts, follows and shares")
    args = parser.parse_args()

    unique_id = args.user if args.user.startswith("@") else "@" + args.user

    bridge = Bridge()
    server = await asyncio.start_server(bridge.handle_client, args.host, args.port)
    print(f"[bridge] ChatUI bridge listening on {args.host}:{args.port}", flush=True)
    print(f"[bridge] Set 'TikTok Bridge (PC IP:8765)' in ChatUI to {local_ip()}:{args.port}", flush=True)

    client = TikTokLiveClient(unique_id=unique_id)

    @client.on(ConnectEvent)
    async def on_connect(event: ConnectEvent) -> None:
        print(f"[bridge] connected to TikTok {unique_id}", flush=True)
        await bridge.broadcast({"type": "status", "text": f"TikTok: connected to {unique_id}"})

    @client.on(DisconnectEvent)
    async def on_disconnect(event: DisconnectEvent) -> None:
        print("[bridge] TikTok disconnected", flush=True)
        await bridge.broadcast({"type": "status", "text": "TikTok: stream ended or disconnected"})

    @client.on(CommentEvent)
    async def on_comment(event: CommentEvent) -> None:
        text = getattr(event, "comment", None) or getattr(event, "content", "")
        if not text:
            return
        user = display_name(getattr(event, "user", None))
        print(f"[chat] {user}: {text}", flush=True)
        await bridge.broadcast({"type": "chat", "user": user, "text": str(text)})

    @client.on(GiftEvent)
    async def on_gift(event: GiftEvent) -> None:
        if not args.events or getattr(event, "streaking", False):
            return
        user = display_name(getattr(event, "user", None))
        gift = getattr(event, "gift", None)
        gift_name = getattr(gift, "name", None) or "a gift"
        count = getattr(event, "repeat_count", 1) or 1
        text = f"{user} sent {gift_name} x{count}"
        print(f"[event] {text}", flush=True)
        await bridge.broadcast({"type": "event", "text": text})

    @client.on(FollowEvent)
    async def on_follow(event: FollowEvent) -> None:
        if not args.events:
            return
        user = display_name(getattr(event, "user", None))
        text = f"{user} followed"
        print(f"[event] {text}", flush=True)
        await bridge.broadcast({"type": "event", "text": text})

    @client.on(ShareEvent)
    async def on_share(event: ShareEvent) -> None:
        if not args.events:
            return
        user = display_name(getattr(event, "user", None))
        text = f"{user} shared the live"
        print(f"[event] {text}", flush=True)
        await bridge.broadcast({"type": "event", "text": text})

    async def run_tiktok() -> None:
        while True:
            try:
                task = await client.start()
                await task
            except asyncio.CancelledError:
                raise
            except Exception as exc:  # TikTokLive raises when TikTok refuses or drops the connection.
                print(f"[bridge] TikTok connection error: {exc}", flush=True)
                await bridge.broadcast({"type": "status", "text": "TikTok: connection error, retrying..."})
            await asyncio.sleep(5)

    tiktok_task = asyncio.create_task(run_tiktok())
    try:
        async with server:
            await server.serve_forever()
    finally:
        tiktok_task.cancel()
        try:
            await client.disconnect()
        except Exception:
            pass


if __name__ == "__main__":
    try:
        asyncio.run(main())
    except KeyboardInterrupt:
        print("\n[bridge] stopped")
