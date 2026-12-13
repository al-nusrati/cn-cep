-- p2p.lua: shows our 28-byte header in Wireshark with field names.
-- Finds our packets by the magic number 0x5032 ("P2"), on any UDP port.
-- install: copy this file into %APPDATA%\Wireshark\plugins, restart Wireshark,
--          then type p2p in the filter bar.

local p2p = Proto("p2p", "CN CEP P2P")

-- these numbers come from the engine (packet.hpp, reliable.hpp, membership.hpp, chat.hpp, blob.hpp)
local channels = { [0] = "control", [1] = "chat", [2] = "file" }
local types = {
    [0x01] = "ACK",
    [0x10] = "JOIN", [0x11] = "MEMBERS", [0x12] = "HELLO", [0x13] = "PING", [0x14] = "LEFT",
    [0x20] = "CHAT",
    [0x30] = "PIECE", [0x31] = "GET", [0x32] = "MISSING",
}

local f = p2p.fields
f.magic   = ProtoField.uint16("p2p.magic", "Magic", base.HEX)
f.version = ProtoField.uint8("p2p.version", "Version")
f.type    = ProtoField.uint8("p2p.type", "Type", base.HEX, types)
f.flags   = ProtoField.uint8("p2p.flags", "Flags", base.HEX)
f.channel = ProtoField.uint8("p2p.channel", "Channel", base.DEC, channels)
f.sender  = ProtoField.uint32("p2p.sender", "Sender", base.HEX)
f.seq     = ProtoField.uint32("p2p.seq", "Seq")
f.ack     = ProtoField.uint32("p2p.ack", "Ack")
f.sack    = ProtoField.uint32("p2p.sack", "SACK (unused, always 0)", base.HEX)
f.len     = ProtoField.uint16("p2p.len", "Payload length")
f.crc     = ProtoField.uint32("p2p.crc", "CRC32", base.HEX)
f.payload = ProtoField.bytes("p2p.payload", "Payload")

local HEADER = 28

local function dissect(buf, pinfo, tree)
    if buf:len() < HEADER or buf(0, 2):uint() ~= 0x5032 then
        return false
    end

    local ty  = buf(3, 1):uint()
    local ch  = buf(5, 1):uint()
    local len = buf(22, 2):uint()
    local name = types[ty] or string.format("0x%02x", ty)

    pinfo.cols.protocol = "P2P"
    if ty == 0x01 then
        pinfo.cols.info = string.format("ACK %s  from %08x  ack=%d",
            channels[ch] or tostring(ch), buf(6, 4):uint(), buf(14, 4):uint())
    else
        pinfo.cols.info = string.format("%s %s  from %08x  seq=%d  len=%d",
            name, channels[ch] or tostring(ch), buf(6, 4):uint(), buf(10, 4):uint(), len)
    end

    local t = tree:add(p2p, buf(), "CN CEP P2P (" .. name .. ")")
    t:add(f.magic,   buf(0, 2))
    t:add(f.version, buf(2, 1))
    t:add(f.type,    buf(3, 1))
    t:add(f.flags,   buf(4, 1))
    t:add(f.channel, buf(5, 1))
    t:add(f.sender,  buf(6, 4))
    t:add(f.seq,     buf(10, 4))
    t:add(f.ack,     buf(14, 4))
    t:add(f.sack,    buf(18, 4))
    t:add(f.len,     buf(22, 2))
    t:add(f.crc,     buf(24, 4))
    if len > 0 and buf:len() >= HEADER + len then
        t:add(f.payload, buf(HEADER, len))
    end
    return true
end

function p2p.dissector(buf, pinfo, tree)
    dissect(buf, pinfo, tree)
end

p2p:register_heuristic("udp", dissect)