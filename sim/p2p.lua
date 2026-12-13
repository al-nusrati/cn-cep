-- p2p.lua: shows our 28-byte header in Wireshark with field names.
-- Finds our packets by the magic number 0x5032 ("P2"), on any UDP port.

local p2p = Proto("p2p", "CN CEP P2P")

-- channel numbers; change these if the engine uses different ones
local channels = { [0] = "control", [1] = "chat", [2] = "file" }

local f = p2p.fields
f.magic   = ProtoField.uint16("p2p.magic", "Magic", base.HEX)
f.version = ProtoField.uint8("p2p.version", "Version")
f.type    = ProtoField.uint8("p2p.type", "Type", base.HEX)
f.flags   = ProtoField.uint8("p2p.flags", "Flags", base.HEX)
f.channel = ProtoField.uint8("p2p.channel", "Channel", base.DEC, channels)
f.sender  = ProtoField.uint32("p2p.sender", "Sender", base.HEX)
f.seq     = ProtoField.uint32("p2p.seq", "Seq")
f.ack     = ProtoField.uint32("p2p.ack", "Ack")
f.sack    = ProtoField.uint32("p2p.sack", "SACK bits", base.HEX)
f.len     = ProtoField.uint16("p2p.len", "Payload length")
f.crc     = ProtoField.uint32("p2p.crc", "Checksum", base.HEX)
f.payload = ProtoField.bytes("p2p.payload", "Payload")

local HEADER = 28

local function dissect(buf, pinfo, tree)
    if buf:len() < HEADER or buf(0, 2):uint() ~= 0x5032 then
        return false
    end

    local ch  = buf(5, 1):uint()
    local len = buf(22, 2):uint()

    pinfo.cols.protocol = "P2P"
    pinfo.cols.info = string.format("%s  from %08x  seq=%d ack=%d len=%d",
        channels[ch] or tostring(ch), buf(6, 4):uint(),
        buf(10, 4):uint(), buf(14, 4):uint(), len)

    local t = tree:add(p2p, buf(), "CN CEP P2P")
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