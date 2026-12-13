# loss_relay.py: sits between two peers and drops or delays UDP packets,
# so we can see the engine's timeout-and-resend working.
#
#   peer A  --->  relay (listen port)  --->  peer B (target)
#   peer A  <---  relay                <---  peer B
#
# usage: python sim/loss_relay.py --listen 6000 --target 127.0.0.1:5002 --loss 0.2 --delay 50

import argparse
import heapq
import random
import select
import socket
import time


def run(listen_port, target, loss, delay_ms, stop=None):
    host, port = target.split(":")
    target_addr = (host, int(port))

    # side facing peer A
    front = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    front.bind(("127.0.0.1", listen_port))
    # side facing peer B
    back = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    back.bind(("127.0.0.1", 0))

    client_addr = None
    waiting = []          # (send_time, order, socket, data, address)
    order = 0
    passed = dropped = 0
    last_report = time.time()

    print(f"relay: 127.0.0.1:{listen_port} -> {target}  loss={loss}  delay={delay_ms}ms")

    while stop is None or not stop.is_set():
        ready, _, _ = select.select([front, back], [], [], 0.01)

        for sock in ready:
            try:
                data, addr = sock.recvfrom(65535)
            except ConnectionResetError:
                # Windows reports "port unreachable" this way; just ignore it
                continue
            if sock is front:
                client_addr = addr
                out_sock, out_addr = back, target_addr
            else:
                if client_addr is None:
                    continue
                out_sock, out_addr = front, client_addr

            if random.random() < loss:
                dropped += 1
                continue

            order += 1
            heapq.heappush(waiting, (time.time() + delay_ms / 1000, order, out_sock, data, out_addr))

        # send everything whose delay is over
        now = time.time()
        while waiting and waiting[0][0] <= now:
            _, _, out_sock, data, out_addr = heapq.heappop(waiting)
            out_sock.sendto(data, out_addr)
            passed += 1

        if now - last_report >= 5:
            print(f"passed {passed}  dropped {dropped}")
            last_report = now

    front.close()
    back.close()
    return passed, dropped


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--listen", type=int, required=True, help="port peer A sends to")
    ap.add_argument("--target", required=True, help="host:port of peer B")
    ap.add_argument("--loss", type=float, default=0.1, help="0.1 = drop 10 percent")
    ap.add_argument("--delay", type=int, default=0, help="extra delay in ms")
    ap.add_argument("--seed", type=int, default=None)
    args = ap.parse_args()

    random.seed(args.seed)
    try:
        run(args.listen, args.target, args.loss, args.delay)
    except KeyboardInterrupt:
        print("relay stopped")