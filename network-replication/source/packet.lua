-- The packets that the authority of a session and its players send each other, as strings of bytes that start with the mark of the plugin, its version, the kind of the packet and a number. The number of a packet that opens a session is the one that the player drew for it, and the number of every other packet is the one that the authority gave the player, so a packet of an earlier session on the same peer never reaches a later one. Every number is little-endian, and the reader checks every size before it reads, since the bytes come from another machine.
local Packet = {}
Packet.__index = Packet

Packet.kMark = 'HRP'
Packet.kVersion = 2
Packet.kHeader = '<c3BBI2'
Packet.kHeaderSize = 7

Packet.kHello = 1
Packet.kWelcome = 2
Packet.kRefuse = 3
Packet.kPing = 4
Packet.kPong = 5
Packet.kState = 6
Packet.kCall = 7
Packet.kPlayers = 8

-- The options of a send of the peer for the packets that must arrive and for those that the next one replaces.
Packet.kReliable = {channel = 'reliableOrdered'}
Packet.kUnreliable = {channel = 'unreliable'}

-- Makes the reader of one session, which reads one packet at a time without making a table for each.
function Packet.newReader()
    return setmetatable({data = '', position = 1, failed = false}, Packet)
end

-- Tells whether the bytes are a packet of the plugin, of any version.
function Packet.isPacket(data)
    return #data >= Packet.kHeaderSize and string.sub(data, 1, 3) == Packet.kMark
end

function Packet.header(kind, number)
    return string.pack(Packet.kHeader, Packet.kMark, Packet.kVersion, kind, number)
end

-- Asks the authority to take the player into the match, with what both must agree on, the hash of the types, the steps, the most objects, whether the match goes on without its authority and the text that describes the calls, and with the objects that the player shows from an earlier authority.
function Packet.hello(number, agreed, objects, data)
    return Packet.header(Packet.kHello, number) .. string.pack('<I4dBI4Bs4s4', agreed.hash, agreed.stepRate, agreed.sendInterval, agreed.maxObjects, agreed.migration, agreed.calls, Packet.ids(objects)) .. data
end

-- Tells the players of the match in the order in which they become the authority once the one of the match leaves.
function Packet.players(number, players)
    return Packet.header(Packet.kPlayers, number) .. Packet.ids(players)
end

-- Writes a list of IDs with 4 bytes for each.
function Packet.ids(list)
    local parts = {}
    for index, id in ipairs(list) do
        parts[index] = string.pack('<I4', id)
    end
    return table.concat(parts)
end

function Packet.welcome(number, playerNumber, data)
    return Packet.header(Packet.kWelcome, number) .. string.pack('<I2', playerNumber) .. data
end

function Packet.refuse(number, reason, message)
    return Packet.header(Packet.kRefuse, number) .. string.pack('<s1s2', reason, message)
end

function Packet.ping(number, time)
    return Packet.header(Packet.kPing, number) .. string.pack('<d', time)
end

function Packet.pong(number, time, step)
    return Packet.header(Packet.kPong, number) .. string.pack('<dd', time, step)
end

function Packet.state(number, bytes)
    return Packet.header(Packet.kState, number) .. bytes
end

-- Writes what a call carries after its header, which is the same for every player that it goes to. An object of `0` is a call about no object.
function Packet.callBody(step, index, object, arguments)
    return string.pack('<dBI4', step, index, object) .. arguments
end

-- Starts reading a packet and returns its version, its kind and its number. The bytes hold at least the header, which `Packet.isPacket` checked.
function Packet:open(data)
    self.data = data
    self.failed = false
    local _, version, kind, number, position = string.unpack(Packet.kHeader, data)
    self.position = position
    return version, kind, number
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

-- Reads a time or a step, or marks the packet as damaged when it is negative or not finite.
function Packet:time()
    local value = self:read('<d', 8)
    if value ~= value or value < 0 or value == math.huge then
        self.failed = true
        return 0
    end
    return value
end

-- Reads a text after its length, which `format` reads from `size` bytes, or marks the packet as damaged.
function Packet:text(format, size)
    local length = self:read(format, size)
    if self.failed or length > #self.data - self.position + 1 then
        self.failed = true
        return ''
    end
    local value = string.sub(self.data, self.position, self.position + length - 1)
    self.position = self.position + length
    return value
end

-- Reads the IDs that `Packet.ids` wrote, at most `most` of them and none of them `0`, or marks the packet as damaged.
function Packet:readIds(bytes, most)
    if self.failed or #bytes % 4 ~= 0 or #bytes // 4 > most then
        self.failed = true
        return {}
    end
    local list = {}
    for index = 1, #bytes // 4 do
        list[index] = string.unpack('<I4', bytes, index * 4 - 3)
        self.failed = self.failed or list[index] == 0
    end
    return list
end

-- Reads every byte that is left.
function Packet:rest()
    local value = string.sub(self.data, self.position)
    self.position = #self.data + 1
    return value
end

-- Tells whether the packet held what it declared, and nothing after it.
function Packet:finished()
    return not self.failed and self.position == #self.data + 1
end

return Packet
