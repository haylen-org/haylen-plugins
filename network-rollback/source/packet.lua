-- The packets that the players of a session send each other, as strings of bytes that start with the mark of the plugin and its version. A packet names the slot that sent it and the slot it goes to, so the server of a session relays the packets between its clients. Every number is little-endian, and the reader checks every size before it reads, since the bytes come from another machine.
local Packet = {}
Packet.__index = Packet

Packet.kMark = 'HRB'
Packet.kVersion = 1
Packet.kHeader = '<c3BBBB'
Packet.kHeaderSize = 7

Packet.kCommands = 1
Packet.kPing = 2
Packet.kPong = 3
Packet.kHashes = 4
Packet.kLeft = 5

-- The bytes of a packet of commands before its commands: the header, the next step of the receiver that the sender holds, the first step of the packet and the count of its commands.
Packet.kCommandsHead = '<I4I4I2'
Packet.kCommandsHeadSize = 10
Packet.kCommandHead = 2

-- Makes the reader of one session, which reads one packet at a time without making a table for each.
function Packet.newReader()
    return setmetatable({data = '', position = 1, failed = false}, Packet)
end

-- Tells whether the bytes are a packet of the plugin, of any version.
function Packet.isPacket(data)
    return #data >= Packet.kHeaderSize and string.sub(data, 1, 3) == Packet.kMark
end

function Packet.header(kind, from, to)
    return string.pack(Packet.kHeader, Packet.kMark, Packet.kVersion, kind, from, to)
end

-- Writes a packet of commands, whose `commands` list holds the commands of the steps from `first` up.
function Packet.commands(from, to, acknowledged, first, commands, count)
    local parts = {Packet.header(Packet.kCommands, from, to), string.pack(Packet.kCommandsHead, acknowledged, first, count)}
    for index = 1, count do
        parts[#parts + 1] = string.pack('<s2', commands[index])
    end
    return table.concat(parts)
end

-- The size of a packet of commands that holds commands of the given total size and count.
function Packet.commandsSize(totalSize, count)
    return Packet.kHeaderSize + Packet.kCommandsHeadSize + totalSize + count * Packet.kCommandHead
end

function Packet.ping(from, to, time, delay)
    return Packet.header(Packet.kPing, from, to) .. string.pack('<dB', time, delay)
end

function Packet.pong(from, to, time, step, running)
    return Packet.header(Packet.kPong, from, to) .. string.pack('<ddB', time, step, running and 1 or 0)
end

-- Writes a packet with the hash of every part of the state of a step, a list of `{name, hash}`.
function Packet.hashes(from, to, step, parts)
    local bytes = {Packet.header(Packet.kHashes, from, to), string.pack('<I4I2', step, #parts)}
    for _, part in ipairs(parts) do
        bytes[#bytes + 1] = string.pack('<s1i8', part.name, part.hash)
    end
    return table.concat(bytes)
end

function Packet.left(from, to, slot)
    return Packet.header(Packet.kLeft, from, to) .. string.pack('<B', slot)
end

-- Starts reading a packet and returns its version, kind, sender and receiver. The bytes hold at least the header, which `Packet.isPacket` checked.
function Packet:open(data)
    self.data = data
    self.failed = false
    local _, version, kind, from, to, position = string.unpack(Packet.kHeader, data)
    self.position = position
    return version, kind, from, to
end

-- Reads a value of a fixed size, or marks the packet as damaged when the bytes end before it.
function Packet:read(format, size)
    if self.failed or self.position + size - 1 > #self.data then
        self.failed = true
        return 0
    end
    local value, position = string.unpack(format, self.data, self.position)
    self.position = position
    return value
end

function Packet:u8()
    return self:read('<B', 1)
end

function Packet:u16()
    return self:read('<I2', 2)
end

function Packet:u32()
    return self:read('<I4', 4)
end

function Packet:i64()
    return self:read('<i8', 8)
end

function Packet:f64()
    return self:read('<d', 8)
end

-- Reads a text after its length of `lengthSize` bytes, or marks the packet as damaged.
function Packet:text(lengthSize)
    local length = self:read(lengthSize == 1 and '<B' or '<I2', lengthSize)
    if self.failed or self.position + length - 1 > #self.data then
        self.failed = true
        return ''
    end
    local value = string.sub(self.data, self.position, self.position + length - 1)
    self.position = self.position + length
    return value
end

-- Tells whether the packet held what it declared, and nothing after it.
function Packet:finished()
    return not self.failed and self.position == #self.data + 1
end

return Packet
