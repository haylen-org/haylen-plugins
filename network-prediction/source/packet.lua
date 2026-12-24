-- The packets of the prediction, as strings of bytes that start with the mark of the plugin, its version, the kind of the packet and the number that the player drew for its session, so a packet of an earlier session on the same peer never reaches a later one. A player sends its commands, and the authority reports the step that it ran. Every number is little-endian, and the reader checks every size before it reads, since the bytes come from another machine.
local Packet = {}
Packet.__index = Packet

Packet.kMark = 'HPR'
Packet.kVersion = 1
Packet.kHeader = '<c3BBI4'
Packet.kHeaderSize = 9
Packet.kCommands = 1
Packet.kReport = 2

-- The bytes of a packet of commands or of a report before its first item, and the ones of an item besides its command.
Packet.kLeadSize = Packet.kHeaderSize + 5
Packet.kItemSize = 3
Packet.kReportSize = Packet.kHeaderSize + 9

-- A command says how long before its step the time was that its player saw, in parts of a step.
Packet.kLagParts = 64
Packet.kMaxLag = 65535 // Packet.kLagParts
Packet.kUnreliable = {channel = 'unreliable'}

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

-- Writes the commands of the steps from `first` to `last`, each one a table with its `command` and its `lag`.
function Packet.commands(number, commands, first, last)
    local parts = {Packet.header(Packet.kCommands, number), string.pack('<I4B', first, last - first + 1)}
    for step = first, last do
        local item = commands[step]
        local lag = math.floor(math.max(0, math.min(Packet.kMaxLag, item.lag)) * Packet.kLagParts)
        parts[#parts + 1] = string.pack('<I2s1', lag, item.command)
    end
    return table.concat(parts)
end

-- Writes what the authority tells a player: the newest step that it ran, the last step up to which it has every command, the fewest steps by which the new commands came early since the last report, or 0 when none came, and the objects whose newest state the player holds.
function Packet.report(number, step, received, margin, objects, first, last)
    return Packet.header(Packet.kReport, number) .. string.pack('<I4I4b', step, received, math.max(-128, math.min(127, margin))) .. string.pack('<' .. string.rep('I4', last - first + 1), table.unpack(objects, first, last))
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

-- Reads a command after its length, or marks the packet as damaged when it is larger than `largest`.
function Packet:command(largest)
    local length = self:read('<B', 1)
    if self.failed or length > largest or length > #self.data - self.position + 1 then
        self.failed = true
        return ''
    end
    local value = string.sub(self.data, self.position, self.position + length - 1)
    self.position = self.position + length
    return value
end

-- Tells whether the packet has bytes that nobody read yet.
function Packet:hasMore()
    return not self.failed and self.position <= #self.data
end

return Packet
