# P2P Chat and File Sharing over Reliable UDP



A serverless, WhatsApp-like group chat with direct messages, plus BitTorrent-like file sharing, built on **our own reliable protocol over UDP** using **BSD sockets**. Every computer runs the same program (a *peer*); there is no server. A C++ engine does all the networking, and a JavaFX desktop app gives it a real user interface.

| Member | GitHub | Part |
|---|---|---|
| Jawad Ahmed | [@al-nusrati](https://github.com/al-nusrati) | Engine: sockets, reliability, membership, chat, file transfer, JSON bridge |
| Faryal Malik | [@fari2com](https://github.com/fari2com) | Storage: chunking, SHA-256, rendezvous placement, manifest, 1000-peer test |
| Maryam Sarfraz | [@Maryam-Sarfraz-nust](https://github.com/Maryam-Sarfraz-nust) | App: JavaFX GUI, engine bridge, fake engine |
| Muhammad Shaban Gondal | [@Shabanyo7](https://github.com/Shabanyo7) | Simulation and demo tools: Wireshark dissector, loss relay, 1000-peer numbers |

---

## Contents

1. [Features](#features)
2. [Requirements and how we met them](#requirements-and-how-we-met-them)
3. [Architecture](#architecture)
4. [Repository layout](#repository-layout)
5. [Build and run](#build-and-run)
6. [The protocol](#the-protocol)
7. [How it works](#how-it-works)
8. [Simulation and demo tools](#simulation-and-demo-tools)
9. [Tests and results](#tests-and-results)
10. [Design decisions](#design-decisions)
11. [Known limitations](#known-limitations)
12. [Credits](#credits)

---

## Features

- **Group chat and direct messages**, with *sent* and *delivered* status, timestamps and unread counters.
- **No server.** Join through any running peer. Peers that quit or crash are detected automatically.
- **File sharing.** A file is cut into 64 KiB chunks, every chunk is checked with SHA-256, and each chunk is stored on 2 peers chosen by rendezvous hashing.
- **Download with failover.** If a peer that holds chunks disappears mid-download, the download switches to another copy and still finishes. The whole file is verified with SHA-256 at the end.
- **Late joiners** see files that were shared before they joined.
- **Desktop app** (JavaFX) with Chat and Files tabs. It can also run against a fake engine for UI testing.
- **Tools** for the demo: Wireshark dissector, packet-loss relay, scripts to start and kill peers, and a 1000-peer analysis with charts.

## Requirements and how we met them

| Requirement | Our solution |
|---|---|
| BSD sockets | `socket(AF_INET, SOCK_DGRAM, 0)`, `bind`, `sendto`, `recvfrom`, `select`, `getsockname`, `closesocket`. The same code runs on Winsock 2 (Windows) and POSIX (Linux). See `src/net/udp.cpp`. |
| Reliable data transfer over UDP | Sequence number per channel, an ACK for every data packet, resend after 200 ms, give up after 10 tries, duplicates dropped but ACKed again. See `src/net/reliable.cpp`. |
| Loss detected only by timeouts | No NAKs and no fast retransmit. Only "no ACK within the RTO" triggers a resend. |
| No congestion control | Fixed limits only: at most 64 file pieces in flight, 4 chunk requests at a time. Nothing adapts to loss. |
| One reused receive buffer | A single buffer is created once in `Engine::run` and passed to every `recvfrom`. |
| WhatsApp-like chat with DMs | Group message = one reliable packet to each member; DM = one packet to one member. |
| BitTorrent-like file sharing over UDP (no HTTP/QUIC) | Chunks, SHA-256, replicated placement, multi-source download with failover, all on our own UDP protocol. |
| Must apply to 1000 peers (dummy data) | Member list fits 1000 peers in 14 packets; constant ping load per peer; placement and network numbers computed for 1000 peers (`tests/test_placement_1000.cpp`, `sim/sim_1000.py`). |
| A real app, not a CLI | JavaFX app in `app/`. |

## Architecture

```
            Laptop A                                        Laptop B
 +----------------------------------+          +----------------------------------+
 |  JavaFX app (app/)               |          |  JavaFX app                      |
 |  MainApp, ChatView, FilesView    |          |                                  |
 |  EngineBridge                    |          |                                  |
 |      | stdin: {"cmd": ...}       |          |                                  |
 |      v          ^ stdout: events |          |                                  |
 |  peer.exe (C++ engine, src/)     |          |  peer.exe                        |
 |  Engine -> Membership, Chat,     |          |                                  |
 |            Files, Storage        |          |                                  |
 |  Reliable (seq, ACK, resend)     |          |                                  |
 |  Packet (28-byte header, CRC32)  |          |                                  |
 |  UdpSocket (one UDP socket) <==========UDP==========>  UdpSocket               |
 +----------------------------------+          +----------------------------------+
```

- The **engine** (`peer.exe`) owns the one UDP socket and runs a single-threaded event loop: wait with `select` (20 ms), read packets, run timers (resend, ping, chunk requests), and send file pieces.
- The **app** starts the engine as a child process. Commands go to the engine's stdin and events come back on its stdout, one JSON object per line. Logs go to stderr. The full contract is in [`docs/app-engine-protocol.md`](docs/app-engine-protocol.md).

## Repository layout

```
cn-cep/
├── CMakeLists.txt            engine library, peer executable, 14 test programs
├── setup.ps1                 one-time setup on a new Windows computer
├── requirements.txt          Python packages for sim/
├── src/
│   ├── main.cpp              command line (--name --port --join), runs the Engine
│   ├── common/               bytes (big-endian writer/reader), crc32
│   ├── protocol/             packet: 28-byte header pack/unpack with checks
│   ├── net/                  udp (BSD/Winsock socket), reliable (ACK, timeout, resend)
│   ├── core/                 engine (event loop, commands, chat, share, download),
│   │                         membership, chat, blob (pieces + assembler), files
│   ├── storage/              chunker, hash (SHA-256), placement (rendezvous), manifest
│   └── app/                  json (parse commands, build events)
├── tests/                    one test program per module (test_*.cpp)
├── third_party/picosha2.h    SHA-256 (MIT licence)
├── app/                      JavaFX app (Maven): MainApp, ChatView, FilesView,
│                             Message, EngineBridge, FakeEngine
├── sim/                      Wireshark dissector, loss relay, peer scripts,
│                             1000-peer analysis and its results
├── docs/
│   ├── app-engine-protocol.md   JSON commands and events
│   └── demo.md                  live demo plan
└── assignment-3/             CN Assignment 3: protocol study and message sequences (design basis)
```

## Build and run

### Quick setup on a new Windows computer

After `git clone`, run once from the repo folder:

```powershell
powershell -ExecutionPolicy Bypass -File .\setup.ps1
```

`setup.ps1` installs whatever is missing (MSYS2 with g++/CMake/Ninja, JDK 21, Maven 3.9.9, Python packages from `requirements.txt`), builds the engine, runs the 14 tests and compiles the app. Run it in an **administrator** PowerShell to also add the firewall rule needed for two computers. Use `-NoInstall` to only check and build. Afterwards open a new terminal so the PATH changes apply.

The app's libraries (JavaFX 21.0.5, Gson 2.13.1) are pinned in `app/pom.xml`, and the engine needs no libraries (PicoSHA2 is in `third_party/`). On Windows `peer.exe` is linked statically, so it also runs on a computer without MSYS2.

### Prerequisites

| Tool | Version used | Notes |
|---|---|---|
| C++ compiler | g++ (MSYS2 UCRT64 on Windows) | C++20 |
| CMake + Ninja | CMake ≥ 3.20 | |
| JDK | 21 | for the app |
| Maven | 3.9 | downloads JavaFX 21.0.5 and Gson 2.13.1 |
| Python | 3.12 | only for `sim/`; `pip install -r requirements.txt` |
| Wireshark | 4.x with Npcap loopback capture | only for the dissector |

On Windows, install MSYS2 and then, in the *MSYS2 UCRT64* shell:

```
pacman -S mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja
```

Then add `C:\msys64\ucrt64\bin` to your PATH.

### Build the engine and run the tests

```powershell
cmake -S . -B build -G Ninja
cmake --build build
Get-ChildItem build\test_*.exe | ForEach-Object { & $_.FullName }
```

On Linux the test loop is `for t in build/test_*; do $t; done`. Without a build type the project compiles with `-O2` but keeps `assert` on, so the tests still check everything.

### Run the app

```powershell
cd app
mvn javafx:run
```

The start dialog asks for:

- a **name**
- a **port** (5001, 5002, ...)
- a **Join** address of any running peer (`ip:port`). Leave it empty for the first peer.
- a **Fake engine** box, for testing the UI without networking.

The app finds the engine at `../build/peer.exe`. To run several peers on one computer, start the app several times with different ports. Every peer after the first joins `127.0.0.1:5001`.

### Run the engine alone (JSON over stdin)

```powershell
.\build\peer.exe --name a --port 5001
.\build\peer.exe --name b --port 5002 --join 127.0.0.1:5001
```

Type commands as single JSON lines:

```json
{"cmd":"send_group","id":"m1","text":"hello"}
{"cmd":"send_dm","id":"m2","to":"<peer id>","text":"hi"}
{"cmd":"share_file","path":"big.bin"}
{"cmd":"download","file_id":"<sha-256 of the file>","save_to":"downloaded.bin"}
{"cmd":"quit"}
```

Events come back as JSON lines: `ready`, `peer_joined`, `peer_left` (reason `quit` or `no answer`), `message`, `sent`, `delivered`, `file_added`, `progress`, `source_failed`, `download_done` (with `verified`), and `error`.

### Two computers

1. Put both on the same network. A phone hotspot works best; campus Wi-Fi often blocks device-to-device traffic.
2. Allow the engine through the firewall. Run this in an administrator PowerShell, with your own path:
   ```powershell
   New-NetFirewallRule -DisplayName "cn-cep peer" -Direction Inbound -Program "D:\Projects\cn-cep\build\peer.exe" -Protocol UDP -Action Allow
   ```
3. On the first computer, find its IPv4 address with `ipconfig` and start with Join empty.
4. On the second computer, put `<that IPv4>:5001` in Join.

## The protocol

### Header (28 bytes, big-endian)

| Offset | Size | Field | Meaning |
|---|---|---|---|
| 0 | 2 | magic | `0x5032` ("P2"); anything else is dropped |
| 2 | 1 | version | 1 |
| 3 | 1 | type | see below |
| 4 | 1 | flags | reserved, 0 |
| 5 | 1 | channel | 0 control, 1 chat, 2 file (each has its own seq counter) |
| 6 | 4 | sender | random 32-bit peer id |
| 10 | 4 | seq | sequence number of a data packet |
| 14 | 4 | ack | in an ACK: the seq being acknowledged |
| 18 | 4 | sack | reserved, 0 |
| 22 | 2 | len | payload length |
| 24 | 4 | CRC32 | over the whole packet with this field zeroed |

The maximum packet is 1400 bytes, which leaves 1372 bytes of payload and avoids IP fragmentation.

### Packet types

| Type | Name | Channel | Payload |
|---|---|---|---|
| `0x01` | ACK | same as the data | none |
| `0x10` | JOIN | control | name |
| `0x11` | MEMBERS | control | entries: id(4) ip(4) port(2) name_len(1) name |
| `0x12` | HELLO | control | name |
| `0x13` | PING | control | name |
| `0x14` | LEFT | control | id(4) + reason (`quit` / `no answer`) |
| `0x20` | CHAT | chat | dm(1) time(8) text_len(2) text (≤ 1300 bytes) |
| `0x30` | PIECE | file | kind(1) blob(4) total(4) offset(4) data(≤ 1200) |
| `0x31` | GET | file | chunk hash |
| `0x32` | MISSING | file | chunk hash |

Blob kinds carried in PIECE packets: `1` STORE (keep this chunk), `2` FILE (announcement: manifest + owner + holders), `3` CHUNK (a chunk you asked for).

### Key constants

| Constant | Value |
|---|---|
| Retransmission timeout (RTO) | 200 ms, fixed |
| Tries before giving up | 10 (≈ 2 s), then the peer is declared dead |
| Ping | 1 random member per second |
| Chunk size | 64 KiB |
| Piece data | 1200 bytes (1241 bytes on the wire) |
| File pieces in flight | 64 |
| Chunk requests at once | 4 |
| Holders per chunk | 2 (plus the owner) |
| Chunk request backstop timeout | 15 s |
| Largest file to share | 200 MB (chunks are kept in memory) |
| Name length | up to 32 characters |

## How it works

**Reliability.** Every data packet is stored in a pending list until its ACK arrives. Each pending packet has its own timer. After 200 ms without an ACK it is resent, and after 10 tries the destination is treated as dead. The receiver always ACKs, and drops duplicates using the key (sender, channel, seq). This works like Selective Repeat: only the missing packet is resent.

**Membership.** These steps follow a simplified SWIM design.

1. A newcomer sends JOIN to any member.
2. That member replies with the member list in MEMBERS packets; 1000 members fit in 14 packets.
3. The newcomer then sends HELLO to everyone.
4. Every second each peer pings one random member. The ACK is the answer.
5. A peer that does not answer for 10 tries is removed, and LEFT "no answer" is sent to all.
6. A peer that quits sends LEFT "quit" itself.

**Chat.** A group message is one reliable CHAT packet per member. The app shows *delivered* when every member has ACKed. A DM goes only to its target.

**Sharing a file.**

1. Split the file into 64 KiB chunks.
2. Compute the SHA-256 of every chunk and of the whole file. The file hash is the file id.
3. Choose 2 holders per chunk by rendezvous (highest-random-weight) hashing, scoring each peer with `FNV-1a(peer_id + ":" + chunk_hash)`.
4. Send the chunks to their holders as 1200-byte pieces.
5. Announce the file (manifest + owner + holders) to everyone. Owners re-announce their files to peers that join later.

**Downloading.** For each chunk, try its two holders and then the owner. Ask for 4 chunks at a time.

- A chunk the downloader already keeps is taken locally.
- MISSING means try the next source.
- If a source leaves, every chunk being asked from it moves to the next source (`source_failed`).
- Each chunk is checked against its SHA-256. At the end the whole file is checked, and `download_done` reports `verified`.

## Simulation and demo tools

| File | Purpose |
|---|---|
| `sim/p2p.lua` | Wireshark dissector: shows our header with field and type names (filter `p2p`). Copy it to `%APPDATA%\Wireshark\plugins`. |
| `sim/send_test_packet.py` | Sends test packets in our format to check the dissector. |
| `sim/loss_relay.py` | Sits between two peers and drops or delays packets: `python sim/loss_relay.py --listen 6000 --target 127.0.0.1:5011 --loss 0.2` |
| `sim/test_loss_relay.py` | Checks the relay's loss and delay. |
| `sim/run_peers.ps1` | Starts N engines that join each other: `.\sim\run_peers.ps1 -Count 3` |
| `sim/stop_peers.ps1` | Kills one engine like a crash (`-Port 5002`) or all of them. |
| `sim/sim_1000.py` | 1000-peer analysis: heartbeat load, member list size, group message under loss, crash detection time. Output in `sim/results/`. |

Main numbers from `sim/results/results.txt` (1000 peers):

- **Heartbeats:** pinging everyone would be 999,000 messages per second; ours is 2,000.
- **Member list:** a newcomer gets 1000 members in 14 packets.
- **Group message to 999 peers:**

  | Loss | Data packets | Peers wrongly declared dead per message |
  |---|---|---|
  | 20% | ≈ 1563 | 0.05 |
  | 30% | ≈ 2038 | 0.75 |

- **Crash detection:** a dead peer is noticed after about 3.6 s: ≈ 1.6 s until it is pinged, plus 2 s of resends.

![Heartbeat load](sim/results/heartbeats.png)
![Group message under loss](sim/results/loss.png)

The live demo plan is in [`docs/demo.md`](docs/demo.md).

## Tests and results

All 14 test programs pass on Windows (MinGW) and Linux:

| Area | Tests |
|---|---|
| Engine basics | `bytes`, `crc32`, `packet`, `udp`, `reliable` |
| Engine features | `membership`, `json`, `chat`, `blob` |
| Storage | `chunker`, `hash`, `placement`, `manifest`, `placement_1000` |

End-to-end results:

| Test | Result |
|---|---|
| Reliability under loss | 10 messages with 30% loss both ways: all delivered by timeout resends |
| Chat through the loss relay at 20% | 10/10 delivered; 1 MB file stored through the relay; ~19% of packets dropped and recovered |
| Membership | 1000 members in 14 packets; crash → `no answer`, quit → `quit` |
| 1000-peer placement | 10,000 chunks, 20,000 copies: 6 to 38 per peer (average 20); one peer leaves → only 16 chunks re-homed |
| 150 MB download with failover (engine) | holder killed at chunk 2206 of 2289 → `peer_left` "no answer" → 4 × `source_failed` → finished from the other copies, `verified: true`, `Get-FileHash` equal |
| App: chat | join lines, group message "(delivered)", DM only to its target, unread "b (1)", "c left (quit)" |
| App: files | 143.1 MiB file shared; late joiner sees it; 2289 chunks downloaded in ~17 s on one laptop; holder closed mid-download → "from 2 peers" became "from 1 peer" → "Downloaded, SHA-256 checked" |
| App: crash | engine killed with `Stop-Process` → others show "left (no answer)" about 2 s later; that app shows "engine stopped" |

On Windows localhost, large shares show some `timeout: resend` lines. 64 pieces in flight are about 79 KB, which is more than the default ~64 KB UDP receive buffer, so the OS drops a few. The 200 ms timeout recovers them; this is the reliability layer working as designed.

## Design decisions

| Decision | Why |
|---|---|
| UDP with our own reliability | Required. One socket talks to every peer, message boundaries are kept, and there is no per-peer connection state. |
| Fixed 200 ms RTO, 10 tries | Simple and safe on a LAN. 5 tries (1 s) caused false deaths while a peer was busy hashing a big file. |
| Separate sequence counter per channel | Control, chat and file traffic stay independent. |
| 1400-byte packets, 1200-byte pieces | No IP fragmentation. |
| Join through any member, random 32-bit ids | No server or central authority. |
| Ping one random member per second | Constant load per peer, so it scales to 1000 peers. |
| 64 KiB chunks, R = 2 + owner | Fast failover and a small manifest. Any two copies can disappear and the download still completes. |
| Rendezvous hashing with FNV-1a | Every peer computes the same holders without asking anyone. When a peer leaves, only its chunks move. The peer id goes first in the hashed string for a good spread. |
| SHA-256 for data | Data comes from other peers, so a secure hash is needed. |
| C++ engine + Java app over JSON pipes | BSD sockets in C++ as required; a fast GUI in JavaFX; the engine can be tested by typing JSON; the team could work in parallel. |

## Known limitations

| Limitation | Possible fix |
|---|---|
| Chat messages from one sender can show out of order under heavy loss | Reorder buffer per sender |
| Chunks are kept in RAM (200 MB cap) and are lost when a holder closes | Store chunks on disk |
| No re-replication: a holder that leaves is not replaced | Copy its chunks to the next peer by HRW score |
| Two peers joining at the same instant may miss each other | Gossip the member list |
| LAN / same hotspot only | NAT traversal (hole punching) |
| No encryption or authentication | DTLS or a group key |
| The duplicate-detection set grows without limit | Keep a sliding window per sender |

## Credits

- [PicoSHA2](https://github.com/okdshin/PicoSHA2) v1.0.1 by okdshin (MIT licence) for SHA-256.
- [OpenJFX](https://openjfx.io) 21.0.5 and [Gson](https://github.com/google/gson) 2.13.1 for the app.
- The protocol design builds on our CN Assignment 3 in [`assignment-3/`](assignment-3/).

Commit history follows one commit per step: `step N:` for the engine, `storage step N:`, `app step N:` and `sim step N:` for each part, merged into `main`.
