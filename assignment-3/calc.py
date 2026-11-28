"""All numbers used in the Assignment 3 report. Run: python3 calc.py"""
from math import log, log2, ceil, comb, e

Ns = [200, 5000, 100000]
out = {}

def p(*a):
    print(*a)

# ---------------- F1 ----------------
p("== F1 Peer discovery ==")
T = 1800  # tracker announce interval (s)
for N in Ns:
    p(f"tracker load N={N}: {N/T:.2f} req/s ; tracker list size compact 6B: {N*6/1000:.1f} KB")
k, alpha = 20, 3
for N in Ns:
    H = log2(N)
    p(f"kad N={N}: log2={H:.2f} ln={log(N):.3f} msgs 2aH={2*alpha*H:.1f} contacts kH={k*H:.1f} frac={k*H/(N-1)*100:.1f}%")
d, h = 4, 7
reach = d*((d-1)**h - 1)//(d-2)
p("flood max reach TTL7:", reach)
for N in Ns:
    cov = min(1, reach/N)
    # smallest TTL for full coverage
    hh = 1
    while d*((d-1)**hh - 1)/(d-2) < N:
        hh += 1
    p(f"flood N={N}: coverage {cov*100:.1f}% ; msgs w/ dup suppression d+(N-1)(d-1)={d+(N-1)*(d-1)} ; TTL needed {hh} reach {d*((d-1)**hh-1)//(d-2)} ; log3((N+2)/2)={log((N+2)/2,3):.2f}")
p("TTL4 reach", d*((d-1)**4-1)//(d-2))

# ---------------- F2 ----------------
p("\n== F2 Chat ==")
L = 200          # chat payload bytes
dprop = 0.050    # one-way delay s
R_up = 1.25e6    # peer uplink 10 Mbps in B/s
R_srv = 125e6    # server 1 Gbps in B/s
D = 6
for N in Ns:
    srv_eg = (N-1)*L
    p(f"N={N}: relay total msgs {N}, server egress {srv_eg/1e3:.1f} KB, srv serialize {srv_eg/R_srv*1e3:.2f} ms, srv max msgs/s {R_srv/srv_eg:.1f}")
    ser = (N-1)*L/R_up
    p(f"      mesh sender msgs {N-1}, egress {srv_eg/1e3:.1f} KB, serialize {ser*1e3:.1f} ms, delay last copy {(ser+dprop)*1e3:.1f} ms, max msgs/s {R_up/srv_eg:.2f}")
    hops = ceil(log(N, D-1))
    total = 1 + (N-1)*(D-1)
    p(f"      pubsub log5 N={log(N,D-1):.2f} -> {hops} hops, delay {hops*dprop*1e3:.0f} ms, total transmissions ~{D + (N-1)*(D-1)} ({(D+(N-1)*(D-1))/(N-1):.2f}x useful), per-peer egress {(D-1)*L} B (publisher {D*L} B)")

# ---------------- F3 ----------------
p("\n== F3 Reliable transfer ==")
R = 10e6; RTT = 0.1; MSS = 1200; ploss = 0.01
BDP = R*RTT/8
W = BDP/MSS
p(f"BDP {BDP:.0f} B = {W:.1f} packets -> W={ceil(W)}")
sw = MSS/RTT
p(f"stop-and-wait throughput {sw/1e3:.1f} KB/s = {sw*8/1e3:.0f} kbps = {sw*8/R*100:.2f}% util")
Wc = ceil(W)
p(f"P(>=1 loss in window of {Wc}) = {1-(1-ploss)**Wc:.4f}")
p(f"expected losses per window SR: {Wc*ploss:.2f}")
for N in Ns:
    p(f"N={N}: buffer for connections to all N-1 peers: {(N-1)*BDP/1e6:.1f} MB ; 50 neighbours: {50*BDP/1e6:.2f} MB")
p("handshake TCP+TLS1.3 = 2 RTT =", 2*RTT*1e3, "ms ; QUIC 1 RTT =", RTT*1e3, "ms")
for N in Ns:
    p(f"N={N}: setup to 50 neighbours: no extra; joins per hour at 10% churn {0.1*N:.0f} -> handshake time saved/hour {0.1*N*50*RTT/3600:.2f} conn-hours")

# ---------------- F4 ----------------
p("\n== F4 Storage ==")
F_total = 10e9  # 10 GB corpus
chunk = 1e6
nchunks = F_total/chunk
r = 3
pf = 0.10
for N in Ns:
    p(f"N={N}: full copy per peer 10 GB, total {N*10/1000:.1f} TB ; r=3 per peer {r*F_total/N/1e6:.3f} MB ; repair per departure {r*F_total/N/1e6:.3f} MB, time at 10 Mbps {r*F_total/N/R_up:.2f} s ; hourly repair at 10% churn {0.1*N*r*F_total/N/1e9:.1f} GB")
p(f"chunks {nchunks:.0f}; P(chunk lost) r=3 {pf**3:.4f} -> {nchunks*pf**3:.0f} chunks ; r=2 {pf**2:.3f} -> {nchunks*pf**2:.0f}")
def rs_loss(k, m, q):
    n = k+m
    return sum(comb(n, j)*q**j*(1-q)**(n-j) for j in range(m+1, n+1))
for q in (0.10, 0.01):
    p(f"q={q}: r=3 loss {q**3:.2e} ; RS(10,4) loss {rs_loss(10,4,q):.3e} ; overhead r3 3.0x RS 1.4x")
p("location table 10000 chunks x 3 x 4B =", nchunks*3*4/1e3, "KB")

# ---------------- F5 ----------------
p("\n== F5 Download ==")
S = 200; K = 800; us = [20, 15, 10, 4, 1]
M = len(us)
ts = [S/M/u for u in us]
p("static times", [round(t, 2) for t in ts], "T =", max(ts), "throughput", S/max(ts), "MB/s", f"{S/max(ts)/sum(us)*100:.0f}% of capacity")
Tdyn = S/sum(us)
p("dynamic T", Tdyn, "speedup", max(ts)/Tdyn, "chunks per source", [u/sum(us)*K for u in us])
# failure: source 3 (10 MB/s) crashes at t=2s
tf = 2.0; rto = 1.0
got = sum(us)*tf
rem = S - got
p(f"dynamic failure at t=2: downloaded {got} MB, remaining {rem} MB at {sum(us)-10} MB/s -> T={tf+rem/(sum(us)-10):.2f} s")
done3 = 10*tf
p(f"static failure: src3 delivered {done3} MB of 40; detect at t={tf+rto}; remaining {40-done3} MB split over idle sources 1+2 ({us[0]+us[1]} MB/s) -> range done at {tf+rto+(40-done3)/(us[0]+us[1]):.2f} s; overall still {max(ts)} s")
miss = (1-1/K)**K
p(f"random missing fraction {miss:.4f} -> {K*miss:.1f} chunks ; in-order each leecher has 1..{K//5} -> missing {K-K//5} ({(K-K//5)/K*100:.0f}%)")
for N in Ns:
    p(f"N={N}: HAVE to all peers per download {K*(N-1):,} ; to 50 neighbours {K*min(50,N-1):,}")

# ---------------- Part B ----------------
p("\n== Part B (N=1000) ==")
N = 1000
p("all-to-all heartbeat msgs/s", N*(N-1), " SWIM ping+ack", 2*N)
p("SWIM expected periods to first detection e/(e-1) =", round(e/(e-1), 3), "; P(picked in a period) =", round(1-(1-1/(N-1))**(N-1), 4))
p("member table 15 B/entry:", N*15/1e3, "KB")
wire = 200+28+28
p(f"chat wire size {wire} B; mesh copies {N-1}; bytes {(N-1)*wire/1e3:.1f} KB; at 100 Mbps {(N-1)*wire/12.5e6*1e3:.1f} ms ; ACK packets total {2*(N-1)}")
files = N*2; fsize = 2*1024*1024; csz = 64*1024
cpf = fsize//csz
p(f"chunks/file {cpf}; total chunks {files*cpf}; copies R=2 {files*cpf*2}; per peer {files*cpf*2/N} copies = {files*cpf*2/N*csz/1024/1024} MiB; corpus {files*fsize/1024**3:.2f} GiB")
p("blocks per chunk", csz//1024, "; CHUNK_DATA datagram size", 28 + 32 + 4 + 2 + 2 + 1024, "B")
# JOIN_ACK: 1400 B datagram - 28 B header = 1372 B payload; 4 B fixed fields; 14 B per peer entry
per_dgram = (1400 - 28 - 4) // 14
p("JOIN_ACK entries per datagram", per_dgram, "; datagrams for", N - 1, "peers:", ceil((N - 1) / per_dgram))
# MANIFEST_ANNOUNCE for a 2 MiB file: 32 + 2 + 64 (name) + 8 + 4 + 4 + 2 + 2 fixed + 32 hashes x 32 B
p("MANIFEST_ANNOUNCE payload for 2 MiB file", 32 + 2 + 64 + 8 + 4 + 4 + 2 + 2 + cpf * 32, "B (limit 1372 B)")
p("full-mesh chat at 100 Mbps: copies per second limit", round(12.5e6 / ((N - 1) * wire), 1))
p("worst-case window buffer 1000 peers x3 ch x32 x1400 B =", N*3*32*1400/1e6, "MB ; 2-source download 2x32x1400 =", 2*32*1400/1e3, "KB")
p("RS ref check q=0.1:", rs_loss(10,4,0.1))
