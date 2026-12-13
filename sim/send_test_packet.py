# send_test_packet.py: sends 2 fake packets in our header format,
# so the Wireshark dissector can be checked before the engine exists.
# run: python sim/send_test_packet.py

import socket
import struct
import zlib


def pack(type_, flags, channel, sender, seq, ack, sack, payload):
    header = struct.pack(">HBBBBIIIIHI", 0x5032, 1, type_, flags, channel,
                         sender, seq, ack, sack, len(payload), 0)
    packet = header + payload
    crc = zlib.crc32(packet) & 0xFFFFFFFF
    return packet[:24] + struct.pack(">I", crc) + packet[28:]


s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
s.sendto(pack(0x10, 1, 1, 0xDEADBEEF, 7, 3, 5, b"hi"), ("127.0.0.1", 5001))
s.sendto(pack(0x11, 0, 0, 0x0BADF00D, 0, 7, 0, b""), ("127.0.0.1", 5001))
print("sent 2 test packets to 127.0.0.1:5001")