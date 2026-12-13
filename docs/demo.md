# Live demo plan (about 10 minutes)

## Before the demo

1. Build the engine: `cmake -S . -B build -G Ninja` then `cmake --build build`.
2. Check the app starts: `cd app` then `mvn javafx:run` (close it again).
3. Make a 150 MB test file in the `cn-cep` folder:
   `$b = New-Object byte[] 150000000; (New-Object Random).NextBytes($b); [IO.File]::WriteAllBytes("$PWD\big.bin", $b)`
4. Delete old `downloaded*.bin` files.
5. Copy `sim/p2p.lua` into `%APPDATA%\Wireshark\plugins` and restart Wireshark.
6. Two laptops only: same phone hotspot, and allow `build\peer.exe` through Windows Firewall.

## During the demo

1. **Wireshark.** Capture on "Adapter for loopback traffic capture", filter `p2p`.
2. **Start 3 apps** (`cd app`, `mvn javafx:run`): a on 5001 with Join empty; b on 5002 and c on 5003 with Join `127.0.0.1:5001`. Every app shows the others joined. Wireshark shows JOIN, MEMBERS, HELLO and a PING + ACK every second.
3. **Group chat** from a. b and c show it; a shows "(delivered)". Wireshark: one CHAT per receiver, each followed by an ACK with the same number.
4. **Direct message** from b to a. Only a gets it; a's sidebar shows "b (1)".
5. **Share** `big.bin` from a (Files tab). Wait until the "keeping chunk" lines stop in b's and c's terminals.
6. **Late joiner.** Start d on 5004 with Join `127.0.0.1:5001`. d's Files tab already lists big.bin.
7. **Download with failover.** On d press Download. At about 30% close b's window. Progress goes from "from 2 peers" to "from 1 peer" and ends with "Downloaded, SHA-256 checked".
8. **Hash check:** `(Get-FileHash big.bin).Hash -eq (Get-FileHash downloaded.bin).Hash` prints `True`.
9. **Crash detection:** `.\sim\stop_peers.ps1 -Port 5003`. About 2 s later a and d show "c left (no answer)"; compare with "b left (quit)".
10. **Packet loss** (three PowerShell windows):
    - `.\build\peer.exe --name x --port 5011`
    - `python sim/loss_relay.py --listen 6000 --target 127.0.0.1:5011 --loss 0.2`
    - `.\build\peer.exe --name y --port 5012 --join 127.0.0.1:6000`, then send a few `{"cmd":"send_group","id":"m1","text":"hi"}` lines.
    Every message is delivered; y prints "timeout: resend" lines; Wireshark shows the same seq sent twice.
11. **1000 peers.** Show `sim/results/results.txt`, `heartbeats.png`, `loss.png`, and run `.\build\test_placement_1000.exe`.