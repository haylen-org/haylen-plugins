-- The sample of the Colyseus plugin: up to four players gather fireflies in the meadow that the server of the folder `server` keeps, and a dash into another runner scatters some of the ones it holds. The arrows, WASD, a gamepad stick, a TV remote or the touch stick move the runner, and Space, Enter, the south button of a gamepad or the touch button dash. The launch argument "--server" names the address of the server, such as "192.168.1.20:2567".
local haylen = require('haylen')
local input = require('haylen.input')
local scene = require('haylen.scene')
local Menu = require('menu')

local Sample = {}

Sample.kServer = '127.0.0.1:2567'

function Sample.readServer()
    local arguments = haylen.launchArguments()
    for index, argument in ipairs(arguments) do
        if argument == '--server' and arguments[index + 1] ~= nil then
            return arguments[index + 1]
        end
    end
    return Sample.kServer
end

function Sample.main()
    input.defineAction({name = 'move', type = 'vector', up = {'key:up', 'key:w'}, down = {'key:down', 'key:s'}, left = {'key:left', 'key:a'}, right = {'key:right', 'key:d'}, bindings = {'stick:left', 'virtualStick:move'}})
    input.defineAction({name = 'dash', type = 'button', bindings = {'key:space', 'key:enter', 'button:south', 'virtual:dash'}})
    scene.push(Menu.new(Sample.readServer()))
end

Sample.main()
