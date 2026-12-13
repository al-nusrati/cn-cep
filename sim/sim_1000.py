# sim_1000.py: 1000-peer numbers and simulations on dummy data, for the report.
# run:  python sim/sim_1000.py
# out:  sim/results/results.txt, sim/results/heartbeats.png, sim/results/loss.png

import math
import os
import random

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

N = 1000                 # peers
PAYLOAD = 1372           # max payload per packet (1400 - 28 header)
ENTRY = 19               # one member in the T_MEMBERS list: id 4 + ip 4 + port 2 + name length 1 + name (about 8)
CHAT_PACKET = 256        # bytes of one chat packet
LINK = 100e6             # 100 Mbps
RTO = 0.2                # resend timeout, seconds (reliable.hpp RTO_MS)
MAX_TRIES = 10           # after 10 sends with no ACK the peer is declared dead (reliable.hpp)
CHUNK = 64 * 1024
SHARED_PER_PEER = 4 * 1024 * 1024   # dummy: every peer shares one 4 MiB file
COPIES = 2

OUT = os.path.join(os.path.dirname(__file__), "results")
os.makedirs(OUT, exist_ok=True)
random.seed(7)
lines = []


def say(text=""):
    print(text)
    lines.append(text)


# 1. formulas -----------------------------------------------------------
say(f"== 1000-peer numbers (N = {N}) ==")
say(f"heartbeats, everyone to everyone : {N * (N - 1):,} messages/s")
say(f"heartbeats, SWIM (1 ping + 1 ack): {2 * N:,} messages/s")
say(f"member list sent to a newcomer   : {math.ceil(N * ENTRY / PAYLOAD)} packets")
fanout = (N - 1) * CHAT_PACKET
say(f"one group message to {N - 1} peers   : {fanout:,} bytes, "
    f"{fanout * 8 / LINK * 1000:.1f} ms at 100 Mbps")
chunks_total = N * SHARED_PER_PEER // CHUNK * COPIES
per_peer = chunks_total / N
say(f"storage, 4 MiB shared per peer   : {per_peer:.0f} chunks = "
    f"{per_peer * CHUNK / 1024 / 1024:.0f} MiB kept per peer")
say()


# 2. group message under loss --------------------------------------------
# Each of the 999 receivers must ACK. A try works only if the data AND
# the ACK both get through; otherwise the sender resends after RTO.
# Like the engine, we stop after MAX_TRIES; that receiver is then
# (wrongly) declared dead with reason "no answer".
def send_group_message(loss):
    packets, worst, gave_up = 0, 0, 0
    for _ in range(N - 1):
        tries = 1
        while random.random() < loss or random.random() < loss:
            if tries == MAX_TRIES:
                gave_up += 1
                break
            tries += 1
        packets += tries
        worst = max(worst, tries)
    return packets, worst, gave_up


say(f"== group message to {N - 1} peers, resend on timeout, give up after {MAX_TRIES} tries (20 runs each) ==")
say("loss   data packets   worst tries   wrongly dead   time to reach everyone")
loss_rates = [0.0, 0.05, 0.1, 0.2, 0.3]
avg_packets = []
for loss in loss_rates:
    runs = [send_group_message(loss) for _ in range(20)]
    packets = sum(r[0] for r in runs) / len(runs)
    worst = max(r[1] for r in runs)
    dead = sum(r[2] for r in runs) / len(runs)
    avg_packets.append(packets)
    say(f"{loss:4.0%}   {packets:12.0f}   {worst:11d}   {dead:12.2f}   {(worst - 1) * RTO * 1000:6.0f} ms + one trip")
say()


# 3. SWIM failure detection ----------------------------------------------
# Every second, every peer pings one random other peer.
# A dead peer is noticed in the first second that somebody pings it.
def seconds_to_notice():
    seconds = 0
    while True:
        seconds += 1
        for _ in range(N - 1):
            if random.randrange(N - 1) == 0:
                return seconds


times = [seconds_to_notice() for _ in range(500)]
give_up = MAX_TRIES * RTO
say("== SWIM: how fast a dead peer is noticed (500 runs) ==")
say(f"first ping reaches it after: average {sum(times) / len(times):.2f} s, worst {max(times)} s "
    f"(theory: 1 / (1 - 1/e) = {1 / (1 - math.exp(-1)):.2f} s)")
say(f"then {MAX_TRIES} tries x {RTO * 1000:.0f} ms = {give_up:.1f} s with no ACK -> declared dead")
say(f"total: about {sum(times) / len(times) + give_up:.1f} s on average")

with open(os.path.join(OUT, "results.txt"), "w") as f:
    f.write("\n".join(lines) + "\n")


# charts ------------------------------------------------------------------
sizes = [4, 10, 50, 100, 250, 500, 1000]
plt.figure(figsize=(6, 4))
plt.plot(sizes, [n * (n - 1) for n in sizes], marker="o", label="everyone to everyone")
plt.plot(sizes, [2 * n for n in sizes], marker="o", label="SWIM")
plt.yscale("log")
plt.xlabel("peers")
plt.ylabel("heartbeat messages per second")
plt.title("Membership traffic")
plt.legend()
plt.grid(True, alpha=0.3)
plt.tight_layout()
plt.savefig(os.path.join(OUT, "heartbeats.png"), dpi=150)

plt.figure(figsize=(6, 4))
plt.plot([l * 100 for l in loss_rates], avg_packets, marker="o")
plt.xlabel("packet loss (%)")
plt.ylabel("data packets for one group message")
plt.title("Group message to 999 peers with resend on timeout")
plt.grid(True, alpha=0.3)
plt.tight_layout()
plt.savefig(os.path.join(OUT, "loss.png"), dpi=150)

print("saved sim/results/results.txt, heartbeats.png, loss.png")