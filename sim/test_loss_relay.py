# test_loss_relay.py: checks the relay drops and delays the right amount.
# run: python sim/test_loss_relay.py

import random
import socket
import sys
import threading
import time

sys.path.insert(0, "sim")
from loss_relay import run

ECHO_PORT = 6101
RELAY_PORT = 6100


def echo_server(stop):
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    s.bind(("127.0.0.1", ECHO_PORT))
    s.settimeout(0.05)
    while not stop.is_set():
        try:
            data, addr = s.recvfrom(2048)
            s.sendto(data, addr)
        except (socket.timeout, ConnectionResetError):
            pass
    s.close()


def trial(loss, delay_ms, count):
    stop = threading.Event()
    threading.Thread(target=echo_server, args=(stop,), daemon=True).start()
    threading.Thread(target=run, args=(RELAY_PORT, f"127.0.0.1:{ECHO_PORT}", loss, delay_ms, stop),
                     daemon=True).start()
    time.sleep(0.2)

    c = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    c.settimeout(0.5)
    result = {"got": 0, "first": None}
    start = time.time()

    # read replies while we are still sending, so none pile up and get lost
    def receive():
        while True:
            try:
                c.recvfrom(2048)
            except ConnectionResetError:
                continue
            except socket.timeout:
                break
            result["got"] += 1
            if result["first"] is None:
                result["first"] = time.time() - start

    reader = threading.Thread(target=receive)
    reader.start()
    for i in range(count):
        c.sendto(str(i).encode(), ("127.0.0.1", RELAY_PORT))
        time.sleep(0.001)
    reader.join()
    got, first_reply = result["got"], result["first"]

    c.close()
    stop.set()
    time.sleep(0.2)
    return got, first_reply


random.seed(1)

# no loss, no delay: everything comes back
got, _ = trial(0.0, 0, 200)
assert got == 200, got

# 30% loss each way: about 0.7 * 0.7 = 49% comes back
got, _ = trial(0.3, 0, 1000)
print(f"loss 0.3: {got} of 1000 came back")
assert 400 <= got <= 580, got

# 100 ms delay each way: first reply takes at least 200 ms
got, first = trial(0.0, 100, 20)
print(f"delay 100 ms: first reply after {first * 1000:.0f} ms")
assert got == 20 and first >= 0.19, (got, first)

print("all loss relay tests passed")